#ifndef GGLWB_MEM_UAPI_H
#define GGLWB_MEM_UAPI_H

#include <linux/ioctl.h>
#include <linux/types.h>

#define GGLWB_MEM_DEVICE_NAME "gglwb_mem"
#define GGLWB_MEM_DEVICE_PATH "/dev/gglwb_mem"
#define GGLWB_MEM_IOC_MAGIC 0xB9
#define GGLWB_MEM_MAX_IO (1024U * 1024U)
#define GGLWB_MEM_FEATURE_READ (1ULL << 0)
#define GGLWB_MEM_FEATURE_WRITE (1ULL << 1)

struct gglwb_mem_info {
    __u32 struct_size;
    __u16 version_major;
    __u16 version_minor;
    __u16 version_patch;
    __u16 flags;
    __u32 page_size;
    __u64 features;
    __u64 reserved[2];
};

struct gglwb_mem_io {
    __u64 address;
    __u64 buffer;
    __u32 pid;
    __u32 size;
};

#define GGLWB_MEM_IOC_GET_INFO \
    _IOR(GGLWB_MEM_IOC_MAGIC, 0x00, struct gglwb_mem_info)
#define GGLWB_MEM_IOC_READ \
    _IOW(GGLWB_MEM_IOC_MAGIC, 0x01, struct gglwb_mem_io)
#define GGLWB_MEM_IOC_WRITE \
    _IOW(GGLWB_MEM_IOC_MAGIC, 0x02, struct gglwb_mem_io)

#endif
