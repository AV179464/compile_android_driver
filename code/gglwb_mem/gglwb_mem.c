// SPDX-License-Identifier: GPL-2.0
/*
 * GGLwbMem - 远程进程内存读写内核模块
 *
 * 兼容范围：Linux 4.4 ~ 7.x（Android 6 ~ 未来版本）
 *  - 4.4 旧版 access_process_vm(task_struct*, ..., int write) 签名
 *  - 4.9 ~ 4.19 access_process_vm(task_struct*, ..., unsigned int gup_flags)
 *  - 5.0 ~ 7.x access_process_vm(mm_struct*, ..., unsigned int gup_flags)
 *  - 4.12 以下没有 kvmalloc/kvfree，使用 kmalloc/vmalloc 回退
 *  - 6.12 起 struct miscdevice 移除 mode 字段，按版本条件编译
 */
#include <linux/capability.h>
#include <linux/errno.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/limits.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/pid.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/version.h>
#include <linux/vmalloc.h>

#if LINUX_VERSION_CODE >= KERNEL_VERSION(4, 14, 0)
#include <linux/sched/mm.h>
#include <linux/sched/task.h>
#else
#include <linux/sched.h>
#endif

#include "gglwb_mem_uapi.h"

/* access_process_vm 三种历史签名，用编译期类型比对选择，避免厂商 backport 误判。 */
typedef int (*gglwb_access_task_int_fn)(struct task_struct *, unsigned long,
                                        void *, int, int);
typedef int (*gglwb_access_task_fn)(struct task_struct *, unsigned long,
                                    void *, int, unsigned int);
typedef int (*gglwb_access_mm_fn)(struct mm_struct *, unsigned long,
                                  void *, int, unsigned int);

static int gglwb_access_process_vm(struct task_struct *task, struct mm_struct *mm,
                                   unsigned long address, void *buffer, int size,
                                   unsigned int flags)
{
    if (__builtin_types_compatible_p(typeof(&access_process_vm), gglwb_access_mm_fn))
        return ((gglwb_access_mm_fn)access_process_vm)(mm, address, buffer,
                                                       size, flags);
    if (__builtin_types_compatible_p(typeof(&access_process_vm), gglwb_access_task_int_fn))
        return ((gglwb_access_task_int_fn)access_process_vm)(task, address, buffer,
                                                             size,
                                                             (flags & FOLL_WRITE) ? 1 : 0);
    return ((gglwb_access_task_fn)access_process_vm)(task, address, buffer,
                                                     size, flags);
}

/* 4.12 以下没有 kvmalloc/kvfree：小对象 kmalloc，大对象 vmalloc。 */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(4, 12, 0)
static void *gglwb_alloc_io(u32 size)
{
    return kvmalloc(size, GFP_KERNEL);
}

static void gglwb_free_io(void *buffer)
{
    kvfree(buffer);
}
#else
static void *gglwb_alloc_io(u32 size)
{
    if (size > PAGE_SIZE * 4)
        return vmalloc(size);
    return kmalloc(size, GFP_KERNEL);
}

static void gglwb_free_io(void *buffer)
{
    if (is_vmalloc_addr(buffer))
        vfree(buffer);
    else
        kfree(buffer);
}
#endif

static long gglwb_mem_transfer(struct gglwb_mem_io __user *user_req, bool write)
{
    struct gglwb_mem_io req;
    struct pid *pid = NULL;
    struct task_struct *task = NULL;
    struct mm_struct *mm = NULL;
    void *buffer = NULL;
    long done;
    long ret = -EFAULT;

    if (!capable(CAP_SYS_PTRACE))
        return -EPERM;
    if (copy_from_user(&req, user_req, sizeof(req)))
        return -EFAULT;
    if (!req.size || req.size > GGLWB_MEM_MAX_IO || !req.buffer ||
        req.address > ULONG_MAX - req.size)
        return -EINVAL;

    buffer = gglwb_alloc_io(req.size);
    if (!buffer)
        return -ENOMEM;
    if (write && copy_from_user(buffer, (void __user *)(unsigned long)req.buffer, req.size)) {
        ret = -EFAULT;
        goto out;
    }

    pid = find_get_pid(req.pid);
    if (!pid) {
        ret = -ESRCH;
        goto out;
    }
    task = get_pid_task(pid, PIDTYPE_PID);
    put_pid(pid);
    if (!task) {
        ret = -ESRCH;
        goto out;
    }
    mm = get_task_mm(task);
    if (!mm) {
        put_task_struct(task);
        ret = -ESRCH;
        goto out;
    }

    done = gglwb_access_process_vm(task, mm, (unsigned long)req.address, buffer,
                                   req.size, write ? FOLL_WRITE : 0);
    mmput(mm);
    put_task_struct(task);
    if (done <= 0) {
        ret = done ? done : -EFAULT;
        goto out;
    }
    if (!write && copy_to_user((void __user *)(unsigned long)req.buffer, buffer, done)) {
        ret = -EFAULT;
        goto out;
    }
    ret = done;

out:
    gglwb_free_io(buffer);
    return ret;
}

static long gglwb_mem_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    void __user *user_arg = (void __user *)arg;

    switch (cmd) {
    case GGLWB_MEM_IOC_GET_INFO: {
        struct gglwb_mem_info info = {
            .struct_size = sizeof(info),
            .version_major = 1,
            .version_minor = 1,
            .version_patch = 0,
            .flags = 0,
            .page_size = PAGE_SIZE,
            .features = GGLWB_MEM_FEATURE_READ | GGLWB_MEM_FEATURE_WRITE,
        };
        if (!capable(CAP_SYS_PTRACE))
            return -EPERM;
        return copy_to_user(user_arg, &info, sizeof(info)) ? -EFAULT : 0;
    }
    case GGLWB_MEM_IOC_READ:
        return gglwb_mem_transfer(user_arg, false);
    case GGLWB_MEM_IOC_WRITE:
        return gglwb_mem_transfer(user_arg, true);
    default:
        return -ENOTTY;
    }
}

static const struct file_operations gglwb_mem_fops = {
    .owner = THIS_MODULE,
    .unlocked_ioctl = gglwb_mem_ioctl,
#ifdef CONFIG_COMPAT
    .compat_ioctl = gglwb_mem_ioctl,
#endif
};

static struct miscdevice gglwb_mem_device = {
    .minor = MISC_DYNAMIC_MINOR,
    .name = GGLWB_MEM_DEVICE_NAME,
    .fops = &gglwb_mem_fops,
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 12, 0)
    .mode = 0600,
#endif
};

static int __init gglwb_mem_init(void)
{
    return misc_register(&gglwb_mem_device);
}

static void __exit gglwb_mem_exit(void)
{
    misc_deregister(&gglwb_mem_device);
}

module_init(gglwb_mem_init);
module_exit(gglwb_mem_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("GGLwb");
MODULE_DESCRIPTION("Root-only remote process memory interface");
MODULE_VERSION("1.1.0");
