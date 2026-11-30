// SPDX-License-Identifier: GPL-2.0
/*
 * nikel_consys - MT6797 connectivity subsystem (CONNSYS) power-on.
 *
 * The Wi-Fi/Bluetooth combo chip (MT6631) lives behind the CONNSYS block
 * at 0x18070000.  Before any WMT/STP, BTIF or WLAN driver can talk to it,
 * the subsystem must be powered and out of reset:
 *
 *   - VCN18 (1.8 V), VCN28 (2.8 V), VCN33 (3.3 V BT/Wi-Fi) PMIC rails,
 *   - SPM power-on/ack handshake (0x10006000),
 *   - CONNSYS CPU SW reset via the top RGU (0x10007000),
 *   - AXI bus protect release (CONN masters 17/18) and the INFRA
 *     CONNMCU_BUS clock gate,
 *   - MCU ACR bit, then the chip ID at 0x18070008 must read 0x0279.
 *
 * Register sequence and bits are taken from the vendor board file
 * (connectivity/common/conn_soc/mt6797/mtk_wcn_consys_hw.c).
 *
 * This is a loadable module and only uses DT + existing PMIC regmap, so it
 * stays GKI-compatible.
 */

#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_platform.h>
#include <linux/io.h>
#include <linux/regmap.h>
#include <linux/delay.h>
#include <linux/device.h>

/* register offsets, same windows as the vendor DT node */
#define RGU_SW_SYS_RST		0x18
#define SPM_PWRON_CONFG_EN	0x00
#define SPM_TOP1_PWR_CTRL	0x32c
#define SPM_PWR_CONN_ACK	0x180
#define SPM_PWR_CONN_ACK_S	0x184
#define INFRA_TOPAXI_PROT_EN	0x1220
#define INFRA_TOPAXI_PROT_STA1	0x1228
#define INFRA_CONN2AP_SLEEP	0x1350
#define INFRA_AO_CG_SET		0x80	/* 0x10001000 + 0x080 */
#define INFRA_AO_CG_CLR		0x84
#define INFRA_AO_CONNMCU_BUS	15
#define MCU_CHIP_ID		0x08
#define MCU_CFG_ACR		0x110

#define CONSYS_CHIP_ID_MT6797	0x0279

/* SPM */
#define SPM_PWRON_CONFG_VALUE	0x0b160001
#define SPM_RST_B		BIT(0)
#define SPM_ISO_S		BIT(1)
#define SPM_PWR_ON		BIT(2)
#define SPM_PWR_ON_S		BIT(3)
#define SPM_CLK_DIS		BIT(4)
#define SPM_ACK			BIT(1)
#define SPM_ACK_S		BIT(1)

/* INFRA */
#define PROT_MASK		(BIT(17) | BIT(18))
#define SLEEP_MASK_BIT		BIT(8)

/* RGU */
#define RGU_CTRL_KEY		(0x88u << 24)
#define RGU_CPU_SW_RST		BIT(12)

/* PMIC (MT6351) */
#define PMIC_VCN18_CON0		0x0a52
#define PMIC_VCN18_EN		BIT(1)
#define PMIC_VCN18_ON_CTRL	BIT(3)
#define PMIC_VCN28_CON0		0x0a0c
#define PMIC_VCN28_EN		BIT(1)
#define PMIC_VCN28_ON_CTRL	BIT(3)
#define PMIC_VCN33_CON3		0x0a98	/* BT control */
#define PMIC_VCN33_CON4		0x0a9a	/* Wi-Fi control */
#define PMIC_VCN33_EN_BT	BIT(1)
#define PMIC_VCN33_ON_CTRL_BT	BIT(3)
#define PMIC_VCN33_EN_WIFI	BIT(1)
#define PMIC_VCN33_ON_CTRL_WIFI BIT(3)

struct nk_consys {
	void __iomem *mcu;
	void __iomem *rgu;
	void __iomem *infra;
	void __iomem *spm;
	struct regmap *pmic;
	u32 chip_id;
};

static int nk_pmic_set(struct nk_consys *c, unsigned int reg,
		       unsigned int mask, unsigned int val)
{
	return regmap_update_bits(c->pmic, reg, mask, val);
}

static int nk_poll(void __iomem *base, unsigned int off, u32 mask,
		   u32 want, int tries)
{
	while (tries-- > 0) {
		u32 v = readl(base + off);

		if ((v & mask) == want)
			return 0;
		usleep_range(1000, 2000);
	}
	return -ETIMEDOUT;
}

static int nk_consys_power_on(struct nk_consys *c, struct device *dev)
{
	u32 v;
	int ret;

	/* 1. PMIC rails (vendor order: VCN18, VCN28, VCN33) */
	nk_pmic_set(c, PMIC_VCN18_CON0, PMIC_VCN18_ON_CTRL, 0);
	nk_pmic_set(c, PMIC_VCN18_CON0, PMIC_VCN18_EN, PMIC_VCN18_EN);
	udelay(240);

	nk_pmic_set(c, PMIC_VCN28_CON0, PMIC_VCN28_ON_CTRL,
		    PMIC_VCN28_ON_CTRL);
	nk_pmic_set(c, PMIC_VCN28_CON0, PMIC_VCN28_EN, PMIC_VCN28_EN);
	udelay(100);

	/* VCN33: one LDO with separate BT and Wi-Fi enable/control bits.
	 * Power both; the per-chip paldo control can gate them later. */
	nk_pmic_set(c, PMIC_VCN33_CON3,
		    PMIC_VCN33_EN_BT | PMIC_VCN33_ON_CTRL_BT,
		    PMIC_VCN33_EN_BT | PMIC_VCN33_ON_CTRL_BT);
	nk_pmic_set(c, PMIC_VCN33_CON4,
		    PMIC_VCN33_EN_WIFI | PMIC_VCN33_ON_CTRL_WIFI,
		    PMIC_VCN33_EN_WIFI | PMIC_VCN33_ON_CTRL_WIFI);
	udelay(100);

	/* 2. conn2ap sleep mask */
	writel(readl(c->infra + INFRA_CONN2AP_SLEEP) | SLEEP_MASK_BIT,
	       c->infra + INFRA_CONN2AP_SLEEP);

	/* 3. assert CONNSYS CPU SW reset (keyed) */
	writel(RGU_CTRL_KEY | RGU_CPU_SW_RST, c->rgu + RGU_SW_SYS_RST);

	/* 4. SPM power-on configuration */
	writel(SPM_PWRON_CONFG_VALUE, c->spm + SPM_PWRON_CONFG_EN);

	/* 5. SPM conn power on + ack */
	v = readl(c->spm + SPM_TOP1_PWR_CTRL);
	writel(v | SPM_PWR_ON, c->spm + SPM_TOP1_PWR_CTRL);
	writel(readl(c->spm + SPM_TOP1_PWR_CTRL) | SPM_PWR_ON_S,
	       c->spm + SPM_TOP1_PWR_CTRL);

	ret = nk_poll(c->spm, SPM_PWR_CONN_ACK, SPM_ACK, SPM_ACK, 100);
	if (ret)
		return dev_err_probe(dev, ret, "SPM conn ack timeout\n");
	ret = nk_poll(c->spm, SPM_PWR_CONN_ACK_S, SPM_ACK_S, SPM_ACK_S, 100);
	if (ret)
		return dev_err_probe(dev, ret, "SPM conn ack_s timeout\n");

	/* 6. enable clock, release isolation and reset */
	v = readl(c->spm + SPM_TOP1_PWR_CTRL) & ~SPM_CLK_DIS;
	writel(v, c->spm + SPM_TOP1_PWR_CTRL);
	udelay(1);
	v = readl(c->spm + SPM_TOP1_PWR_CTRL) & ~SPM_ISO_S;
	writel(v, c->spm + SPM_TOP1_PWR_CTRL);
	v = readl(c->spm + SPM_TOP1_PWR_CTRL) | SPM_RST_B;
	writel(v, c->spm + SPM_TOP1_PWR_CTRL);

	/* 7. release AXI bus protect */
	writel(readl(c->infra + INFRA_TOPAXI_PROT_EN) & ~PROT_MASK,
	       c->infra + INFRA_TOPAXI_PROT_EN);
	ret = nk_poll(c->infra, INFRA_TOPAXI_PROT_STA1, PROT_MASK, 0, 100);
	if (ret) {
		dev_err(dev, "AXI protect timeout: EN=%08x STA1=%08x\n",
			readl(c->infra + INFRA_TOPAXI_PROT_EN),
			readl(c->infra + INFRA_TOPAXI_PROT_STA1));
		return ret;
	}

	/* 8. INFRA CONNMCU_BUS clock gate */
	writel(BIT(INFRA_AO_CONNMCU_BUS),
	       c->infra + 0x1000 + INFRA_AO_CG_SET);
	writel(BIT(INFRA_AO_CONNMCU_BUS),
	       c->infra + 0x1000 + INFRA_AO_CG_CLR);

	udelay(30);

	/* 9. MCU ACR MBIST bit */
	writel(readl(c->mcu + MCU_CFG_ACR) | BIT(18), c->mcu + MCU_CFG_ACR);

	/* 10. deassert CPU SW reset */
	writel(RGU_CTRL_KEY, c->rgu + RGU_SW_SYS_RST);

	/* 11. chip ID */
	c->chip_id = 0;
	for (ret = 0; ret < 20; ret++) {
		c->chip_id = readl(c->mcu + MCU_CHIP_ID);
		if (c->chip_id == CONSYS_CHIP_ID_MT6797)
			break;
		msleep(20);
	}

	if (c->chip_id != CONSYS_CHIP_ID_MT6797) {
		dev_err(dev, "chip id 0x%04x, CONN_PWR_CON=%08x STA=%08x/%08x\n",
			c->chip_id, readl(c->spm + SPM_TOP1_PWR_CTRL),
			readl(c->spm + SPM_PWR_CONN_ACK),
			readl(c->spm + SPM_PWR_CONN_ACK_S));
		return -ENODEV;
	}

	return 0;
}

static void nk_consys_power_off(struct nk_consys *c)
{
	/* isolate and reset, then drop the rails */
	nk_pmic_set(c, PMIC_VCN33_CON3,
		    PMIC_VCN33_EN_BT | PMIC_VCN33_ON_CTRL_BT, 0);
	nk_pmic_set(c, PMIC_VCN33_CON4,
		    PMIC_VCN33_EN_WIFI | PMIC_VCN33_ON_CTRL_WIFI, 0);
	nk_pmic_set(c, PMIC_VCN28_CON0, PMIC_VCN28_EN, 0);
	nk_pmic_set(c, PMIC_VCN18_CON0, PMIC_VCN18_EN, 0);
}

static ssize_t chip_id_show(struct device *dev, struct device_attribute *a,
			    char *buf)
{
	struct nk_consys *c = dev_get_drvdata(dev);

	return sysfs_emit(buf, "0x%04x\n", c->chip_id);
}
static DEVICE_ATTR_RO(chip_id);

static struct attribute *nk_attrs[] = {
	&dev_attr_chip_id.attr,
	NULL,
};
static const struct attribute_group nk_group = { .attrs = nk_attrs };

static int nk_consys_probe(struct platform_device *pdev)
{
	struct nk_consys *c;
	struct device_node *cn;
	int ret;

	c = devm_kzalloc(&pdev->dev, sizeof(*c), GFP_KERNEL);
	if (!c)
		return -ENOMEM;

	/* regmap comes from the pwrap parent (the node is its child) */
	if (!pdev->dev.parent)
		return -EPROBE_DEFER;
	c->pmic = dev_get_regmap(pdev->dev.parent, NULL);
	if (!c->pmic)
		return -EPROBE_DEFER;

	cn = of_parse_phandle(pdev->dev.of_node, "nikel,consys", 0);
	if (!cn)
		return -EINVAL;
	c->mcu = of_iomap(cn, 0);
	c->rgu = of_iomap(cn, 1);
	c->infra = of_iomap(cn, 2);
	c->spm = of_iomap(cn, 3);
	of_node_put(cn);
	if (!c->mcu || !c->rgu || !c->infra || !c->spm)
		return -ENOMEM;

	platform_set_drvdata(pdev, c);

	ret = nk_consys_power_on(c, &pdev->dev);
	if (ret) {
		dev_err(&pdev->dev, "power-on failed: %d (chip id 0x%04x)\n",
			ret, c->chip_id);
		nk_consys_power_off(c);
		return ret;
	}

	dev_info(&pdev->dev, "CONNSYS up, chip id 0x%04x\n", c->chip_id);
	return devm_device_add_group(&pdev->dev, &nk_group);
}

static int nk_consys_remove(struct platform_device *pdev)
{
	struct nk_consys *c = platform_get_drvdata(pdev);

	nk_consys_power_off(c);
	return 0;
}

static const struct of_device_id nk_consys_of_match[] = {
	{ .compatible = "nikel,mt6797-consys-pmic" },
	{ }
};
MODULE_DEVICE_TABLE(of, nk_consys_of_match);

static struct platform_driver nk_consys_driver = {
	.probe = nk_consys_probe,
	.remove = nk_consys_remove,
	.driver = {
		.name = "nikel-consys",
		.of_match_table = nk_consys_of_match,
	},
};
module_platform_driver(nk_consys_driver);

MODULE_DESCRIPTION("MT6797 CONNSYS power-on for nikel");
MODULE_LICENSE("GPL");
