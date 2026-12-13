# linux_kernel —— 内核模块实验

Ubuntu 24.04.5 / kernel 6.8.x，跑在 Hyper-V Gen2 上（Secure Boot 已关，未签名模块可以加载，
只会 taint 内核）。

## 目录结构

每个模块同一骨架：`src/` 放实现，`inc/` 放**内核态与用户态共享**的头文件，
编译产物统一进 `output/`。

```
lab/
├── Makefile                 ← 顶层聚合构建
├── output/                  ← 全部产物（被 .gitignore 忽略）
│   ├── hello/hello.ko
│   ├── chardev/{chardev.ko, userapp}
│   ├── netlink/{netlink_kernel.ko, netlink_user}
│   └── ringbuf/{ringbuf.ko, ringtest}
├── hello/
│   ├── inc/                 (暂无共享定义，占位)
│   ├── src/hello.c
│   └── Makefile
├── chardev/
│   ├── inc/chardev_ioctl.h  DEVICE_NAME / HELLO_MAJOR / ioctl 号
│   ├── src/chardev.c        内核模块
│   ├── src/userapp.c        用户态测试
│   └── Makefile
├── netlink/
│   ├── inc/netlink_proto.h  NETLINK_TEST / MAX_PAYLOAD
│   ├── src/netlink_kernel.c
│   ├── src/netlink_user.c
│   └── Makefile
└── ringbuf/
    ├── inc/ringbuf_ioctl.h  DEVICE_NAME / RBUF_* 命令号
    ├── src/ringbuf.c
    ├── src/ringtest.c
    └── Makefile
```

## 构建

```bash
cd ~/lab
make              # 编全部，产物进 output/<模块>/
make chardev      # 只编一个
make clean        # 清掉源码树中间文件 + 整个 output/
```

## 运行

```bash
cd ~/lab
sudo insmod output/chardev/chardev.ko && sudo ./output/chardev/userapp && sudo rmmod chardev
sudo insmod output/ringbuf/ringbuf.ko && sudo ./output/ringbuf/ringtest  && sudo rmmod ringbuf
sudo insmod output/netlink/netlink_kernel.ko && sudo ./output/netlink/netlink_user && sudo rmmod netlink_kernel
sudo insmod output/hello/hello.ko && sudo dmesg | grep hello && sudo rmmod hello
```

| 模块 | 设备/接口 | 验证方式 |
|---|---|---|
| hello | 无设备节点 | `sudo dmesg \| grep hello` |
| chardev | `/dev/hello`（major 120） | `./output/chardev/userapp` |
| netlink | netlink proto 31 | `./output/netlink/netlink_user` |
| ringbuf | `/dev/ringbuf`（4 MB） | `./output/ringbuf/ringtest`（环绕）、`./output/ringbuf/ringpoll`（阻塞/poll） |

## ringbuf 的 I/O 语义

跟 `kfifo` / `pipe` 一致，不是"读空返回 0"的简化写法：

| 场景 | 阻塞模式 | `O_NONBLOCK` |
|---|---|---|
| 空时 `read()` | 睡在 `rbuf_rq` 上，有数据被唤醒 | 立即返回 `-EAGAIN` |
| 满时 `write()` | 睡在 `rbuf_wq` 上，腾出空间被唤醒 | 立即返回 `-EAGAIN` |
| `poll()` | 有数据 `POLLIN`，有空间 `POLLOUT` | 同左 |

> 踩过的坑：把"空读返回 0"改成阻塞后，`ringtest` 这种**单线程自己生产自己消费**的程序会
> 死锁——写满时阻塞、又没人读。它现在用 `O_NONBLOCK` + 处理 `EAGAIN` 来轮转。

## Makefile 要点

源码在子目录时，kbuild 要把 `obj-m` 和 `-y` 分开写；产物用 `mv` 移到 `OUTDIR`：

```make
MODNAME := chardev
OUTDIR  ?= $(CURDIR)/../output/$(MODNAME)

obj-m      := chardev.o
chardev-y  := src/chardev.o
ccflags-y  += -I$(src)/inc

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
	@mkdir -p $(OUTDIR) && mv -f $(MODNAME).ko $(OUTDIR)/
	gcc -O2 -Wall -o $(OUTDIR)/userapp src/userapp.c -Iinc
```

kbuild 仍会在模块目录留下 `.o` / `.mod` / `Module.symvers` 等中间文件（增量编译需要），
它们已被 `.gitignore` 忽略，`make clean` 会一并清掉。

## 备注

- `class_create()` 自内核 6.4 起去掉 owner 参数，本仓库按新签名写。
- `inc/` 里是两边必须一致的常量（ioctl 号、协议号、设备名），改一处即全局生效。
