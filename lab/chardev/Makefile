# chardev 模块：内核模块 + 用户态测试程序，产物进 output/chardev/
MODNAME := chardev
OUTDIR  ?= $(CURDIR)/../output/$(MODNAME)

obj-m      := chardev.o
chardev-y  := src/chardev.o
ccflags-y  += -I$(src)/inc

KDIR := /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
	@mkdir -p $(OUTDIR) && mv -f $(MODNAME).ko $(OUTDIR)/
	gcc -O2 -Wall -o $(OUTDIR)/userapp src/userapp.c -Iinc
	@echo "  -> $(OUTDIR)/$(MODNAME).ko"
	@echo "  -> $(OUTDIR)/userapp"

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f src/*.o src/.*.cmd $(OUTDIR)/$(MODNAME).ko $(OUTDIR)/userapp
