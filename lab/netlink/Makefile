# netlink 模块：内核模块 + 一个用户态测试程序
obj-m             := netlink_kernel.o
netlink_kernel-y  := src/netlink_kernel.o
ccflags-y         += -I$(src)/inc

KDIR := /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
	gcc -O2 -Wall -o netlink_user src/netlink_user.c -Iinc

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f netlink_user
