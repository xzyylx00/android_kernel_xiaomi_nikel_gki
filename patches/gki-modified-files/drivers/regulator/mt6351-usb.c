// SPDX-License-Identifier: GPL-2.0-only
/*
 * Minimal MT6351 USB rail regulators for MT6797.
 *
 * The mainline PMIC wrapper supplies the regmap. Keep this as a separate
 * platform module so it can live in the nikel first-stage ramdisk.
 */

#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/regmap.h>
#include <linux/regulator/driver.h>
#include <linux/regulator/of_regulator.h>

static const unsigned int mt6351_va10_voltages[] = {
	900000, 950000, 1000000, 1050000, 1200000, 1500000, 1800000,
};

static const struct regulator_ops mt6351_fixed_ops = {
	.enable = regulator_enable_regmap,
	.disable = regulator_disable_regmap,
	.is_enabled = regulator_is_enabled_regmap,
};

static const struct regulator_ops mt6351_va10_ops = {
	.enable = regulator_enable_regmap,
	.disable = regulator_disable_regmap,
	.is_enabled = regulator_is_enabled_regmap,
	.list_voltage = regulator_list_voltage_table,
	.get_voltage_sel = regulator_get_voltage_sel_regmap,
	.set_voltage_sel = regulator_set_voltage_sel_regmap,
};

static const struct regulator_desc mt6351_vusb33_desc = {
	.name = "vusb33",
	.of_match = "vusb33",
	.type = REGULATOR_VOLTAGE,
	.owner = THIS_MODULE,
	.ops = &mt6351_fixed_ops,
	.n_voltages = 1,
	.fixed_uV = 3300000,
	.enable_reg = 0x0a16,
	.enable_mask = BIT(1),
};

static const struct regulator_desc mt6351_va10_desc = {
	.name = "va10",
	.of_match = "va10",
	.type = REGULATOR_VOLTAGE,
	.owner = THIS_MODULE,
	.ops = &mt6351_va10_ops,
	.n_voltages = ARRAY_SIZE(mt6351_va10_voltages),
	.volt_table = mt6351_va10_voltages,
	.vsel_reg = 0x0b10,
	.vsel_mask = GENMASK(10, 8),
	.enable_reg = 0x0a6e,
	.enable_mask = BIT(1),
};

/* VLDO28: touch supply (vendor vtouch-supply).  The full MT6351
 * regulator driver is not part of GKI, but the touch only needs this one
 * fixed 2.8V rail, so describe it here next to the USB rails. */
static const struct regulator_desc mt6351_vldo28_desc = {
	.name = "vldo28",
	.of_match = "vldo28",
	.type = REGULATOR_VOLTAGE,
	.owner = THIS_MODULE,
	.ops = &mt6351_fixed_ops,
	.n_voltages = 1,
	.fixed_uV = 2800000,
	/* Vendor field VLDO28_EN_0: CON3 mask 0x1 << shift 1. */
	.enable_reg = 0x0aa2,
	.enable_mask = BIT(1),
};

static int mt6351_usb_regulator_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	const struct regulator_desc *desc;
	struct regulator_config config = { };
	struct regulator_init_data *init_data;
	struct regmap *regmap;

	desc = of_device_get_match_data(dev);
	if (!desc)
		return -EINVAL;

	if (!dev->parent)
		return -EPROBE_DEFER;
	regmap = dev_get_regmap(dev->parent, NULL);
	if (!regmap && dev->parent->parent)
		regmap = dev_get_regmap(dev->parent->parent, NULL);
	if (!regmap)
		return -EPROBE_DEFER;

	init_data = of_get_regulator_init_data(dev, dev->of_node, desc);
	if (!init_data)
		return -ENOMEM;

	config.dev = dev;
	config.init_data = init_data;
	config.of_node = dev->of_node;
	config.regmap = regmap;

	{
		struct regulator_dev *rdev;

		rdev = devm_regulator_register(dev, desc, &config);
		if (IS_ERR(rdev))
			return PTR_ERR(rdev);
		dev_info(dev, "%s regulator registered\n", desc->name);
	}

	return 0;
}

static const struct of_device_id mt6351_usb_regulator_of_match[] = {
	{ .compatible = "mediatek,mt6351-vusb33", .data = &mt6351_vusb33_desc },
	{ .compatible = "mediatek,mt6351-va10", .data = &mt6351_va10_desc },
	{ .compatible = "mediatek,mt6351-vldo28", .data = &mt6351_vldo28_desc },
	{ }
};
MODULE_DEVICE_TABLE(of, mt6351_usb_regulator_of_match);

static struct platform_driver mt6351_usb_regulator_driver = {
	.probe = mt6351_usb_regulator_probe,
	.driver = {
		.name = "mt6351-usb-regulator",
		.of_match_table = mt6351_usb_regulator_of_match,
	},
};
module_platform_driver(mt6351_usb_regulator_driver);

MODULE_DESCRIPTION("MT6351 USB rail regulators");
MODULE_LICENSE("GPL");
