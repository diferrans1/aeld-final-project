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

## 5. Wire the sensor
The project uses a **BMP180 on a GY-68 board** (see #13). Power the Pi off before connecting wires.

| GY-68 pin | Raspberry Pi 3 pin |
| --------- | ------------------ |
| VCC       | Pin 1 (3.3V)       |
| GND       | Pin 6 (GND)        |
| SCL       | Pin 5 (GPIO3)      |
| SDA       | Pin 3 (GPIO2)      |
| 3.3       | Not connected      |

![BMP180 wiring](images/bmp180-wiring.png)

Pin 1 is the square pad in the inner column, at the end of the header farthest from the USB ports. Odd pins are in the inner column and even pins along the board edge. Never use the 5V pins (2 and 4): the Pi's SDA and SCL pins are not 5V tolerant.

## 6. Validate the I2C bus
```
i2cdetect -y 1
i2cget -y 1 0x77 0xD0
```
Result on our board: `i2cdetect` shows the sensor at `77`, and the chip ID register returns `0x55`, which identifies a BMP180. A BME280 would return `0x60` and a BMP280 `0x58`.

## 7. Read the sensor
```
bme280-reader -n 5
```
The app detects the chip by its ID and probes `0x76` then `0x77`. Result on our board:
```
found BMP180 (chip ID 0x55) at 0x77
temperature: 22.80 C  pressure: 992.44 hPa
```
The pressure is the station pressure. Weather reports give pressure adjusted to sea level, which reads higher (about 12 hPa per 100 m of altitude).

## 8. Reliability test
See [reliability-test.md](reliability-test.md) for the stability and sensor disconnect tests.
