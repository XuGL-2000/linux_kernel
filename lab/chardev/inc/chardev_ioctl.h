/*
 * chardev_ioctl.h -- 内核态与用户态共享的接口定义
 *
 * chardev.c（内核）和 userapp.c（用户态）都 include 这个文件，
 * 这样 ioctl 命令号、设备名只有一处定义，不会两边改漏。
 */
#ifndef CHRDEV_IOCTL_H
#define CHRDEV_IOCTL_H

#include <linux/ioctl.h>

#define DEVICE_NAME "hello"
#define HELLO_MAJOR 120   /* 120-127 是本地/实验用主设备号区间，120 当前空闲 */

/* ioctl 命令号：'h' 是魔数，避免和其他驱动撞车 */
#define HELLO_IOCTL_CLEAR   _IO('h', 1)         /* 清空内核缓冲区 */
#define HELLO_IOCTL_GETSIZE _IOR('h', 2, int)   /* 读取当前缓冲区长度 */

#endif /* CHRDEV_IOCTL_H */
