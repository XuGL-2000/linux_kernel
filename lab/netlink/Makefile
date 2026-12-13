# netlink 模块：内核模块 + 用户态测试程序，产物进 output/netlink/
MODNAME := netlink_kernel
OUTDIR  ?= $(CURDIR)/../output/netlink

obj-m            := netlink_kernel.o
netlink_kernel-y := src/netlink_kernel.o
ccflags-y        += -I$(src)/inc

KDIR := /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
	@mkdir -p $(OUTDIR) && mv -f $(MODNAME).ko $(OUTDIR)/
	gcc -O2 -Wall -o $(OUTDIR)/netlink_user src/netlink_user.c -Iinc
	@echo "  -> $(OUTDIR)/$(MODNAME).ko"
	@echo "  -> $(OUTDIR)/netlink_user"

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f src/*.o src/.*.cmd $(OUTDIR)/$(MODNAME).ko $(OUTDIR)/netlink_user
