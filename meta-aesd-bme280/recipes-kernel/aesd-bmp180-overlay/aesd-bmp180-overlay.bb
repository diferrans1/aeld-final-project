SUMMARY = "Device tree overlay that adds the BMP180 on I2C1 for the aesd-bmp180 driver"

inherit devicetree

COMPATIBLE_MACHINE = "^rpi$"

SRC_URI = "file://aesd-bmp180.dts"
