/*
 * BME280 calibration parsing and compensation.
 * Formulas follow the Bosch BME280 datasheet, section 4.2.3.
 */
#include "bme280.h"

static uint16_t le_u16(const uint8_t *p)
{
	return (uint16_t)(p[0] | (p[1] << 8));
}

static int16_t le_s16(const uint8_t *p)
{
	return (int16_t)le_u16(p);
}

void bme280_parse_calib(const uint8_t raw[BME280_CALIB_LEN], struct bme280_calib *cal)
{
	cal->dig_T1 = le_u16(&raw[0]);
	cal->dig_T2 = le_s16(&raw[2]);
	cal->dig_T3 = le_s16(&raw[4]);
	cal->dig_P1 = le_u16(&raw[6]);
	cal->dig_P2 = le_s16(&raw[8]);
	cal->dig_P3 = le_s16(&raw[10]);
	cal->dig_P4 = le_s16(&raw[12]);
	cal->dig_P5 = le_s16(&raw[14]);
	cal->dig_P6 = le_s16(&raw[16]);
	cal->dig_P7 = le_s16(&raw[18]);
	cal->dig_P8 = le_s16(&raw[20]);
	cal->dig_P9 = le_s16(&raw[22]);
}

void bme280_parse_data(const uint8_t raw[BME280_DATA_LEN], int32_t *adc_p, int32_t *adc_t)
{
	*adc_p = ((int32_t)raw[0] << 12) | ((int32_t)raw[1] << 4) | (raw[2] >> 4);
	*adc_t = ((int32_t)raw[3] << 12) | ((int32_t)raw[4] << 4) | (raw[5] >> 4);
}

int32_t bme280_compensate_temp(const struct bme280_calib *cal, int32_t adc_t, int32_t *t_fine)
{
	int32_t var1, var2;

	var1 = ((((adc_t >> 3) - ((int32_t)cal->dig_T1 << 1))) * (int32_t)cal->dig_T2) >> 11;
	var2 = (((((adc_t >> 4) - (int32_t)cal->dig_T1) *
		  ((adc_t >> 4) - (int32_t)cal->dig_T1)) >> 12) *
		(int32_t)cal->dig_T3) >> 14;
	*t_fine = var1 + var2;
	return (*t_fine * 5 + 128) >> 8;
}

uint32_t bme280_compensate_press(const struct bme280_calib *cal, int32_t adc_p, int32_t t_fine)
{
	int64_t var1, var2, p;

	var1 = (int64_t)t_fine - 128000;
	var2 = var1 * var1 * (int64_t)cal->dig_P6;
	var2 = var2 + ((var1 * (int64_t)cal->dig_P5) << 17);
	var2 = var2 + ((int64_t)cal->dig_P4 << 35);
	var1 = ((var1 * var1 * (int64_t)cal->dig_P3) >> 8) +
	       ((var1 * (int64_t)cal->dig_P2) << 12);
	var1 = ((((int64_t)1) << 47) + var1) * (int64_t)cal->dig_P1 >> 33;
	if (var1 == 0)
		return 0;
	p = 1048576 - adc_p;
	p = (((p << 31) - var2) * 3125) / var1;
	var1 = ((int64_t)cal->dig_P9 * (p >> 13) * (p >> 13)) >> 25;
	var2 = ((int64_t)cal->dig_P8 * p) >> 19;
	p = ((p + var1 + var2) >> 8) + ((int64_t)cal->dig_P7 << 4);
	return (uint32_t)p;
}
