# ringbuf 模块：4MB 环形缓冲区字符设备 + 一个用户态压力测试程序
obj-m      := ringbuf.o
ringbuf-y  := src/ringbuf.o
ccflags-y  += -I$(src)/inc

KDIR := /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
	gcc -O2 -Wall -o ringtest src/ringtest.c -Iinc

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f ringtest
