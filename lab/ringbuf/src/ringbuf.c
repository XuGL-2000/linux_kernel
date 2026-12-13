/*
 * ringbuf.c -- 4 MB 环形缓冲区字符设备
 *
 * 语义（跟 kfifo / pipe 保持一致）：
 *   - 空时读：非阻塞 O_NONBLOCK 返回 -EAGAIN；阻塞模式睡在 rbuf_rq 上等数据
 *   - 满时写：非阻塞返回 -EAGAIN；阻塞模式睡在 rbuf_wq 上等空间
 *   - 支持 poll()/select()/epoll()：有数据 POLLIN，有空间 POLLOUT
 *   - 满时不覆盖旧数据（生产者-消费者语义，不是"最新优先"日志）
 *
 * 数据布局：
 *   head        写指针（下一个要写的字节位置）
 *   used        当前有效字节数
 *   读指针      (head + ring_size - used) % ring_size，不单独存
 */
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
#include <linux/wait.h>
#include <linux/poll.h>
#include <linux/sched.h>

#include "ringbuf_ioctl.h"   /* DEVICE_NAME 与 RBUF_* 命令号 */

#define CLASS_NAME  "ringbuf_class"
#define RING_SIZE   (4 * 1024 * 1024)   /* 4MB */
#define RBUF_MAJOR  121

static dev_t dev_num;
static struct cdev rbuf_cdev;
static struct class *rbuf_class;
static struct device *rbuf_device;

static char *ring;                  /* 环形缓冲区数据区（vmalloc 4MB） */
static const size_t ring_size = RING_SIZE;
static size_t head;                 /* 写指针 */
static size_t used;                 /* 已用字节数 */

static struct mutex rbuf_mutex;
static wait_queue_head_t rbuf_rq;   /* 可读等待队列（有数据就唤醒） */
static wait_queue_head_t rbuf_wq;   /* 可写等待队列（腾出空间就唤醒） */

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

/*
 * 读：从最旧数据开始取。空则阻塞等待（除非 O_NONBLOCK）。
 * 注意第二段拷贝若失败，第一段已经进用户空间了，按"已拷贝字节数"返回，
 * 否则调用方会重复读同一段数据。
 */
static ssize_t rbuf_read(struct file *file, char __user *ubuf, size_t count, loff_t *ppos)
{
    ssize_t ret;
    size_t tail, first, done = 0;
    bool nonblock = (file->f_flags & O_NONBLOCK);

    if (mutex_lock_interruptible(&rbuf_mutex))
        return -ERESTARTSYS;

    while (used == 0) {
        mutex_unlock(&rbuf_mutex);
        if (nonblock)
            return -EAGAIN;
        if (wait_event_interruptible(rbuf_rq, READ_ONCE(used) > 0))
            return -ERESTARTSYS;
        if (mutex_lock_interruptible(&rbuf_mutex))
            return -ERESTARTSYS;
    }

    tail  = (head + ring_size - used) % ring_size;  /* 最旧数据位置 */
    first = min(count, ring_size - tail);            /* 第一段：tail 到末尾 */
    first = min(first, used);

    if (copy_to_user(ubuf, ring + tail, first)) {
        ret = -EFAULT;
        goto out;
    }
    done = first;

    if (count > first) {                             /* 第二段：从头继续（环绕） */
        size_t second = min(count - first, used - first);
        if (second) {
            if (copy_to_user(ubuf + first, ring, second)) {
                ret = done;                          /* 已交付的部分照实算 */
                goto out;
            }
            done += second;
        }
    }

    used -= done;
    ret = done;

out:
    mutex_unlock(&rbuf_mutex);
    if (done)
        wake_up_interruptible(&rbuf_wq);   /* 腾出空间，唤醒等写的人 */
    return ret;
}

/*
 * 写：满则阻塞等待（除非 O_NONBLOCK）。同样，部分写入时按实际写入量更新 head/used。
 */
static ssize_t rbuf_write(struct file *file, const char __user *ubuf, size_t count, loff_t *ppos)
{
    ssize_t ret;
    size_t first, done = 0;
    bool nonblock = (file->f_flags & O_NONBLOCK);

    if (mutex_lock_interruptible(&rbuf_mutex))
        return -ERESTARTSYS;

    while (used == ring_size) {
        mutex_unlock(&rbuf_mutex);
        if (nonblock)
            return -EAGAIN;
        if (wait_event_interruptible(rbuf_wq, READ_ONCE(used) < ring_size))
            return -ERESTARTSYS;
        if (mutex_lock_interruptible(&rbuf_mutex))
            return -ERESTARTSYS;
    }

    first = min(count, ring_size - head);            /* 第一段：head 到末尾 */
    first = min(first, ring_size - used);            /* 不能越界覆盖未读数据 */

    if (copy_from_user(ring + head, ubuf, first)) {
        ret = -EFAULT;
        goto out;
    }
    done = first;

    if (count > first) {                             /* 第二段：从头继续（环绕） */
        size_t second = min(count - first, ring_size - used - first);
        if (second) {
            if (copy_from_user(ring, ubuf + first, second)) {
                ret = done;
                goto out;
            }
            done += second;
        }
    }

    head = (head + done) % ring_size;
    used += done;
    ret = done;

out:
    mutex_unlock(&rbuf_mutex);
    if (done)
        wake_up_interruptible(&rbuf_rq);   /* 有数据了，唤醒等读的人 */
    return ret;
}

static __poll_t rbuf_poll(struct file *file, poll_table *wait)
{
    __poll_t mask = 0;

    mutex_lock(&rbuf_mutex);
    poll_wait(file, &rbuf_rq, wait);    /* 数据到达时唤醒 */
    poll_wait(file, &rbuf_wq, wait);    /* 空间释放时唤醒 */
    if (used > 0)
        mask |= EPOLLIN | EPOLLRDNORM;
    if (used < ring_size)
        mask |= EPOLLOUT | EPOLLWRNORM;
    mutex_unlock(&rbuf_mutex);

    return mask;
}

static long rbuf_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    long ret = 0;
    int val;

    switch (cmd) {
    case RBUF_GETSIZE:
        ret = put_user((int)ring_size, (int __user *)arg);
        break;
    case RBUF_GETUSED:
        if (mutex_lock_interruptible(&rbuf_mutex))
            return -ERESTARTSYS;
        val = (int)used;
        mutex_unlock(&rbuf_mutex);
        ret = put_user(val, (int __user *)arg);
        break;
    case RBUF_GETFREE:
        if (mutex_lock_interruptible(&rbuf_mutex))
            return -ERESTARTSYS;
        val = (int)(ring_size - used);
        mutex_unlock(&rbuf_mutex);
        ret = put_user(val, (int __user *)arg);
        break;
    case RBUF_CLEAR:
        if (mutex_lock_interruptible(&rbuf_mutex))
            return -ERESTARTSYS;
        head = 0;
        used = 0;
        mutex_unlock(&rbuf_mutex);
        wake_up_interruptible(&rbuf_wq);   /* 清空后空间全回来了 */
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
    .poll           = rbuf_poll,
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
    init_waitqueue_head(&rbuf_rq);
    init_waitqueue_head(&rbuf_wq);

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

    pr_info("ringbuf: registered /dev/%s (major=%d, size=%zu bytes, blocking+poll)\n",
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
MODULE_DESCRIPTION("4MB ring buffer character device with blocking read and poll");
