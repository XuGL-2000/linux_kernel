# 顶层聚合构建：在 lab/ 下 make 一次编完全部模块
#
#   make           编译全部，产物进 output/<模块>/
#   make clean     清理源码树中间文件 + 整个 output/
#   make chardev   只编某一个

MODULES := hello chardev netlink ringbuf
OUTDIR  := $(CURDIR)/output

.PHONY: all clean $(MODULES)

all: $(MODULES)

$(MODULES):
	@$(MAKE) --no-print-directory -C $@ OUTDIR=$(OUTDIR)/$@

clean:
	@for d in $(MODULES); do $(MAKE) --no-print-directory -C $$d clean; done
	@rm -rf $(OUTDIR)
	@echo "== 清理完成（含 output/）"
