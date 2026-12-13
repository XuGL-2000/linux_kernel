# linux_kernel —— 内核模块实验

Ubuntu 24.04.5 / kernel 6.8.x，跑在 Hyper-V Gen2 上（Secure Boot 已关，未签名模块可以加载，
只会 taint 内核）。

## 目录结构

每个练习模块都是同一个骨架：`src/` 放实现，`inc/` 放**内核态与用户态共享**的头文件。

```
lab/
├── hello/
│   ├── inc/             (暂无共享定义，占位)
│   ├── src/hello.c
│   └── Makefile
├── chardev/
│   ├── inc/chardev_ioctl.h    DEVICE_NAME / HELLO_MAJOR / ioctl 号
│   ├── src/chardev.c          内核模块
│   ├── src/userapp.c          用户态测试
│   └── Makefile
├── netlink/
│   ├── inc/netlink_proto.h    NETLINK_TEST / MAX_PAYLOAD
│   ├── src/netlink_kernel.c
│   ├── src/netlink_user.c
│   └── Makefile
└── ringbuf/
    ├── inc/ringbuf_ioctl.h    DEVICE_NAME / RBUF_* 命令号
    ├── src/ringbuf.c
    ├── src/ringtest.c
    └── Makefile
```

`inc/` 的意义：ioctl 命令号、协议号、设备名这类**两边必须一致**的东西只写一次。
以前 chardev.c 和 userapp.c 各写一份 `_IO('h', 1)`，改一边忘一边就是内核返回 `ENOTTY`。

## 构建与运行

```bash
cd ~/lab/chardev && make
sudo insmod chardev.ko && sudo ./userapp && sudo rmmod chardev
```

| 模块 | 设备/接口 | 验证方式 |
|---|---|---|
| hello | 无设备节点 | `sudo dmesg \| grep hello` |
| chardev | `/dev/hello`（major 120） | `sudo ./userapp` |
| netlink | netlink proto 31 | `sudo ./netlink_user` |
| ringbuf | `/dev/ringbuf`（4 MB） | `sudo ./ringtest` |

## Makefile 要点

源码在子目录时，kbuild 需要把 `obj-m` 和 `-y` 分开写：

```make
obj-m      := chardev.o
chardev-y  := src/chardev.o
ccflags-y  += -I$(src)/inc
```

用户态程序则直接 `gcc -Iinc src/userapp.c`。

## 备注

- `class_create()` 自内核 6.4 起去掉 owner 参数，本仓库按新签名写。
- 构建产物（`*.ko` `*.o` `.*.cmd`）与用户态可执行文件均不入库。
