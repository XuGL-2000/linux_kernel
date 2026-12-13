# chardev 模块：内核模块 + 一个用户态测试程序
obj-m      := chardev.o
chardev-y  := src/chardev.o
ccflags-y  += -I$(src)/inc

KDIR := /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
	gcc -O2 -Wall -o userapp src/userapp.c -Iinc

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f userapp
