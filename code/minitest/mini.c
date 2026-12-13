// 最小内核模块 —— 只验证 vermagic / module_layout 是否匹配
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>

static int __init mini_init(void)
{
    printk(KERN_INFO "MINI_TEST: loaded OK, vermagic=%s\n", VERMAGIC_STRING);
    return 0;
}

static void __exit mini_exit(void)
{
    printk(KERN_INFO "MINI_TEST: unloaded\n");
}

module_init(mini_init);
module_exit(mini_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("test");
MODULE_DESCRIPTION("minimal module to verify vermagic match");
