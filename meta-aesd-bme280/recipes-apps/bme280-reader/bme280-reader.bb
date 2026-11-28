SUMMARY = "Read temperature and pressure from a BME280 over I2C"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

# Source lives in bme280-reader/ at the root of this repository.
FILESEXTRAPATHS:prepend := "${THISDIR}/../../..:"
SRC_URI = "file://bme280-reader/"

S = "${WORKDIR}/bme280-reader"

do_compile() {
	oe_runmake
}

do_install() {
	install -d ${D}${bindir}
	install -m 0755 ${S}/bme280-reader ${D}${bindir}/
}
