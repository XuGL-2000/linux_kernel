#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/vmalloc.h>
#include <linux/string.h>
#include <linux/ioctl.h>

#define DEVICE_NAME "ringbuf"
#define CLASS_NAME  "ringbuf_class"
#define RING_SIZE   (4 * 1024 * 1024)   /* 4MB */
#define RBUF_MAJOR  121

#define RBUF_GETSIZE  _IOR('r', 1, int)   /* 总容量 */
#define RBUF_GETUSED  _IOR('r', 2, int)   /* 已用字节数 */
#define RBUF_GETFREE  _IOR('r', 3, int)   /* 剩余空间 */
#define RBUF_CLEAR    _IO('r', 4)         /* 清空 */

static dev_t dev_num;
static struct cdev rbuf_cdev;
static struct class *rbuf_class;
static struct device *rbuf_device;

static char *ring;                  /* 环形缓冲区数据区（vmalloc 4MB） */
static const size_t ring_size = RING_SIZE;
static size_t head;                 /* 写指针 */
static size_t used;                 /* 已用字节数 */

static struct mutex rbuf_mutex;

static int rbuf_open(struct inode *inode, struct file *file)
{
    pr_info("ringbuf: opened\n");
    return 0;
}

static int rbuf_release(struct inode *inode, struct file *file)
{
    pr_info("ringbuf: closed\n");
    return 0;
}

/* 读：从读指针（head-used）取走数据，返回实际读取字节数 */
static ssize_t rbuf_read(struct file *file, char __user *ubuf, size_t count, loff_t *ppos)
{
    ssize_t ret;
    size_t to_read, tail, first;

    if (mutex_lock_interruptible(&rbuf_mutex))
        return -ERESTARTSYS;

    to_read = min(count, used);
    if (to_read == 0) {
        ret = 0;               /* 缓冲区空，返回 0（无数据） */
        goto out;
    }

    tail = (head + ring_size - used) % ring_size;   /* 读指针 = 最旧数据的位置 */
    first = min(to_read, ring_size - tail);          /* 第一段（tail 到末尾） */

    if (copy_to_user(ubuf, ring + tail, first)) {
        ret = -EFAULT;
        goto out;
    }
    if (to_read > first) {                            /* 第二段（从头继续，环绕） */
        if (copy_to_user(ubuf + first, ring, to_read - first)) {
            ret = -EFAULT;
            goto out;
        }
    }

    used -= to_read;
    ret = to_read;

out:
    mutex_unlock(&rbuf_mutex);
    return ret;
}

/* 写：写入写指针位置，返回实际写入字节数（空间不足时写满即止） */
static ssize_t rbuf_write(struct file *file, const char __user *ubuf, size_t count, loff_t *ppos)
{
    ssize_t ret;
    size_t to_write, first;

    if (mutex_lock_interruptible(&rbuf_mutex))
        return -ERESTARTSYS;

    to_write = min(count, ring_size - used);
    if (to_write == 0) {
        ret = 0;               /* 缓冲区满，写不下 */
        goto out;
    }

    first = min(to_write, ring_size - head);           /* 第一段（head 到末尾） */

    if (copy_from_user(ring + head, ubuf, first)) {
        ret = -EFAULT;
        goto out;
    }
    if (to_write > first) {                            /* 第二段（从头继续，环绕） */
        if (copy_from_user(ring, ubuf + first, to_write - first)) {
            ret = -EFAULT;
            goto out;
        }
    }

    head = (head + to_write) % ring_size;
    used += to_write;
    ret = to_write;

out:
    mutex_unlock(&rbuf_mutex);
    return ret;
}

static long rbuf_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    long ret = 0;

    switch (cmd) {
    case RBUF_GETSIZE:
        ret = put_user((int)ring_size, (int __user *)arg);
        break;
    case RBUF_GETUSED:
        if (mutex_lock_interruptible(&rbuf_mutex))
            return -ERESTARTSYS;
        ret = put_user((int)used, (int __user *)arg);
        mutex_unlock(&rbuf_mutex);
        break;
    case RBUF_GETFREE:
        if (mutex_lock_interruptible(&rbuf_mutex))
            return -ERESTARTSYS;
        ret = put_user((int)(ring_size - used), (int __user *)arg);
        mutex_unlock(&rbuf_mutex);
        break;
    case RBUF_CLEAR:
        if (mutex_lock_interruptible(&rbuf_mutex))
            return -ERESTARTSYS;
        head = 0;
        used = 0;
        mutex_unlock(&rbuf_mutex);
        pr_info("ringbuf: cleared\n");
        break;
    default:
        ret = -ENOTTY;
    }
    return ret;
}

static const struct file_operations rbuf_fops = {
    .owner          = THIS_MODULE,
    .open           = rbuf_open,
    .release        = rbuf_release,
    .read           = rbuf_read,
    .write          = rbuf_write,
    .unlocked_ioctl = rbuf_ioctl,
};

static int __init rbuf_init(void)
{
    int ret;

    ring = vmalloc(RING_SIZE);
    if (!ring) {
        pr_err("ringbuf: vmalloc failed\n");
        return -ENOMEM;
    }
    head = 0;
    used = 0;
    mutex_init(&rbuf_mutex);

    dev_num = MKDEV(RBUF_MAJOR, 0);
    ret = register_chrdev_region(dev_num, 1, DEVICE_NAME);
    if (ret < 0) {
        pr_err("ringbuf: register_chrdev_region failed\n");
        vfree(ring);
        return ret;
    }

    cdev_init(&rbuf_cdev, &rbuf_fops);
    rbuf_cdev.owner = THIS_MODULE;
    ret = cdev_add(&rbuf_cdev, dev_num, 1);
    if (ret < 0)
        goto err_unreg;

    /* 内核 6.4 起 class_create() 去掉了 owner 参数 */
    rbuf_class = class_create(CLASS_NAME);
    if (IS_ERR(rbuf_class)) {
        ret = PTR_ERR(rbuf_class);
        goto err_cdev_del;
    }

    rbuf_device = device_create(rbuf_class, NULL, dev_num, NULL, DEVICE_NAME);
    if (IS_ERR(rbuf_device)) {
        ret = PTR_ERR(rbuf_device);
        goto err_class_destroy;
    }

    pr_info("ringbuf: registered /dev/%s (major=%d, size=%zu bytes)\n",
            DEVICE_NAME, RBUF_MAJOR, ring_size);
    return 0;

err_class_destroy:
    class_destroy(rbuf_class);
err_cdev_del:
    cdev_del(&rbuf_cdev);
err_unreg:
    unregister_chrdev_region(dev_num, 1);
    vfree(ring);
    return ret;
}

static void __exit rbuf_exit(void)
{
    device_destroy(rbuf_class, dev_num);
    class_destroy(rbuf_class);
    cdev_del(&rbuf_cdev);
    unregister_chrdev_region(dev_num, 1);
    vfree(ring);
    pr_info("ringbuf: unregistered\n");
}

module_init(rbuf_init);
module_exit(rbuf_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Ayran");
MODULE_DESCRIPTION("4MB ring buffer character device");
