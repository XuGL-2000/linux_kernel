/*
 * ringbuf_ioctl.h -- 内核态与用户态共享的接口定义
 */
#ifndef RINGBUF_IOCTL_H
#define RINGBUF_IOCTL_H

#include <linux/ioctl.h>

#define DEVICE_NAME "ringbuf"

#define RBUF_GETSIZE _IOR('r', 1, int)   /* 总容量 */
#define RBUF_GETUSED _IOR('r', 2, int)   /* 已用字节数 */
#define RBUF_GETFREE _IOR('r', 3, int)   /* 剩余空间 */
#define RBUF_CLEAR   _IO('r', 4)         /* 清空 */

#endif /* RINGBUF_IOCTL_H */
