# chardev 模块：内核模块 + 用户态测试程序
# 只把可交付产物（.ko / .so* / 可执行文件）挪到 output/
MODNAME := chardev
OUTDIR  ?= $(CURDIR)/../output/$(MODNAME)

obj-m      := chardev.o
chardev-y  := src/chardev.o
ccflags-y  += -I$(src)/inc

KDIR := /lib/modules/$(shell uname -r)/build

all:
	@mkdir -p $(OUTDIR)
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
	gcc -O2 -Wall -o $(OUTDIR)/userapp src/userapp.c -Iinc
	@$(MAKE) --no-print-directory collect

collect:
	@mkdir -p $(OUTDIR)
	@mv -f *.ko  $(OUTDIR)/ 2>/dev/null || true
	@mv -f *.so* $(OUTDIR)/ 2>/dev/null || true
	@echo "  -> $(OUTDIR)"
	@ls -1 $(OUTDIR) | sed 's/^/       /'

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f src/*.o src/.*.cmd
	rm -f $(OUTDIR)/*.ko $(OUTDIR)/*.so $(OUTDIR)/*.so.* $(OUTDIR)/userapp

.PHONY: all collect clean
