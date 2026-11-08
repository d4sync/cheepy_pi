obj-m += st7789-mosaic.o

KDIR ?= /lib/modules/$(shell uname -r)/build

all: modules st7789-mosaic.dtbo

modules:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules

st7789-mosaic.dtbo: st7789-mosaic-overlay.dts
	dtc -@ -I dts -O dtb -o $@ $<

install: all
	sudo $(MAKE) -C $(KDIR) M=$(CURDIR) modules_install
	sudo cp st7789-mosaic.dtbo /boot/firmware/overlays/
	sudo depmod -a

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f st7789-mosaic.dtbo
