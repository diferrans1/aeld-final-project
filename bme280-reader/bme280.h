#ifndef BME280_H
#define BME280_H

#include <stdint.h>

/* Register map (BME280 datasheet, section 5) */
#define BME280_REG_CALIB00   0x88
#define BME280_REG_CHIP_ID   0xD0
#define BME280_REG_RESET     0xE0
#define BME280_REG_STATUS    0xF3
#define BME280_REG_CTRL_MEAS 0xF4
#define BME280_REG_CONFIG    0xF5
#define BME280_REG_PRESS_MSB 0xF7

#define BME280_CHIP_ID       0x60
#define BMP280_CHIP_ID       0x58

#define BME280_CALIB_LEN     24  /* 0x88..0x9F: dig_T1..dig_P9 */
#define BME280_DATA_LEN      6   /* 0xF7..0xFC: press[3], temp[3] */

#define BME280_STATUS_MEASURING 0x08

/* osrs_t = x1, osrs_p = x1, forced mode */
#define BME280_CTRL_MEAS_FORCED ((1 << 5) | (1 << 2) | 0x01)

struct bme280_calib {
	uint16_t dig_T1;
	int16_t  dig_T2;
	int16_t  dig_T3;
	uint16_t dig_P1;
	int16_t  dig_P2;
	int16_t  dig_P3;
	int16_t  dig_P4;
	int16_t  dig_P5;
	int16_t  dig_P6;
	int16_t  dig_P7;
	int16_t  dig_P8;
	int16_t  dig_P9;
};

/* Parse the 24 calibration bytes read from 0x88. */
void bme280_parse_calib(const uint8_t raw[BME280_CALIB_LEN], struct bme280_calib *cal);

/* Extract 20-bit raw ADC values from the 6 data bytes read from 0xF7. */
void bme280_parse_data(const uint8_t raw[BME280_DATA_LEN], int32_t *adc_p, int32_t *adc_t);

/*
 * Temperature in 0.01 degC (e.g. 2508 = 25.08 degC).
 * Also returns t_fine, which the pressure compensation needs.
 */
int32_t bme280_compensate_temp(const struct bme280_calib *cal, int32_t adc_t, int32_t *t_fine);

/*
 * Pressure in Pa as Q24.8 fixed point (divide by 256 for Pa).
 * Returns 0 if the calibration data would cause a division by zero.
 */
uint32_t bme280_compensate_press(const struct bme280_calib *cal, int32_t adc_p, int32_t t_fine);

#endif
