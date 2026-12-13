# linux_kernel —— 内核模块实验

Ubuntu 24.04.5 / kernel 6.8.0-149-generic，跑在 Hyper-V Gen2 上（Secure Boot 已关，
所以未签名模块可以加载，只会 taint 内核）。

## 目录结构

```
lab_src/
├── hello/      最小模块：pr_info 打印，验证 insmod / rmmod
├── chardev/    字符设备：major 120，read/write/lseek + ioctl(CLEAR / GETSIZE)
├── netlink/    netlink 协议 31：内核↔用户态双向收发、内核主动推送
└── ringbuf/    4 MB 环形缓冲设备：跨 wrap 读写一致性校验
```

每个目录各自独立，进去 `make` 即可。

## 构建与运行

```bash
cd ~/lab_src/chardev && make
sudo insmod chardev.ko && sudo ./userapp && sudo rmmod chardev
```

| 模块 | 设备/接口 | 验证方式 |
|---|---|---|
| hello | 无设备节点 | `sudo dmesg \| grep hello` |
| chardev | `/dev/hello` | `sudo ./userapp` |
| netlink | netlink proto 31 | `./netlink_user`（需要 root 或已设权限） |
| ringbuf | `/dev/ringbuf` | `sudo ./ringtest` |

## 备注

- `class_create()` 自内核 6.4 起去掉 owner 参数，本仓库按 6.8 的签名写。
- 构建产物（`*.ko` `*.o` `.*.cmd`）与用户态可执行文件均不入库，见 `.gitignore`。
- 忘记密码/换机器：见宿主机的 `虚拟机实验\WIKI.md`。
