ifneq ($(KERNELRELEASE),)
obj-m := blacklist.o
else
KDIR ?= /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)
KERNEL_CC ?= $(shell sed -n 's/^CONFIG_CC_VERSION_TEXT="\([^ ]*\).*/\1/p' $(KDIR)/.config)
KERNEL_CC_ARG = $(if $(strip $(KERNEL_CC)),CC=$(KERNEL_CC),)

.PHONY: all kernel clean

all: kernel

kernel:
	$(MAKE) -C $(KDIR) M=$(PWD) $(KERNEL_CC_ARG) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
endif
