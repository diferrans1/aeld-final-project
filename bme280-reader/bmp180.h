#ifndef BMP180_H
#define BMP180_H

/* Shared by the bme280-reader app and the aesd-bmp180 kernel driver. */
#ifdef __KERNEL__
#include <linux/types.h>
#else
#include <stdint.h>
#endif

/* Register map (BMP180 datasheet, section 5) */
#define BMP180_ADDR          0x77  /* fixed, cannot be changed */
#define BMP180_REG_CALIB     0xAA
#define BMP180_REG_CHIP_ID   0xD0
#define BMP180_REG_CTRL_MEAS 0xF4
#define BMP180_REG_OUT_MSB   0xF6

#define BMP180_CHIP_ID       0x55
#define BMP180_CALIB_LEN     22    /* 0xAA..0xBF: AC1..MD, big endian */

#define BMP180_CMD_TEMP      0x2E
#define BMP180_CMD_PRESS     0x34  /* OR with (oss << 6) */
#define BMP180_SCO           0x20  /* start of conversion, clears when done */

/* Oversampling: 3 = ultra high resolution (25.5 ms, 0.03 hPa RMS noise) */
#define BMP180_OSS           3

struct bmp180_calib {
	int16_t  ac1;
	int16_t  ac2;
	int16_t  ac3;
	uint16_t ac4;
	uint16_t ac5;
	uint16_t ac6;
	int16_t  b1;
	int16_t  b2;
	int16_t  mb;
	int16_t  mc;
	int16_t  md;
};

/* Parse the 22 calibration bytes read from 0xAA. Returns -1 if any word is 0x0000 or 0xFFFF. */
int bmp180_parse_calib(const uint8_t raw[BMP180_CALIB_LEN], struct bmp180_calib *cal);

/* Raw pressure from the 3 bytes read at 0xF6 after a pressure conversion. */
int32_t bmp180_parse_up(const uint8_t raw[3], int oss);

/* Temperature in 0.1 degC (e.g. 150 = 15.0 degC). Also returns b5 for the pressure step. */
int32_t bmp180_compensate_temp(const struct bmp180_calib *cal, int32_t ut, int32_t *b5);

/* Pressure in Pa. Returns 0 if the calibration data would cause a division by zero. */
int32_t bmp180_compensate_press(const struct bmp180_calib *cal, int32_t up, int32_t b5, int oss);

#endif
