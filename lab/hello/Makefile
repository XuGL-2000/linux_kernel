# hello 模块：源码在 src/，共享头文件在 inc/，产物进 output/hello/
MODNAME := hello
OUTDIR  ?= $(CURDIR)/../output/$(MODNAME)

obj-m     := hello.o
hello-y   := src/hello.o
ccflags-y += -I$(src)/inc

KDIR := /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
	@mkdir -p $(OUTDIR) && mv -f $(MODNAME).ko $(OUTDIR)/
	@echo "  -> $(OUTDIR)/$(MODNAME).ko"

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f src/*.o src/.*.cmd $(OUTDIR)/$(MODNAME).ko
