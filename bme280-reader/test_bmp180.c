/*
 * Host test for the BMP180 compensation formulas, using the worked
 * example from the Bosch BMP180 datasheet (section 3.5, oss = 0).
 */
#include <stdio.h>
#include <stdlib.h>

#include "bmp180.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

int main(void)
{
	/* Calibration values as they appear on the bus, big endian. */
	const uint8_t raw_calib[BMP180_CALIB_LEN] = {
		0x01, 0x98, /* AC1 = 408 */
		0xFF, 0xB8, /* AC2 = -72 */
		0xC7, 0xD1, /* AC3 = -14383 */
		0x7F, 0xE5, /* AC4 = 32741 */
		0x7F, 0xF5, /* AC5 = 32757 */
		0x5A, 0x71, /* AC6 = 23153 */
		0x18, 0x2E, /* B1 = 6190 */
		0x00, 0x04, /* B2 = 4 */
		0x80, 0x00, /* MB = -32768 */
		0xDD, 0xF9, /* MC = -8711 */
		0x0B, 0x34, /* MD = 2868 */
	};
	/* UP = 23843 with oss = 0: bytes 0x5D 0x23 0x00 */
	const uint8_t raw_up[3] = { 0x5D, 0x23, 0x00 };
	const uint8_t bad_calib[BMP180_CALIB_LEN] = { 0 };

	struct bmp180_calib cal;
	int32_t up, b5, temp, press;

	CHECK(bmp180_parse_calib(bad_calib, &cal) == -1);
	CHECK(bmp180_parse_calib(raw_calib, &cal) == 0);
	CHECK(cal.ac1 == 408);
	CHECK(cal.ac3 == -14383);
	CHECK(cal.ac4 == 32741);
	CHECK(cal.mb == -32768);
	CHECK(cal.mc == -8711);

	up = bmp180_parse_up(raw_up, 0);
	CHECK(up == 23843);

	temp = bmp180_compensate_temp(&cal, 27898, &b5);
	CHECK(temp == 150);

	press = bmp180_compensate_press(&cal, up, b5, 0);
	/* Datasheet result: 69964 Pa */
	CHECK(press == 69964);

	printf("bmp180 temperature: %.1f C  pressure: %.2f hPa\n", temp / 10.0, press / 100.0);
	if (failures) {
		fprintf(stderr, "%d check(s) failed\n", failures);
		return EXIT_FAILURE;
	}
	printf("all checks passed\n");
	return EXIT_SUCCESS;
}
