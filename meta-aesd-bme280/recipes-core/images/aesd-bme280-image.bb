SUMMARY = "Minimal Raspberry Pi 3 image with I2C support for the BME280"

require recipes-core/images/core-image-minimal.bb

IMAGE_INSTALL:append = " i2c-tools kernel-module-i2c-dev bme280-reader kernel-module-aesd-bmp180"

IMAGE_FEATURES += "ssh-server-dropbear"

# Development only: root login over serial and SSH without a password
IMAGE_FEATURES += "allow-empty-password empty-root-password allow-root-login"

# BMP180 device tree overlay on the boot partition
IMAGE_BOOT_FILES:append = " devicetree/aesd-bmp180.dtbo;overlays/aesd-bmp180.dtbo"
do_image_wic[depends] += "aesd-bmp180-overlay:do_deploy"
