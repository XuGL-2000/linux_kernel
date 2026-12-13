obj-m += ringbuf.o

KDIR := /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules
	gcc -o ringtest ringtest.c

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	rm -f ringtest
