obj-m += netlink_kernel.o

KDIR := /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules
	gcc -o netlink_user netlink_user.c

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	rm -f netlink_user
