/*
 * Host test for the compensation formulas, using the worked example
 * from the Bosch BMP280 datasheet (section 3.12). The BME280 uses the
 * same temperature and pressure formulas.
 */
#include <stdio.h>
#include <stdlib.h>

#include "bme280.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

int main(void)
{
	/* Calibration values as they appear on the bus, little endian. */
	const uint8_t raw_calib[BME280_CALIB_LEN] = {
		0x70, 0x6B, /* dig_T1 = 27504 */
		0x43, 0x67, /* dig_T2 = 26435 */
		0x18, 0xFC, /* dig_T3 = -1000 */
		0x7D, 0x8E, /* dig_P1 = 36477 */
		0x43, 0xD6, /* dig_P2 = -10685 */
		0xD0, 0x0B, /* dig_P3 = 3024 */
		0x27, 0x0B, /* dig_P4 = 2855 */
		0x8C, 0x00, /* dig_P5 = 140 */
		0xF9, 0xFF, /* dig_P6 = -7 */
		0x8C, 0x3C, /* dig_P7 = 15500 */
		0xF8, 0xC6, /* dig_P8 = -14600 */
		0x70, 0x17, /* dig_P9 = 6000 */
	};
	/* adc_P = 415148 (0x655AC), adc_T = 519888 (0x7EED0) */
	const uint8_t raw_data[BME280_DATA_LEN] = { 0x65, 0x5A, 0xC0, 0x7E, 0xED, 0x00 };

	struct bme280_calib cal;
	int32_t adc_p, adc_t, t_fine, temp;
	uint32_t press;

	bme280_parse_calib(raw_calib, &cal);
	CHECK(cal.dig_T1 == 27504);
	CHECK(cal.dig_T3 == -1000);
	CHECK(cal.dig_P2 == -10685);
	CHECK(cal.dig_P6 == -7);
	CHECK(cal.dig_P9 == 6000);

	bme280_parse_data(raw_data, &adc_p, &adc_t);
	CHECK(adc_p == 415148);
	CHECK(adc_t == 519888);

	temp = bme280_compensate_temp(&cal, adc_t, &t_fine);
	CHECK(t_fine == 128422);
	CHECK(temp == 2508);

	press = bme280_compensate_press(&cal, adc_p, t_fine);
	/* Datasheet 64-bit result: 100653.27 Pa */
	CHECK(press / 256 == 100653);

	printf("temperature: %.2f C  pressure: %.2f hPa\n", temp / 100.0, press / 256.0 / 100.0);
	if (failures) {
		fprintf(stderr, "%d check(s) failed\n", failures);
		return EXIT_FAILURE;
	}
	printf("all checks passed\n");
	return EXIT_SUCCESS;
}
