# Hardware Setup

Steps to build the image, flash it, boot the Raspberry Pi 3 and connect the sensor.

## 1. Build the image
```
./build.sh
```
The SD card image is written to
`build/tmp/deploy/images/raspberrypi3/aesd-bme280-image-raspberrypi3.rootfs.wic.bz2`.
The first build takes 1 to 3 hours; later builds reuse the shared state cache and take minutes.

## 2. Flash the SD card
Insert the card in a USB card reader and find its device name:
```
lsblk -d -o NAME,SIZE,TRAN,RM,MODEL
```
The SD card shows `TRAN` = `usb` and `RM` = `1`. Then run, in a regular terminal (sudo asks for a password):
```
./flash.sh /dev/sdX
```
`flash.sh` refuses any device that is not a whole, removable USB disk, or that holds the running system. It shows the card contents and asks for confirmation before erasing it.

Manual equivalent:
```
udisksctl unmount -b /dev/sdX1
udisksctl unmount -b /dev/sdX2
bzcat build/tmp/deploy/images/raspberrypi3/aesd-bme280-image-raspberrypi3.rootfs.wic.bz2 | sudo dd of=/dev/sdX bs=4M conv=fsync status=progress && sync
```
A good write shows about 181 MB copied, and the card then has a `boot` (vfat) and a `root` (ext4) partition.

## 3. Boot and log in
Connect one of these before powering on:
- **Serial console:** USB to TTL cable, GND to pin 6, cable RX to pin 8 (TXD), cable TX to pin 10 (RXD), 115200 baud. Do not connect the cable's 5V wire.
- **Ethernet:** the image runs a DHCP client and the `dropbear` SSH server: `ssh root@<ip>`.

Log in as `root` with no password (development image only).

## 4. Check the boot
```
uname -a
ls /dev/i2c-*
lsmod | grep i2c
```
Result on our board:
```
Linux raspberrypi3 6.6.63-v7 #1 SMP Fri Dec  6 10:10:05 UTC 2024 armv7l GNU/Linux
/dev/i2c-1
i2c_dev                12288  0
```
`/dev/i2c-1` exists because `ENABLE_I2C = "1"` adds `dtparam=i2c1=on` to `config.txt`, and `i2c_dev` is loaded at boot by `/etc/modules-load.d/i2c-dev.conf`.
