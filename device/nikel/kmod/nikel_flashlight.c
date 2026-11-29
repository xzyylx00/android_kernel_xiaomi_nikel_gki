// SPDX-License-Identifier: GPL-2.0
/*
 * nikel_flashlight - LM3643 dual-tone flash LED on the Redmi Note 4.
 *
 * The chip sits on vendor i2c0 at 0x63 ("strobe_main" in the DT) and is
 * enabled through HWEN on GPIO140 (mode 0, active high).  It has two LED
 * channels: LED1 is the cold die, LED2 the warm die.  A torch request
 * lights both (neutral colour, like the stock torch); the two channels
 * can also be driven separately for testing with the "cold" and "warm"
 * attributes.
 *
 * Registers (from the vendor driver):
 *   0x01 ENABLE    bits 1:0 = LED1/LED2, bits 3:2 = mode (2 torch, 3 flash)
 *   0x03 FLASH_BR1, 0x04 FLASH_BR2   (0..0x7f)
 *   0x05 TORCH_BR1, 0x06 TORCH_BR2   (0..0x7f)
 *   0x08 FLASH_TOUT
 *   0x0c DEV_ID    (0x08 / 0x18 select the torch duty table)
 *
 *   /sys/class/leds/flashlight/brightness   both channels, 0 = off
 *   /sys/class/leds/flashlight/cold         LED1 only, 0..255
 *   /sys/class/leds/flashlight/warm         LED2 only, 0..255
 */

#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/leds.h>
#include <linux/io.h>
#include <linux/delay.h>
#include <linux/mutex.h>
#include <linux/of.h>

#define HWEN_GPIO	140
#define GPIO_BASE	0x10005000UL

#define LM_ENABLE	0x01
#define LM_FLASH_BR1	0x03
#define LM_FLASH_BR2	0x04
#define LM_TORCH_BR1	0x05
#define LM_TORCH_BR2	0x06
#define LM_FLASH_TOUT	0x08
#define LM_DEV_ID	0x0c

#define LM_EN_LED1	BIT(0)
#define LM_EN_LED2	BIT(1)
#define LM_EN_TORCH	0x08

static const u8 torch_duty_a[] = { 0x23, 0x47, 0x6a, 0x7f };
static const u8 torch_duty_b[] = { 0x10, 0x21, 0x32, 0x3c };

struct nk_flash {
	struct i2c_client *client;
	void __iomem *gpio;
	struct led_classdev cdev;
	const u8 *torch_duty;
	struct mutex lock;
	u8 cold;
	u8 warm;
};

static const struct attribute nk_brightness_attr = {
	.name = "brightness",
	.mode = 0666,
};

static void nk_gpio_out(void __iomem *base, u32 pin, int val)
{
	u32 dir_off = (pin / 32) * 0x10;
	u32 out_off = 0x100 + (pin / 32) * 0x10;
	u32 mode_off = 0x300 + (pin / 8) * 0x10;
	u32 sh = (pin % 8) * 4;
	u32 bit = BIT(pin % 32);
	u32 v;

	v = readl(base + mode_off);
	v = (v & ~(0xfu << sh)) | (0u << sh);
	writel(v, base + mode_off);

	writel(readl(base + dir_off) | bit, base + dir_off);

	v = readl(base + out_off);
	if (val)
		v |= bit;
	else
		v &= ~bit;
	writel(v, base + out_off);
}

static int nk_flash_wr(struct nk_flash *f, u8 reg, u8 val)
{
	int ret = i2c_smbus_write_byte_data(f->client, reg, val);

	if (ret < 0)
		dev_warn(&f->client->dev, "write 0x%02x=0x%02x failed: %d\n",
			 reg, val, ret);
	return ret;
}

static u8 nk_duty_idx(u8 level)
{
	if (!level)
		return 0;
	return (level - 1) * ARRAY_SIZE(torch_duty_a) / 255;
}

/* Program both channels from f->cold / f->warm.  Caller holds the lock. */
static int nk_flash_apply(struct nk_flash *f)
{
	u8 en = 0;
	int ret;

	if (f->cold) {
		ret = nk_flash_wr(f, LM_TORCH_BR1,
				  f->torch_duty[nk_duty_idx(f->cold)]);
		if (ret < 0)
			return ret;
		en |= LM_EN_LED1;
	}
	if (f->warm) {
		ret = nk_flash_wr(f, LM_TORCH_BR2,
				  f->torch_duty[nk_duty_idx(f->warm)]);
		if (ret < 0)
			return ret;
		en |= LM_EN_LED2;
	}
	if (en)
		en |= LM_EN_TORCH;

	return nk_flash_wr(f, LM_ENABLE, en);
}

static int nk_flash_init(struct nk_flash *f)
{
	int id;

	nk_gpio_out(f->gpio, HWEN_GPIO, 1);
	msleep(3);

	id = i2c_smbus_read_byte_data(f->client, LM_DEV_ID);
	if (id < 0) {
		dev_warn(&f->client->dev,
			 "LM3643 DEV_ID read failed: %d (HWEN still high)\n",
			 id);
		return id;
	}
	f->torch_duty = (id == 0x08 || id == 0x18) ? torch_duty_b
						   : torch_duty_a;

	nk_flash_wr(f, LM_ENABLE, 0x00);
	nk_flash_wr(f, LM_FLASH_BR1, 0x3f);
	nk_flash_wr(f, LM_FLASH_BR2, 0x3f);
	nk_flash_wr(f, LM_TORCH_BR1, 0x3f);
	nk_flash_wr(f, LM_TORCH_BR2, 0x3f);
	nk_flash_wr(f, LM_FLASH_TOUT, 0x1b);

	dev_info(&f->client->dev, "LM3643 id=0x%02x torch table %s\n", id,
		 f->torch_duty == torch_duty_b ? "b" : "a");
	return 0;
}

static int nk_flash_brightness(struct led_classdev *cdev,
			       enum led_brightness value)
{
	struct nk_flash *f = container_of(cdev, struct nk_flash, cdev);
	int ret;

	mutex_lock(&f->lock);
	f->cold = value;
	f->warm = value;
	ret = nk_flash_apply(f);
	mutex_unlock(&f->lock);
	return ret;
}

static ssize_t cold_show(struct device *dev, struct device_attribute *attr,
			 char *buf)
{
	struct led_classdev *cdev = dev_get_drvdata(dev);
	struct nk_flash *f = container_of(cdev, struct nk_flash, cdev);

	return sysfs_emit(buf, "%u\n", f->cold);
}

static ssize_t cold_store(struct device *dev, struct device_attribute *attr,
			  const char *buf, size_t count)
{
	struct led_classdev *cdev = dev_get_drvdata(dev);
	struct nk_flash *f = container_of(cdev, struct nk_flash, cdev);
	unsigned int v;
	int ret;

	ret = kstrtouint(buf, 10, &v);
	if (ret)
		return ret;
	if (v > 255)
		v = 255;

	mutex_lock(&f->lock);
	f->cold = v;
	ret = nk_flash_apply(f);
	mutex_unlock(&f->lock);
	return ret < 0 ? ret : count;
}

static ssize_t warm_show(struct device *dev, struct device_attribute *attr,
			 char *buf)
{
	struct led_classdev *cdev = dev_get_drvdata(dev);
	struct nk_flash *f = container_of(cdev, struct nk_flash, cdev);

	return sysfs_emit(buf, "%u\n", f->warm);
}

static ssize_t warm_store(struct device *dev, struct device_attribute *attr,
			  const char *buf, size_t count)
{
	struct led_classdev *cdev = dev_get_drvdata(dev);
	struct nk_flash *f = container_of(cdev, struct nk_flash, cdev);
	unsigned int v;
	int ret;

	ret = kstrtouint(buf, 10, &v);
	if (ret)
		return ret;
	if (v > 255)
		v = 255;

	mutex_lock(&f->lock);
	f->warm = v;
	ret = nk_flash_apply(f);
	mutex_unlock(&f->lock);
	return ret < 0 ? ret : count;
}

static DEVICE_ATTR(cold, 0644, cold_show, cold_store);
static DEVICE_ATTR(warm, 0644, warm_show, warm_store);

static const struct attribute nk_cold_attr = { .name = "cold", .mode = 0666 };
static const struct attribute nk_warm_attr = { .name = "warm", .mode = 0666 };

static int nk_flash_probe(struct i2c_client *client)
{
	struct nk_flash *f;
	int ret;

	f = devm_kzalloc(&client->dev, sizeof(*f), GFP_KERNEL);
	if (!f)
		return -ENOMEM;

	f->client = client;
	mutex_init(&f->lock);
	f->gpio = devm_ioremap(&client->dev, GPIO_BASE, 0x1000);
	if (!f->gpio)
		return -ENOMEM;

	nk_gpio_out(f->gpio, HWEN_GPIO, 0);
	usleep_range(1000, 2000);
	ret = nk_flash_init(f);
	if (ret < 0 && ret != -ENODEV)
		dev_warn(&client->dev, "LM3643 init incomplete: %d\n", ret);

	f->cdev.name = "flashlight";
	f->cdev.max_brightness = 255;
	f->cdev.brightness_set_blocking = nk_flash_brightness;
	f->cdev.brightness = 0;

	ret = devm_led_classdev_register(&client->dev, &f->cdev);
	if (ret)
		return dev_err_probe(&client->dev, ret,
				     "cannot register flashlight LED\n");

	(void)sysfs_chmod_file(&f->cdev.dev->kobj, &nk_brightness_attr, 0666);
	(void)device_create_file(f->cdev.dev, &dev_attr_cold);
	(void)device_create_file(f->cdev.dev, &dev_attr_warm);
	(void)sysfs_chmod_file(&f->cdev.dev->kobj, &nk_cold_attr, 0666);
	(void)sysfs_chmod_file(&f->cdev.dev->kobj, &nk_warm_attr, 0666);

	return 0;
}

static void nk_flash_remove(struct i2c_client *client)
{
	struct nk_flash *f = i2c_get_clientdata(client);

	if (f)
		nk_gpio_out(f->gpio, HWEN_GPIO, 0);
}

static const struct of_device_id nk_flash_of_match[] = {
	{ .compatible = "mediatek,strobe_main" },
	{ }
};
MODULE_DEVICE_TABLE(of, nk_flash_of_match);

static struct i2c_driver nk_flash_driver = {
	.driver = {
		.name = "nikel-flashlight",
		.of_match_table = nk_flash_of_match,
	},
	.probe = nk_flash_probe,
	.remove = nk_flash_remove,
};
module_i2c_driver(nk_flash_driver);

MODULE_DESCRIPTION("LM3643 dual-tone flashlight for nikel");
MODULE_LICENSE("GPL");
