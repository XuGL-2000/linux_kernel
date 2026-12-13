#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/ioctl.h>

#define DEVICE_NAME "hello"
#define CLASS_NAME  "hello_class"
#define BUFFER_SIZE 1024
#define HELLO_MAJOR 120   /* 固定主设备号（120-127 本地实验区间，120 当前空闲） */

/* ioctl 命令号：'h' 是魔数，避免和其他驱动冲突 */
#define HELLO_IOCTL_CLEAR    _IO('h', 1)        /* 清空内核缓冲区 */
#define HELLO_IOCTL_GETSIZE  _IOR('h', 2, int)  /* 读取当前缓冲区长度 */

static dev_t dev_num;                  /* 设备号（主+次） */
static struct cdev hello_cdev;         /* 字符设备结构 */
static struct class *hello_class;      /* 用于 /sys/class */
static struct device *hello_device;    /* 用于自动建 /dev 节点 */

static char *buffer;                   /* 内核缓冲区 */
static size_t buffer_len;              /* 当前有效数据长度 */
static struct mutex hello_mutex;       /* 并发保护 */

static int hello_open(struct inode *inode, struct file *file)
{
    pr_info("hello: device opened\n");
    return 0;
}

static int hello_release(struct inode *inode, struct file *file)
{
    pr_info("hello: device closed\n");
    return 0;
}

/* 用户态 read() -> 内核把数据拷给用户态 */
static ssize_t hello_read(struct file *file, char __user *ubuf,
                          size_t count, loff_t *ppos)
{
    ssize_t ret;

    if (mutex_lock_interruptible(&hello_mutex))
        return -ERESTARTSYS;

    if (*ppos >= buffer_len) {
        ret = 0;                 /* 读到末尾，返回 0 表示 EOF */
    } else {
        size_t to_copy = min(count, (size_t)(buffer_len - *ppos));
        if (copy_to_user(ubuf, buffer + *ppos, to_copy)) {
            ret = -EFAULT;       /* 拷贝失败（用户地址非法） */
        } else {
            *ppos += to_copy;
            ret = to_copy;
        }
    }

    mutex_unlock(&hello_mutex);
    pr_info("hello: read %zd bytes (pos=%lld)\n", ret, *ppos);
    return ret;
}

/* 用户态 write() -> 内核从用户态拷数据进来 */
static ssize_t hello_write(struct file *file, const char __user *ubuf,
                           size_t count, loff_t *ppos)
{
    ssize_t ret;
    size_t to_copy = min(count, (size_t)BUFFER_SIZE);

    if (mutex_lock_interruptible(&hello_mutex))
        return -ERESTARTSYS;

    if (copy_from_user(buffer, ubuf, to_copy)) {
        ret = -EFAULT;
    } else {
        buffer_len = to_copy;
        *ppos = to_copy;
        ret = to_copy;
    }

    mutex_unlock(&hello_mutex);
    pr_info("hello: wrote %zd bytes\n", ret);
    return ret;
}

/* 用户态 ioctl() -> 控制命令 */
static long hello_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    long ret = 0;

    switch (cmd) {
    case HELLO_IOCTL_CLEAR:
        if (mutex_lock_interruptible(&hello_mutex))
            return -ERESTARTSYS;
        memset(buffer, 0, BUFFER_SIZE);
        buffer_len = 0;
        mutex_unlock(&hello_mutex);
        pr_info("hello: buffer cleared via ioctl\n");
        break;

    case HELLO_IOCTL_GETSIZE:
        /* 把内核里的长度值写到用户态传入的指针 */
        if (put_user((int)buffer_len, (int __user *)arg))
            ret = -EFAULT;
        else
            pr_info("hello: ioctl GETSIZE -> %zu\n", buffer_len);
        break;

    default:
        ret = -ENOTTY;   /* 不认识的命令 */
    }

    return ret;
}

static const struct file_operations hello_fops = {
    .owner          = THIS_MODULE,
    .open           = hello_open,
    .release        = hello_release,
    .read           = hello_read,
    .write          = hello_write,
    .unlocked_ioctl = hello_ioctl,
    .llseek         = default_llseek,
};

static int __init hello_init(void)
{
    int ret;

    /* 固定主设备号 240，次设备号 0，共 1 个设备 */
    dev_num = MKDEV(HELLO_MAJOR, 0);
    ret = register_chrdev_region(dev_num, 1, DEVICE_NAME);
    if (ret < 0) {
        pr_err("hello: register_chrdev_region failed (major=%d busy?)\n",
               HELLO_MAJOR);
        return ret;
    }
    pr_info("hello: major=%d minor=%d\n", MAJOR(dev_num), MINOR(dev_num));

    cdev_init(&hello_cdev, &hello_fops);
    hello_cdev.owner = THIS_MODULE;
    ret = cdev_add(&hello_cdev, dev_num, 1);
    if (ret < 0) {
        pr_err("hello: cdev_add failed\n");
        goto err_unreg;
    }

    /* 内核 6.4 起 class_create() 去掉了 owner 参数（原来是 class_create(THIS_MODULE, name)） */
    hello_class = class_create(CLASS_NAME);
    if (IS_ERR(hello_class)) {
        ret = PTR_ERR(hello_class);
        pr_err("hello: class_create failed\n");
        goto err_cdev_del;
    }

    hello_device = device_create(hello_class, NULL, dev_num, NULL, DEVICE_NAME);
    if (IS_ERR(hello_device)) {
        ret = PTR_ERR(hello_device);
        pr_err("hello: device_create failed\n");
        goto err_class_destroy;
    }

    buffer = kzalloc(BUFFER_SIZE, GFP_KERNEL);
    if (!buffer) {
        ret = -ENOMEM;
        goto err_device_destroy;
    }
    buffer_len = 0;
    mutex_init(&hello_mutex);

    pr_info("hello: char device registered as /dev/%s\n", DEVICE_NAME);
    return 0;

err_device_destroy:
    device_destroy(hello_class, dev_num);
err_class_destroy:
    class_destroy(hello_class);
err_cdev_del:
    cdev_del(&hello_cdev);
err_unreg:
    unregister_chrdev_region(dev_num, 1);
    return ret;
}

static void __exit hello_exit(void)
{
    kfree(buffer);
    device_destroy(hello_class, dev_num);
    class_destroy(hello_class);
    cdev_del(&hello_cdev);
    unregister_chrdev_region(dev_num, 1);
    pr_info("hello: char device unregistered\n");
}

module_init(hello_init);
module_exit(hello_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Ayran");
MODULE_DESCRIPTION("Character device driver demo");
