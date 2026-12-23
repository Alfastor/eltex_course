ifneq ($(KERNELRELEASE),)
obj-m := netlink_kernel.o
else
KDIR ?= /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)
KERNEL_CC ?= x86_64-linux-gnu-gcc-13
USER_CC ?= gcc
USER_CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -O2

.PHONY: all userspace kernel clean

all: userspace kernel

userspace: netlink_user

netlink_user: netlink_user.c
	$(USER_CC) $(USER_CFLAGS) -o $@ $<

kernel:
	$(MAKE) -C $(KDIR) M=$(PWD) CC=$(KERNEL_CC) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	rm -f netlink_user
endif
