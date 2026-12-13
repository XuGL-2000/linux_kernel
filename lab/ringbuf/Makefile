# ringbuf 模块：4MB 环形缓冲区字符设备 + 压力测试程序，产物进 output/ringbuf/
MODNAME := ringbuf
OUTDIR  ?= $(CURDIR)/../output/$(MODNAME)

obj-m      := ringbuf.o
ringbuf-y  := src/ringbuf.o
ccflags-y  += -I$(src)/inc

KDIR := /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
	@mkdir -p $(OUTDIR) && mv -f $(MODNAME).ko $(OUTDIR)/
	gcc -O2 -Wall -o $(OUTDIR)/ringtest src/ringtest.c -Iinc
	@echo "  -> $(OUTDIR)/$(MODNAME).ko"
	@echo "  -> $(OUTDIR)/ringtest"

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f src/*.o src/.*.cmd $(OUTDIR)/$(MODNAME).ko $(OUTDIR)/ringtest
