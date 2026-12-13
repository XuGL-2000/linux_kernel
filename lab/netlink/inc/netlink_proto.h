/*
 * netlink_proto.h -- 内核态与用户态共享的协议定义
 *
 * netlink_kernel.c（内核）与 netlink_user.c（用户态）必须用同一个协议号，
 * 否则 socket() 建立的通道对不上。放在这里强制两边一致。
 */
#ifndef NETLINK_PROTO_H
#define NETLINK_PROTO_H

/* 自定义 netlink 协议号。0-31 里的 31 常用于实验（NETLINK_USERSOCK 之上） */
#define NETLINK_TEST 31

#define MAX_PAYLOAD  1024

#endif /* NETLINK_PROTO_H */
