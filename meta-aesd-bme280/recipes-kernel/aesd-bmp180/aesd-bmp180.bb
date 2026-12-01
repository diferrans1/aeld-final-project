SUMMARY = "Kernel driver for the Bosch BMP180, readings at /dev/bmp180"
LICENSE = "GPL-2.0-only & MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/GPL-2.0-only;md5=801f80980d171dd6425610833a22dbe6 \
                    file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

inherit module

# Driver source in bmp180-driver/, shared compensation code in bme280-reader/.
FILESEXTRAPATHS:prepend := "${THISDIR}/../../..:"
SRC_URI = "file://bmp180-driver/ \
           file://bme280-reader/bmp180.c \
           file://bme280-reader/bmp180.h"

S = "${WORKDIR}/bmp180-driver"

RPROVIDES:${PN} += "kernel-module-aesd-bmp180"

# Load at boot; the overlay creates the device so the driver binds.
KERNEL_MODULE_AUTOLOAD += "aesd-bmp180"
