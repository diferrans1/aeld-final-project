// SPDX-License-Identifier: GPL-2.0
/*
 * aesd-bmp180: Bosch BMP180 temperature and pressure driver.
 *
 * Binds to the device tree node compatible with "aesd,aesd-bmp180" and
 * exposes readings through the misc character device /dev/bmp180. Each
 * read from offset 0 triggers a new temperature and pressure conversion
 * and returns one line of text.
 *
 * A project specific compatible string is used so that the in-tree
 * bmp280 IIO driver, which also supports the BMP180, never binds to the
 * sensor (see issue #12).
 */
#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/i2c.h>
#include <linux/kernel.h>
#include <linux/miscdevice.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/uaccess.h>

#include "bmp180.h"

#define DRV_NAME     "aesd-bmp180"
#define SCO_POLL_MAX 10
#define LINE_MAX     64

struct aesd_bmp180 {
	struct i2c_client *client;
	struct bmp180_calib cal;
	struct mutex lock;  /* one conversion at a time on the sensor */
	struct miscdevice misc;
};

/* Per open file: the line returned by the last measurement. */
struct aesd_bmp180_file {
	struct aesd_bmp180 *dev;
	char line[LINE_MAX];
	size_t len;
};

/*
 * Start a conversion, wait for the start-of-conversion bit to clear and
 * read len result bytes. Caller holds d->lock.
 */
static int aesd_bmp180_convert(struct aesd_bmp180 *d, u8 cmd, unsigned int wait_us,
			       u8 *out, u8 len)
{
	struct i2c_client *c = d->client;
	int ret, i;

	ret = i2c_smbus_write_byte_data(c, BMP180_REG_CTRL_MEAS, cmd);
	if (ret < 0)
		return ret;

	usleep_range(wait_us, wait_us + 1000);
	for (i = 0; i < SCO_POLL_MAX; i++) {
		ret = i2c_smbus_read_byte_data(c, BMP180_REG_CTRL_MEAS);
		if (ret < 0)
			return ret;
		if (!(ret & BMP180_SCO))
			break;
		usleep_range(2000, 3000);
	}
	if (i == SCO_POLL_MAX)
		return -ETIMEDOUT;

	ret = i2c_smbus_read_i2c_block_data(c, BMP180_REG_OUT_MSB, len, out);
	if (ret < 0)
		return ret;
	return ret == len ? 0 : -EIO;
}

static int aesd_bmp180_measure(struct aesd_bmp180 *d, int *temp_deci, int *press_pa)
{
	u8 raw[3];
	s32 ut = 0, up, b5;
	int ret;

	mutex_lock(&d->lock);
	ret = aesd_bmp180_convert(d, BMP180_CMD_TEMP, 4500, raw, 2);
	if (!ret) {
		ut = (raw[0] << 8) | raw[1];
		/* oss = 3: max 25.5 ms */
		ret = aesd_bmp180_convert(d, BMP180_CMD_PRESS | (BMP180_OSS << 6),
					  25500, raw, 3);
	}
	mutex_unlock(&d->lock);
	if (ret)
		return ret;

	up = bmp180_parse_up(raw, BMP180_OSS);
	*temp_deci = bmp180_compensate_temp(&d->cal, ut, &b5);
	*press_pa = bmp180_compensate_press(&d->cal, up, b5, BMP180_OSS);
	return *press_pa ? 0 : -EIO;
}

static int aesd_bmp180_open(struct inode *inode, struct file *filp)
{
	struct aesd_bmp180 *d = container_of(filp->private_data, struct aesd_bmp180, misc);
	struct aesd_bmp180_file *f;

	f = kzalloc(sizeof(*f), GFP_KERNEL);
	if (!f)
		return -ENOMEM;
	f->dev = d;
	filp->private_data = f;
	return 0;
}

static int aesd_bmp180_release(struct inode *inode, struct file *filp)
{
	kfree(filp->private_data);
	return 0;
}

static ssize_t aesd_bmp180_read(struct file *filp, char __user *buf, size_t count, loff_t *ppos)
{
	struct aesd_bmp180_file *f = filp->private_data;
	int temp, press, ret;

	if (*ppos == 0) {
		ret = aesd_bmp180_measure(f->dev, &temp, &press);
		if (ret) {
			dev_err_ratelimited(&f->dev->client->dev, "measurement failed: %d\n", ret);
			return ret;
		}
		f->len = scnprintf(f->line, sizeof(f->line),
				   "temperature: %s%d.%d C  pressure: %d.%02d hPa\n",
				   temp < 0 ? "-" : "", abs(temp) / 10, abs(temp) % 10,
				   press / 100, press % 100);
	}
	return simple_read_from_buffer(buf, count, ppos, f->line, f->len);
}

static const struct file_operations aesd_bmp180_fops = {
	.owner   = THIS_MODULE,
	.open    = aesd_bmp180_open,
	.release = aesd_bmp180_release,
	.read    = aesd_bmp180_read,
	.llseek  = default_llseek,
};

static int aesd_bmp180_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	u8 raw[BMP180_CALIB_LEN];
	struct aesd_bmp180 *d;
	int ret;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_SMBUS_BYTE_DATA |
				     I2C_FUNC_SMBUS_READ_I2C_BLOCK))
		return dev_err_probe(dev, -EOPNOTSUPP, "adapter lacks SMBus support\n");

	ret = i2c_smbus_read_byte_data(client, BMP180_REG_CHIP_ID);
	if (ret < 0)
		return dev_err_probe(dev, ret, "cannot read chip ID\n");
	if (ret != BMP180_CHIP_ID)
		return dev_err_probe(dev, -ENODEV, "unexpected chip ID 0x%02x\n", ret);

	ret = i2c_smbus_read_i2c_block_data(client, BMP180_REG_CALIB, sizeof(raw), raw);
	if (ret != sizeof(raw))
		return dev_err_probe(dev, ret < 0 ? ret : -EIO, "cannot read calibration\n");

	d = devm_kzalloc(dev, sizeof(*d), GFP_KERNEL);
	if (!d)
		return -ENOMEM;
	if (bmp180_parse_calib(raw, &d->cal))
		return dev_err_probe(dev, -EIO, "invalid calibration data\n");

	d->client = client;
	mutex_init(&d->lock);
	d->misc.minor = MISC_DYNAMIC_MINOR;
	d->misc.name = "bmp180";
	d->misc.fops = &aesd_bmp180_fops;
	d->misc.mode = 0444;
	d->misc.parent = dev;
	i2c_set_clientdata(client, d);

	ret = misc_register(&d->misc);
	if (ret)
		return dev_err_probe(dev, ret, "cannot register /dev/bmp180\n");

	dev_info(dev, "BMP180 ready, readings at /dev/bmp180\n");
	return 0;
}

static void aesd_bmp180_remove(struct i2c_client *client)
{
	struct aesd_bmp180 *d = i2c_get_clientdata(client);

	misc_deregister(&d->misc);
	mutex_destroy(&d->lock);
}

static const struct of_device_id aesd_bmp180_of_match[] = {
	{ .compatible = "aesd,aesd-bmp180" },
	{ }
};
MODULE_DEVICE_TABLE(of, aesd_bmp180_of_match);

static const struct i2c_device_id aesd_bmp180_id[] = {
	{ DRV_NAME, 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, aesd_bmp180_id);

static struct i2c_driver aesd_bmp180_driver = {
	.driver = {
		.name = DRV_NAME,
		.of_match_table = aesd_bmp180_of_match,
	},
	.probe = aesd_bmp180_probe,
	.remove = aesd_bmp180_remove,
	.id_table = aesd_bmp180_id,
};
module_i2c_driver(aesd_bmp180_driver);

MODULE_AUTHOR("Daniel Ferrans");
MODULE_DESCRIPTION("Bosch BMP180 temperature and pressure driver (AESD final project)");
MODULE_LICENSE("GPL");
