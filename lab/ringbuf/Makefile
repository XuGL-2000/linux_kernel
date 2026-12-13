# ringbuf 模块：4MB 环形缓冲区字符设备 + 压力测试程序
# 只把可交付产物（.ko / .so* / 可执行文件）挪到 output/
MODNAME := ringbuf
OUTDIR  ?= $(CURDIR)/../output/$(MODNAME)

obj-m      := ringbuf.o
ringbuf-y  := src/ringbuf.o
ccflags-y  += -I$(src)/inc

KDIR := /lib/modules/$(shell uname -r)/build

all:
	@mkdir -p $(OUTDIR)
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
	gcc -O2 -Wall -o $(OUTDIR)/ringtest src/ringtest.c -Iinc
	gcc -O2 -Wall -o $(OUTDIR)/ringpoll src/ringpoll.c -Iinc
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
	rm -f $(OUTDIR)/*.ko $(OUTDIR)/*.so $(OUTDIR)/*.so.* $(OUTDIR)/ringtest $(OUTDIR)/ringpoll

.PHONY: all collect clean
