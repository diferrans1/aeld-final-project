/*
 * BMP180 calibration parsing and compensation.
 * Formulas follow the Bosch BMP180 datasheet, section 3.5.
 */
#include "bmp180.h"

static uint16_t be_u16(const uint8_t *p)
{
	return (uint16_t)((p[0] << 8) | p[1]);
}

int bmp180_parse_calib(const uint8_t raw[BMP180_CALIB_LEN], struct bmp180_calib *cal)
{
	for (int i = 0; i < BMP180_CALIB_LEN; i += 2) {
		uint16_t w = be_u16(&raw[i]);

		if (w == 0x0000 || w == 0xFFFF)
			return -1;
	}

	cal->ac1 = (int16_t)be_u16(&raw[0]);
	cal->ac2 = (int16_t)be_u16(&raw[2]);
	cal->ac3 = (int16_t)be_u16(&raw[4]);
	cal->ac4 = be_u16(&raw[6]);
	cal->ac5 = be_u16(&raw[8]);
	cal->ac6 = be_u16(&raw[10]);
	cal->b1  = (int16_t)be_u16(&raw[12]);
	cal->b2  = (int16_t)be_u16(&raw[14]);
	cal->mb  = (int16_t)be_u16(&raw[16]);
	cal->mc  = (int16_t)be_u16(&raw[18]);
	cal->md  = (int16_t)be_u16(&raw[20]);
	return 0;
}

int32_t bmp180_parse_up(const uint8_t raw[3], int oss)
{
	return (((int32_t)raw[0] << 16) | ((int32_t)raw[1] << 8) | raw[2]) >> (8 - oss);
}

int32_t bmp180_compensate_temp(const struct bmp180_calib *cal, int32_t ut, int32_t *b5)
{
	int32_t x1, x2;

	x1 = ((ut - (int32_t)cal->ac6) * (int32_t)cal->ac5) >> 15;
	x2 = ((int32_t)cal->mc << 11) / (x1 + cal->md);
	*b5 = x1 + x2;
	return (*b5 + 8) >> 4;
}

int32_t bmp180_compensate_press(const struct bmp180_calib *cal, int32_t up, int32_t b5, int oss)
{
	int32_t x1, x2, x3, b3, b6, p;
	uint32_t b4, b7;

	b6 = b5 - 4000;
	x1 = (cal->b2 * ((b6 * b6) >> 12)) >> 11;
	x2 = (cal->ac2 * b6) >> 11;
	x3 = x1 + x2;
	b3 = ((((int32_t)cal->ac1 * 4 + x3) << oss) + 2) >> 2;

	x1 = (cal->ac3 * b6) >> 13;
	x2 = (cal->b1 * ((b6 * b6) >> 12)) >> 16;
	x3 = ((x1 + x2) + 2) >> 2;
	b4 = ((uint32_t)cal->ac4 * (uint32_t)(x3 + 32768)) >> 15;
	if (b4 == 0)
		return 0;

	b7 = ((uint32_t)up - (uint32_t)b3) * (uint32_t)(50000 >> oss);
	if (b7 < 0x80000000u)
		p = (int32_t)((b7 << 1) / b4);
	else
		p = (int32_t)((b7 / b4) << 1);

	x1 = (p >> 8) * (p >> 8);
	x1 = (x1 * 3038) >> 16;
	x2 = (-7357 * p) >> 16;
	return p + ((x1 + x2 + 3791) >> 4);
}
