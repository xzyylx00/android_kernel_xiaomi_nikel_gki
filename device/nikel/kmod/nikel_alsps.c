// SPDX-License-Identifier: GPL-2.0
/*
 * nikel_alsps - Lite-On LTR579 ambient light / proximity sensor for nikel.
 *
 * The chip sits at i2c 0x53 on the sensor bus (vendor i2c1 = Linux i2c-6,
 * pads GPIO55/56).  There is no mainline driver and its register map is
 * not the LTR501 family, so this small IIO driver enables ALS+PS with the
 * vendor's settings and exposes raw illuminance/proximity channels.
 *
 * Registers (vendor ltr579.h):
 *   0x00 CONTR, 0x01 PS_LED, 0x02 PS_RATE, 0x03 PS_CONF,
 *   0x04 ALS_CONF, 0x05 ALS_RATE, 0x06 PART_ID (0xb1),
 *   0x08/0x09 PS data, 0x0d/0x0e/0x0f ALS data,
 *   0x0a..0x0c ALS ratio.
 */

#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/iio/iio.h>
#include <linux/delay.h>

#define LTR_REG_CONTR		0x00
#define LTR_REG_PS_LED		0x01
#define LTR_REG_PS_RATE		0x02
#define LTR_REG_PS_CONF		0x03
#define LTR_REG_ALS_CONF	0x04
#define LTR_REG_ALS_RATE	0x05
#define LTR_REG_PART_ID		0x06
#define LTR_REG_PS_DATA_L	0x08
#define LTR_REG_PS_DATA_H	0x09
#define LTR_REG_ALS_DATA_L	0x0d
#define LTR_REG_ALS_DATA_M	0x0e
#define LTR_REG_ALS_DATA_H	0x0f

#define LTR_PART_ID_VALUE	0xb1

struct nikel_alsps {
	struct i2c_client *client;
};

static int ltr_rd(struct i2c_client *c, u8 reg)
{
	int v = i2c_smbus_read_byte_data(c, reg);

	return v < 0 ? v : v & 0xff;
}

static int ltr_wr(struct i2c_client *c, u8 reg, u8 val)
{
	return i2c_smbus_write_byte_data(c, reg, val);
}

static int alsps_read_raw(struct iio_dev *indio_dev,
			  struct iio_chan_spec const *chan,
			  int *val, int *val2, long mask)
{
	struct nikel_alsps *alsps = iio_priv(indio_dev);
	struct i2c_client *c = alsps->client;
	int lo, mi, hi;

	if (mask != IIO_CHAN_INFO_RAW)
		return -EINVAL;

	switch (chan->type) {
	case IIO_LIGHT:
		lo = ltr_rd(c, LTR_REG_ALS_DATA_L);
		mi = ltr_rd(c, LTR_REG_ALS_DATA_M);
		hi = ltr_rd(c, LTR_REG_ALS_DATA_H);
		if (lo < 0 || mi < 0 || hi < 0)
			return -EIO;
		*val = lo | (mi << 8) | (hi << 16);
		return IIO_VAL_INT;
	case IIO_PROXIMITY:
		lo = ltr_rd(c, LTR_REG_PS_DATA_L);
		hi = ltr_rd(c, LTR_REG_PS_DATA_H);
		if (lo < 0 || hi < 0)
			return -EIO;
		*val = (lo & 0xff) | ((hi & 0x07) << 8);
		return IIO_VAL_INT;
	default:
		return -EINVAL;
	}
}

static const struct iio_info alsps_info = {
	.read_raw = alsps_read_raw,
};

static const struct iio_chan_spec alsps_channels[] = {
	{
		.type = IIO_LIGHT,
		.info_mask_separate = BIT(IIO_CHAN_INFO_RAW),
	},
	{
		.type = IIO_PROXIMITY,
		.info_mask_separate = BIT(IIO_CHAN_INFO_RAW),
	},
};

static int alsps_probe(struct i2c_client *client)
{
	struct iio_dev *indio_dev;
	struct nikel_alsps *alsps;
	int id, val, ret;

	id = ltr_rd(client, LTR_REG_PART_ID);
	if (id < 0)
		return id;
	if (id != LTR_PART_ID_VALUE) {
		dev_err(&client->dev, "wrong part id %#x (want %#x)\n",
			id, LTR_PART_ID_VALUE);
		return -ENODEV;
	}

	/* Vendor enable sequence: PS + ALS in their normal modes. */
	ltr_wr(client, LTR_REG_PS_RATE, 0x0b);
	ltr_wr(client, LTR_REG_PS_LED, 0x36);
	ltr_wr(client, LTR_REG_PS_CONF, 0x5c);
	ltr_wr(client, LTR_REG_ALS_RATE, 0x01);
	ltr_wr(client, LTR_REG_ALS_CONF, 0x22);
	msleep(20);
	val = ltr_rd(client, LTR_REG_CONTR);
	if (val < 0)
		return val;
	ltr_wr(client, LTR_REG_CONTR, val | 0x03);
	msleep(100);

	indio_dev = devm_iio_device_alloc(&client->dev, sizeof(*alsps));
	if (!indio_dev)
		return -ENOMEM;
	alsps = iio_priv(indio_dev);
	alsps->client = client;

	indio_dev->name = "ltr579";
	indio_dev->modes = INDIO_DIRECT_MODE;
	indio_dev->info = &alsps_info;
	indio_dev->channels = alsps_channels;
	indio_dev->num_channels = ARRAY_SIZE(alsps_channels);

	i2c_set_clientdata(client, alsps);
	ret = devm_iio_device_register(&client->dev, indio_dev);
	if (ret)
		return ret;

	dev_info(&client->dev, "LTR579 ALS/PS registered\n");
	return 0;
}

static const struct i2c_device_id alsps_id[] = {
	{ "ltr579", 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, alsps_id);

static const struct of_device_id alsps_of_match[] = {
	{ .compatible = "liteon,ltr579" },
	{ }
};
MODULE_DEVICE_TABLE(of, alsps_of_match);

static struct i2c_driver alsps_driver = {
	.driver = {
		.name = "nikel-ltr579",
		.of_match_table = alsps_of_match,
	},
	.probe = alsps_probe,
	.id_table = alsps_id,
};
module_i2c_driver(alsps_driver);

MODULE_DESCRIPTION("Lite-On LTR579 ALS/PS for nikel");
MODULE_LICENSE("GPL");
