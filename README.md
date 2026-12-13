# 内核模块实验

Ubuntu 24.04.5 (kernel 6.8.0-149-generic) / Hyper-V 上的 Linux 内核模块练习。

## 目录

| 路径 | 内容 |
|---|---|
| `lab/hello/` | 最小模块：`pr_info` 打印，验证 `insmod`/`rmmod` |
| `lab-src/hello.c` | 同上，独立版本 |
| `lab-src/chardev/` | 字符设备：注册 major 120、`read`/`write`/`lseek`、两个 ioctl（CLEAR / GETSIZE） |
| `lab-src/ringbuf/` | 4 MB 环形缓冲设备：跨 wrap 读写一致性校验 |
| `lab-src/netlink/` | netlink 协议 31：内核↔用户态双向收发 + 内核主动推送 |

## 构建与运行

```bash
cd ~/lab-src/chardev && make
sudo insmod chardev.ko && sudo ./userapp && sudo rmmod chardev
```

构建产物（`*.ko` `*.o` `*.cmd` 等）已在 `.gitignore` 里忽略，仓库只存源码。

## 备注

- `class_create()` 在内核 6.4 起去掉了 owner 参数，本仓库代码按 6.8 的签名写。
- VM 是 Hyper-V Gen2，Secure Boot 已关，所以未签名模块可以加载（只会 taint 内核）。
