# Out-of-tree build of the aesd-bmp180 kernel module.
ifneq ($(KERNELRELEASE),)
obj-m := aesd-bmp180.o
aesd-bmp180-objs := aesd_bmp180_drv.o bmp180_calc.o
ccflags-y := -I$(src)/../bme280-reader
else
KERNEL_SRC ?= /lib/modules/$(shell uname -r)/build

all:
	$(MAKE) -C $(KERNEL_SRC) M=$(CURDIR) modules

modules_install:
	$(MAKE) -C $(KERNEL_SRC) M=$(CURDIR) modules_install

clean:
	$(MAKE) -C $(KERNEL_SRC) M=$(CURDIR) clean
endif
