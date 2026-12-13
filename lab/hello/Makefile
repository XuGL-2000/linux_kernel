# hello 模块：源码在 src/，共享头文件在 inc/
# 只把可交付产物（.ko / .so*）挪到 output/，中间文件留给增量编译
MODNAME := hello
OUTDIR  ?= $(CURDIR)/../output/$(MODNAME)

obj-m     := hello.o
hello-y   := src/hello.o
ccflags-y += -I$(src)/inc

KDIR := /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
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
	rm -f $(OUTDIR)/*.ko $(OUTDIR)/*.so $(OUTDIR)/*.so.*

.PHONY: all collect clean
