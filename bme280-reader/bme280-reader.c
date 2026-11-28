/*
 * bme280-reader: read temperature and pressure from a Bosch BME280,
 * BMP280 or BMP180 over I2C using the Linux i2c-dev interface.
 * The chip is detected from its chip ID register (0xD0).
 */
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>

#include "bme280.h"
#include "bmp180.h"

#define DEFAULT_DEVICE  "/dev/i2c-1"
#define MEAS_TIMEOUT_MS 100

/* BME280 and BMP180 both keep the chip ID at 0xD0. */
#define REG_CHIP_ID 0xD0

enum chip { CHIP_BME280, CHIP_BMP280, CHIP_BMP180 };

struct sensor {
	int fd;
	uint16_t addr;
	enum chip chip;
	union {
		struct bme280_calib bme;
		struct bmp180_calib bmp;
	} cal;
};

static const char *chip_name(enum chip c)
{
	switch (c) {
	case CHIP_BME280: return "BME280";
	case CHIP_BMP280: return "BMP280";
	default:          return "BMP180";
	}
}

static int i2c_read_regs(int fd, uint16_t addr, uint8_t reg, uint8_t *buf, uint16_t len)
{
	struct i2c_msg msgs[2] = {
		{ .addr = addr, .flags = 0,        .len = 1,   .buf = &reg },
		{ .addr = addr, .flags = I2C_M_RD, .len = len, .buf = buf },
	};
	struct i2c_rdwr_ioctl_data xfer = { .msgs = msgs, .nmsgs = 2 };

	return ioctl(fd, I2C_RDWR, &xfer) < 0 ? -1 : 0;
}

static int i2c_write_reg(int fd, uint16_t addr, uint8_t reg, uint8_t val)
{
	uint8_t data[2] = { reg, val };
	struct i2c_msg msg = { .addr = addr, .flags = 0, .len = 2, .buf = data };
	struct i2c_rdwr_ioctl_data xfer = { .msgs = &msg, .nmsgs = 1 };

	return ioctl(fd, I2C_RDWR, &xfer) < 0 ? -1 : 0;
}

static void sleep_ms(long ms)
{
	struct timespec ts = { .tv_sec = ms / 1000, .tv_nsec = (ms % 1000) * 1000000L };

	while (nanosleep(&ts, &ts) < 0 && errno == EINTR)
		;
}

/* Poll reg until (value & busy_mask) == 0, giving up after MEAS_TIMEOUT_MS. */
static int wait_ready(const struct sensor *s, uint8_t reg, uint8_t busy_mask)
{
	uint8_t val;

	for (int waited = 0; waited <= MEAS_TIMEOUT_MS; waited += 2) {
		if (i2c_read_regs(s->fd, s->addr, reg, &val, 1) < 0)
			return -1;
		if (!(val & busy_mask))
			return 0;
		sleep_ms(2);
	}
	errno = ETIMEDOUT;
	return -1;
}

/* Returns 0 and fills s->chip if a supported chip answers at s->addr. */
static int probe(struct sensor *s, uint8_t *chip_id)
{
	if (i2c_read_regs(s->fd, s->addr, REG_CHIP_ID, chip_id, 1) < 0)
		return -1;

	switch (*chip_id) {
	case BME280_CHIP_ID: s->chip = CHIP_BME280; return 0;
	case BMP280_CHIP_ID: s->chip = CHIP_BMP280; return 0;
	case BMP180_CHIP_ID: s->chip = CHIP_BMP180; return 0;
	default:
		errno = ENODEV;
		return -1;
	}
}

static int read_calibration(struct sensor *s)
{
	if (s->chip == CHIP_BMP180) {
		uint8_t raw[BMP180_CALIB_LEN];

		if (i2c_read_regs(s->fd, s->addr, BMP180_REG_CALIB, raw, sizeof(raw)) < 0)
			return -1;
		if (bmp180_parse_calib(raw, &s->cal.bmp) < 0) {
			errno = EIO;
			return -1;
		}
	} else {
		uint8_t raw[BME280_CALIB_LEN];

		if (i2c_read_regs(s->fd, s->addr, BME280_REG_CALIB00, raw, sizeof(raw)) < 0)
			return -1;
		bme280_parse_calib(raw, &s->cal.bme);
	}
	return 0;
}

static int read_bme280(const struct sensor *s, double *temp_c, double *press_hpa)
{
	uint8_t data[BME280_DATA_LEN];
	int32_t adc_p, adc_t, t_fine;
	uint32_t press;

	if (i2c_write_reg(s->fd, s->addr, BME280_REG_CTRL_MEAS, BME280_CTRL_MEAS_FORCED) < 0)
		return -1;
	/* A forced measurement with x1 oversampling takes about 10 ms. */
	sleep_ms(10);
	if (wait_ready(s, BME280_REG_STATUS, BME280_STATUS_MEASURING) < 0)
		return -1;
	if (i2c_read_regs(s->fd, s->addr, BME280_REG_PRESS_MSB, data, sizeof(data)) < 0)
		return -1;

	bme280_parse_data(data, &adc_p, &adc_t);
	*temp_c = bme280_compensate_temp(&s->cal.bme, adc_t, &t_fine) / 100.0;
	press = bme280_compensate_press(&s->cal.bme, adc_p, t_fine);
	if (press == 0) {
		errno = EIO;
		return -1;
	}
	*press_hpa = press / 256.0 / 100.0;
	return 0;
}

static int read_bmp180(const struct sensor *s, double *temp_c, double *press_hpa)
{
	uint8_t raw[3];
	int32_t ut, up, b5, press;

	/* Temperature conversion: max 4.5 ms */
	if (i2c_write_reg(s->fd, s->addr, BMP180_REG_CTRL_MEAS, BMP180_CMD_TEMP) < 0)
		return -1;
	sleep_ms(5);
	if (wait_ready(s, BMP180_REG_CTRL_MEAS, BMP180_SCO) < 0)
		return -1;
	if (i2c_read_regs(s->fd, s->addr, BMP180_REG_OUT_MSB, raw, 2) < 0)
		return -1;
	ut = (raw[0] << 8) | raw[1];

	/* Pressure conversion with oss = 3: max 25.5 ms */
	if (i2c_write_reg(s->fd, s->addr, BMP180_REG_CTRL_MEAS,
			  BMP180_CMD_PRESS | (BMP180_OSS << 6)) < 0)
		return -1;
	sleep_ms(26);
	if (wait_ready(s, BMP180_REG_CTRL_MEAS, BMP180_SCO) < 0)
		return -1;
	if (i2c_read_regs(s->fd, s->addr, BMP180_REG_OUT_MSB, raw, 3) < 0)
		return -1;
	up = bmp180_parse_up(raw, BMP180_OSS);

	*temp_c = bmp180_compensate_temp(&s->cal.bmp, ut, &b5) / 10.0;
	press = bmp180_compensate_press(&s->cal.bmp, up, b5, BMP180_OSS);
	if (press == 0) {
		errno = EIO;
		return -1;
	}
	*press_hpa = press / 100.0;
	return 0;
}

static void usage(const char *prog)
{
	fprintf(stderr,
		"Usage: %s [-d device] [-a address] [-n count] [-i seconds]\n"
		"Reads a BME280, BMP280 or BMP180 (detected automatically).\n"
		"  -d  I2C bus device (default %s)\n"
		"  -a  sensor address, 0x76 or 0x77 (default: try 0x76 then 0x77)\n"
		"  -n  number of readings, 0 = forever (default 1)\n"
		"  -i  seconds between readings (default 1)\n",
		prog, DEFAULT_DEVICE);
}

int main(int argc, char *argv[])
{
	const char *device = DEFAULT_DEVICE;
	long addr = 0, count = 1, interval = 1;
	struct sensor s = { 0 };
	uint8_t chip_id = 0;
	int opt, found = 0;

	while ((opt = getopt(argc, argv, "d:a:n:i:h")) != -1) {
		switch (opt) {
		case 'd': device = optarg; break;
		case 'a': addr = strtol(optarg, NULL, 0); break;
		case 'n': count = strtol(optarg, NULL, 0); break;
		case 'i': interval = strtol(optarg, NULL, 0); break;
		default: usage(argv[0]); return opt == 'h' ? 0 : 1;
		}
	}
	if ((addr != 0 && addr != 0x76 && addr != 0x77) || count < 0 || interval < 0) {
		usage(argv[0]);
		return 1;
	}

	s.fd = open(device, O_RDWR);
	if (s.fd < 0) {
		fprintf(stderr, "open %s: %s\n", device, strerror(errno));
		return 1;
	}

	const uint16_t candidates[] = { 0x76, 0x77 };
	for (size_t i = 0; i < 2 && !found; i++) {
		if (addr && candidates[i] != addr)
			continue;
		s.addr = candidates[i];
		if (probe(&s, &chip_id) == 0)
			found = 1;
		else if (errno == ENODEV)
			fprintf(stderr, "0x%02x: unsupported chip ID 0x%02x\n", s.addr, chip_id);
	}
	if (!found) {
		fprintf(stderr, "no supported sensor found on %s\n", device);
		goto fail;
	}
	fprintf(stderr, "found %s (chip ID 0x%02x) at 0x%02x\n", chip_name(s.chip), chip_id, s.addr);

	if (read_calibration(&s) < 0) {
		fprintf(stderr, "read calibration: %s\n", strerror(errno));
		goto fail;
	}

	for (long i = 0; count == 0 || i < count; i++) {
		double temp, press;
		int ret;

		if (i > 0)
			sleep_ms(interval * 1000);
		ret = s.chip == CHIP_BMP180 ? read_bmp180(&s, &temp, &press)
					    : read_bme280(&s, &temp, &press);
		if (ret < 0) {
			fprintf(stderr, "read measurement: %s\n", strerror(errno));
			goto fail;
		}
		printf("temperature: %.2f C  pressure: %.2f hPa\n", temp, press);
		fflush(stdout);
	}

	close(s.fd);
	return 0;

fail:
	close(s.fd);
	return 1;
}
