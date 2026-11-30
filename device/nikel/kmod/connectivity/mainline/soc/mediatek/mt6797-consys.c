// SPDX-License-Identifier: GPL-2.0-only
/* MT6797 shared CONSYS reservation owner. */

#include <linux/align.h>
#include <linux/arm-smccc.h>
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/io.h>
#include <linux/ioport.h>
#include <linux/kernel.h>
#include <linux/ktime.h>
#include <linux/limits.h>
#include <linux/minmax.h>
#include <linux/mutex.h>
#include <linux/printk.h>
#include <linux/mfd/mt6351/registers.h>
#include <linux/of.h>
#include <linux/of_reserved_mem.h>
#include <linux/of_platform.h>
#include <linux/of_irq.h>
#include <linux/irq.h>
#include <linux/pm_domain.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/regmap.h>
#include <linux/regulator/consumer.h>
#include <linux/firmware.h>
#include <crypto/sha2.h>
#include <linux/reset.h>
#include <linux/rtnetlink.h>
#include <linux/sizes.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/sysfs.h>
#include "pmdomain_compat.h"
#include "of_compat.h"
#include <dt-bindings/power/mt6797-power.h>

#include "../../net/wireless/mediatek/mt6797/firmware-prepare.h"
#include "../../net/wireless/mediatek/mt6797/hif.h"
#include "../../net/wireless/mediatek/mt6797/record-prepare.h"
#if IS_ENABLED(CONFIG_MT6797_MAC80211)
#include "../../net/wireless/mediatek/mt6797/mac.h"
#endif
#include "mt6797-wmt-query.h"
#include "mt6797-wmt-negotiate.h"
#include "mt6797-bt-h1.h"
#include "mt6797-wmt-common-init.h"
#include "mt6797-stp-engine.h"
#include <linux/soc/mediatek/mt6797-bt.h>
#include "mt6797-wmt-versions.h"

#define MT6797_CONSYS_REMAP_REG	0x10001340
#define MT6797_CONSYS_SLEEP_MASK_REG	0x10001350
#define MT6797_CONSYS_SLEEP_MASK	BIT(8)
#define MT6797_CONSYS_CHIP_ID_REG	0x18070008
#define MT6797_CONSYS_MCU_ACR_REG	0x18070110
#define MT6797_CONSYS_MCU_ACR_MBIST	BIT(18)
#define MT6797_CONSYS_AFE_REG	0x180b6000
#define MT6797_CONSYS_AFE_SIZE	0x100
#define MT6797_CONSYS_HIF_REG	0x180f0000
#define MT6797_CONSYS_HIF_SIZE	0x1100
#define MT6797_CONSYS_EMI_SELECTOR_REG	0x10001f00

/* MT6797 SPM CONN island control, following the vendor clock driver. */
#define NIKEL_SPM_POWERON_CONFIG_EN	0x0000
#define NIKEL_SPM_PWR_STATUS		0x0180
#define NIKEL_SPM_PWR_STATUS_2ND	0x0184
#define NIKEL_SPM_CONN_PWR_CON		0x032c
#define NIKEL_INFRA_TOPAXI_PROTECTEN	0x0220
#define NIKEL_INFRA_TOPAXI_PROTECTSTA1	0x0228
#define NIKEL_CONN_PROT_MASK		(BIT(17) | BIT(18))
#define NIKEL_PWR_RST_B			BIT(0)
#define NIKEL_PWR_ISO			BIT(1)
#define NIKEL_PWR_ON			BIT(2)
#define NIKEL_PWR_ON_2ND		BIT(3)
#define NIKEL_PWR_CLK_DIS		BIT(4)
#define NIKEL_CONN_PWR_STA_MASK		BIT(1)
#define NIKEL_SPM_PROJECT_CODE		0xb16

static void __iomem *nikel_conn_spm;
static void __iomem *nikel_conn_infra;

static int nikel_conn_poll(u32 __iomem *reg, u32 mask, bool set)
{
	unsigned int i;

	for (i = 0; i < 1000; i++) {
		u32 val = readl(reg) & mask;

		if ((val == mask) == set)
			return 0;
		udelay(1);
	}
	return -ETIMEDOUT;
}

int nikel_conn_power_set(bool on)
{
	u32 val;

	if (!nikel_conn_spm || !nikel_conn_infra)
		return -ENODEV;

	writel((NIKEL_SPM_PROJECT_CODE << 16) | BIT(0),
	       nikel_conn_spm + NIKEL_SPM_POWERON_CONFIG_EN);

	if (!on) {
		writel(readl(nikel_conn_infra + NIKEL_INFRA_TOPAXI_PROTECTEN) |
		       NIKEL_CONN_PROT_MASK,
		       nikel_conn_infra + NIKEL_INFRA_TOPAXI_PROTECTEN);
		if (nikel_conn_poll(nikel_conn_infra + NIKEL_INFRA_TOPAXI_PROTECTSTA1,
				    NIKEL_CONN_PROT_MASK, true)) {
			pr_err("nikel-consys: CONN protect timeout off, sta=0x%08x\n",
			       readl(nikel_conn_infra + NIKEL_INFRA_TOPAXI_PROTECTSTA1));
			return -ETIMEDOUT;
		}

		val = readl(nikel_conn_spm + NIKEL_SPM_CONN_PWR_CON);
		writel(val | NIKEL_PWR_ISO | NIKEL_PWR_CLK_DIS,
		       nikel_conn_spm + NIKEL_SPM_CONN_PWR_CON);
		writel(readl(nikel_conn_spm + NIKEL_SPM_CONN_PWR_CON) &
		       ~(NIKEL_PWR_RST_B | NIKEL_PWR_ON | NIKEL_PWR_ON_2ND),
		       nikel_conn_spm + NIKEL_SPM_CONN_PWR_CON);
		if (nikel_conn_poll(nikel_conn_spm + NIKEL_SPM_PWR_STATUS,
				    NIKEL_CONN_PWR_STA_MASK, false) ||
		    nikel_conn_poll(nikel_conn_spm + NIKEL_SPM_PWR_STATUS_2ND,
				    NIKEL_CONN_PWR_STA_MASK, false)) {
			pr_err("nikel-consys: CONN off ack timeout ctrl=0x%08x st=0x%08x/%08x\n",
			       readl(nikel_conn_spm + NIKEL_SPM_CONN_PWR_CON),
			       readl(nikel_conn_spm + NIKEL_SPM_PWR_STATUS),
			       readl(nikel_conn_spm + NIKEL_SPM_PWR_STATUS_2ND));
			return -ETIMEDOUT;
		}
		return 0;
	}

	if ((readl(nikel_conn_spm + NIKEL_SPM_PWR_STATUS) &
	     NIKEL_CONN_PWR_STA_MASK) &&
	    (readl(nikel_conn_spm + NIKEL_SPM_PWR_STATUS_2ND) &
	     NIKEL_CONN_PWR_STA_MASK)) {
		return 0;
	}
	val = readl(nikel_conn_spm + NIKEL_SPM_CONN_PWR_CON);
	writel(val | NIKEL_PWR_ON | NIKEL_PWR_ON_2ND,
	       nikel_conn_spm + NIKEL_SPM_CONN_PWR_CON);
	if (nikel_conn_poll(nikel_conn_spm + NIKEL_SPM_PWR_STATUS,
			    NIKEL_CONN_PWR_STA_MASK, true) ||
	    nikel_conn_poll(nikel_conn_spm + NIKEL_SPM_PWR_STATUS_2ND,
			    NIKEL_CONN_PWR_STA_MASK, true)) {
		pr_err("nikel-consys: CONN on ack timeout ctrl=0x%08x st=0x%08x/%08x\n",
		       readl(nikel_conn_spm + NIKEL_SPM_CONN_PWR_CON),
		       readl(nikel_conn_spm + NIKEL_SPM_PWR_STATUS),
		       readl(nikel_conn_spm + NIKEL_SPM_PWR_STATUS_2ND));
		return -ETIMEDOUT;
	}

	writel(readl(nikel_conn_spm + NIKEL_SPM_CONN_PWR_CON) &
	       ~(NIKEL_PWR_CLK_DIS | NIKEL_PWR_ISO),
	       nikel_conn_spm + NIKEL_SPM_CONN_PWR_CON);
	writel(readl(nikel_conn_spm + NIKEL_SPM_CONN_PWR_CON) | NIKEL_PWR_RST_B,
	       nikel_conn_spm + NIKEL_SPM_CONN_PWR_CON);

	writel(readl(nikel_conn_infra + NIKEL_INFRA_TOPAXI_PROTECTEN) &
	       ~NIKEL_CONN_PROT_MASK,
	       nikel_conn_infra + NIKEL_INFRA_TOPAXI_PROTECTEN);
	if (nikel_conn_poll(nikel_conn_infra + NIKEL_INFRA_TOPAXI_PROTECTSTA1,
			    NIKEL_CONN_PROT_MASK, false)) {
		pr_err("nikel-consys: CONN protect timeout on, sta=0x%08x\n",
		       readl(nikel_conn_infra + NIKEL_INFRA_TOPAXI_PROTECTSTA1));
		return -ETIMEDOUT;
	}
	return 0;
}

#define MT6797_HIF_CMD_SETUP	0x0000
#define MT6797_HIF_CMD52_DATA	0x0004
#define MT6797_HIF_CMD53_DATA	0x1000
#define MT6797_HIF_CCCR_IOEX	0x0002
#define MT6797_HIF_CCCR_IORX	0x0003
#define MT6797_HIF_WIFI_FUNCTION	BIT(1)
#define MT6797_HIF_WCIR_ID	0x0279
#define MT6797_HIF_WHLPCR	0x0004
#define MT6797_HIF_WRPLR	0x0090
#define MT6797_HIF_DRIVER_OWN	BIT(8)
#define MT6797_HIF_DRIVER_OWN_REQUEST	BIT(9)
#define MT6797_HIF_WLAN_READY	BIT(21)
#define MT6797_BOOT_EVENT_MAX	8U
#define MT6797_BOOT_DEBUG_EVENT	0x27U
#define MT6797_BOOT_SLEEPY_EVENT	0x07U
#define MT6797_EMI_MPU_READ	0x82000208
#define MT6797_EMI_MPU_SET	0x82000209
#define MT6797_EMI_REGION18	18U
#define MT6797_EMI_REGION18_RANGE	0x0370
#define MT6797_EMI_REGION18_POLICY	0x03b0
#define MT6797_EMI_REGION19_RANGE	0x0378
#define MT6797_EMI_REGION19_POLICY	0x03b8
#define MT6797_EMI_REGION23_RANGE	0x0398
#define MT6797_EMI_REGION23_POLICY	0x03bc
#define MT6797_EMI_REGION1_RANGE	0x0168
#define MT6797_EMI_REGION19	19U
#define MT6797_EMI_COPY_POLICY	0x00b6da28
#define MT6797_EMI_FINAL_POLICY	0x00b6da2d
#define MT6797_WMT_CLEAR_BYTES	(343 * SZ_1K)
#define MT6797_REMAP_OFF_VALUE	0x180e0000
#define MT6351_VCN33_ACTIVE	(BIT(3) | BIT(1))
#define MT6351_VCN28_HW_CONTROL	BIT(3)
#define MT6351_VCN28_ENABLE	BIT(1)
#define MT6351_VCN28_CLOCK_SELECT	(GENMASK(7, 5) | GENMASK(13, 11))
#define MT6351_VCN28_CLOCK_EXPECTED	((3 << 5) | (3 << 11))

/* Persistent STP link after negotiation, for the Bluetooth HCI client. */
struct mt6797_stp {
	spinlock_t lock;	/* engine, IER, client bindings, flags below */
	struct mutex cmd_lock;	/* one WMT command; BT attach state */
	struct stp_engine engine;
	void __iomem *btif;
	int irq;
	bool running, stopped, bt_attached, wmt_waiting;
	struct timer_list tick;
	struct work_struct stop_work;
	wait_queue_head_t tx_wait;
	struct completion wmt_done;
	const u8 *wmt_expect;
	unsigned int wmt_prefix, wmt_length, wmt_discarded;
	const struct mt6797_bt_ops *bt_ops;
	void *bt_context;
	struct platform_device *bt_pdev;
};

struct mt6797_consys {
#if IS_ENABLED(CONFIG_MT6797_MAC80211)
	/* Built-in owner retains powered HIF and wiphy for the whole boot. */
	struct ieee80211_hw *wlan_hw;
#endif
	struct mt6797_wmt_query wmt_query;
	struct mt6797_wmt_negotiate wmt_negotiate;
	struct mt6797_bt_h1 bt_h1;
	struct mt6797_wmt_versions wmt_versions;
	bool bt_h1_after_negotiate;
	bool bt_hci;
	struct mt6797_stp stp;
	struct {
		struct mt6797_wmt_full_io io;
		unsigned char command[WMT_FULL_MAX_PAYLOAD];
		unsigned char calibration[8];
		struct wmt_init_step step;
		unsigned int completed, antenna_mode, calibration_bytes;
		int result;
		bool enabled, bt_rail, wifi_rail;
	} common_init;
	bool wmt_identity_only;
	bool wmt_negotiate_only;
	bool wmt_query_only;
	int wmt_query_result;
	void __iomem *remap;
	void __iomem *sleep_mask;
	void __iomem *chip_id;
	void __iomem *mcu_acr;
	void __iomem *afe;
	void __iomem *hif;
	void __iomem *emi_selector;
	void __iomem *emi_window;
	u8 __iomem *region19_window;
	struct mt6797_wlan_firmware *wlan_image;
	struct resource reservation;
	struct regulator *vcn18;
	struct regulator *vcn28;
	struct regulator *vcn33_wifi;
	struct regulator *vcn33_bt;
	struct reset_control *conmcu_reset;
	struct generic_pm_domain *conn_domain;
	bool bound;
	bool emi_set_attempted;
	bool emi_sealed;
	bool emi_copy_attempted;
	struct mt6797_init_transaction fw_transaction;
	struct mt6797_hif *fw_hif;
	bool fw_start_attempted;
	bool wmt_init_attempted;
	bool wmt_init_complete;
	bool deferred_start_armed;
	bool deferred_start_attempted;
};

static DEFINE_MUTEX(mt6797_consys_lock);
static struct mt6797_consys mt6797_consys;

static int mt6797_consys_check_supplies(struct device_node *node)
{
	static const char * const names[] = {
		"vcn18-supply", "vcn28-supply", "vcn33-wifi-supply",
	};
	struct device_node *supply;
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(names); i++) {
		supply = of_parse_phandle(node, names[i], 0);
		if (!supply)
			return -EINVAL;
		of_node_put(supply);
	}

	return 0;
}

/* The power probe writes an MT6351-specific bit outside regulator enable. */
static int mt6797_consys_check_vcn28_source(struct device_node *consumer)
{
	struct device_node *supply, *regulators, *pmic;
	int ret;

	supply = of_parse_phandle(consumer, "vcn28-supply", 0);
	if (!supply)
		return -EINVAL;
	regulators = of_get_parent(supply);
	pmic = regulators ? of_get_parent(regulators) : NULL;
	/* nikel: the VCN27/28 rails are described as fixed regulators because
	 * this kernel has no MT6351 regulator driver; accept that form.  The
	 * PMIC-specific VCN28 register checks in the power-on path are then
	 * skipped (pmic == NULL). */
	ret = of_device_is_compatible(supply, "regulator-fixed") ||
	      of_device_is_compatible(supply, "mediatek,mt6351-vcn28") ||
	      (of_node_name_eq(supply, "ldo-vcn28") &&
	       regulators && of_device_is_compatible(regulators,
						      "mediatek,mt6351-regulator") &&
	       pmic && of_device_is_compatible(pmic, "mediatek,mt6351")) ?
	      0 : -EINVAL;
	of_node_put(pmic);
	of_node_put(regulators);
	of_node_put(supply);
	return ret;
}

static int mt6797_consys_check_other_regions(struct device_node *root,
					      struct device_node *target,
					      u64 base, u64 end)
{
	struct device_node *node;
	struct reserved_mem *other;
	u64 other_end;

	for_each_child_of_node(root, node) {
		if (node == target)
			continue;
		other = of_reserved_mem_lookup(node);
		if (!other || !other->size)
			continue;
		if (other->size - 1 > ~(u64)0 - other->base) {
			of_node_put(node);
			return -ERANGE;
		}
		other_end = other->base + other->size - 1;
		if (base <= other_end && other->base <= end) {
			of_node_put(node);
			return -EBUSY;
		}
	}

	return 0;
}

static int mt6797_consys_resolve(struct device_node *consumer,
				 struct resource *reservation)
{
	struct device_node *target, *parent, *root;
	struct resource boot = {};
	struct reserved_mem *rmem;
	u64 end;
	int address_cells, size_cells;
	int ret = -EINVAL;

	if (of_reserved_mem_region_count(consumer) != 1 ||
	    !of_device_is_available(consumer) ||
	    of_node_check_flag(consumer, OF_DYNAMIC) ||
	    of_node_check_flag(consumer, OF_DETACHED))
		return -EINVAL;

	target = of_parse_phandle(consumer, "memory-region", 0);
	if (!target)
		return -ENODEV;
	parent = of_get_parent(target);
	root = of_find_node_by_path("/reserved-memory");
	if (!root || parent != root || !of_device_is_available(root) ||
	    !of_device_is_available(target) ||
	    of_node_check_flag(root, OF_DYNAMIC) ||
	    of_node_check_flag(root, OF_DETACHED) ||
	    of_node_check_flag(target, OF_DYNAMIC) ||
	    of_node_check_flag(target, OF_DETACHED) ||
	    !of_device_is_compatible(target, "mediatek,consys-reserve-memory") ||
	    !of_property_read_bool(target, "no-map") ||
	    of_property_read_bool(target, "reusable") ||
	    of_property_read_bool(target, "no-map-fixup") ||
	    of_device_is_compatible(target, "shared-dma-pool") ||
	    of_device_is_compatible(target, "restricted-dma-pool"))
		goto out;
	address_cells = of_n_addr_cells(target);
	size_cells = of_n_size_cells(target);
	/* Match the boot-allocated form, whose node has no static reg. */
	if (address_cells < 1 || address_cells > 2 ||
	    size_cells < 1 || size_cells > 2 ||
	    of_find_property(target, "reg", NULL) ||
	    of_property_count_u32_elems(target, "size") != size_cells ||
	    of_property_count_u32_elems(target, "alignment") != address_cells ||
	    of_property_count_u32_elems(target, "alloc-ranges") !=
						address_cells + size_cells)
		goto out;

	rmem = of_reserved_mem_lookup(target);
	if (!rmem) {
		ret = -ENODEV;
		goto out;
	}
	if (rmem->ops || rmem->priv) {
		ret = -EOPNOTSUPP;
		goto out;
	}
	if (rmem->size < SZ_1M || !IS_ALIGNED(rmem->base, SZ_1M) ||
	    rmem->base > U32_MAX || SZ_1M - 1 > U32_MAX - rmem->base ||
	    rmem->size - 1 > ~(u64)0 - rmem->base) {
		ret = -ERANGE;
		goto out;
	}
	end = rmem->base + rmem->size - 1;
	ret = of_reserved_mem_region_to_resource(consumer, 0, &boot);
	if (ret)
		goto out;
	if (resource_type(&boot) != IORESOURCE_MEM ||
	    boot.start != rmem->base || boot.end != end) {
		ret = -ESTALE;
		goto out;
	}
	ret = mt6797_consys_check_other_regions(root, target, rmem->base, end);
	if (!ret)
		*reservation = boot;
out:
	of_node_put(root);
	of_node_put(parent);
	of_node_put(target);
	return ret;
}

/* Match the entire no-map boot reservation, not just its first MiB. */
static int mt6797_consys_check_boot_resource(struct resource *res, void *arg)
{
	const struct resource *reservation = arg;

	if (res->start != reservation->start ||
	    res->end != reservation->end ||
	    resource_type(res) != IORESOURCE_MEM ||
	    (res->flags & IORESOURCE_SYSRAM))
		return -EBUSY;

	return 1;
}

static int mt6797_consys_boot_reserved(struct resource *reservation)
{
	int ret;

	ret = walk_iomem_res_desc(IORES_DESC_NONE,
				  IORESOURCE_MEM | IORESOURCE_BUSY,
				  reservation->start, reservation->end,
				  reservation,
				  mt6797_consys_check_boot_resource);
	if (ret == 1)
		return 0;
	return ret < 0 ? ret : -ENODEV;
}

/* Sample only the neighboring WMT window; preserve every byte for its owner. */
static int mt6797_consys_observe_region19(struct device *dev,
					  struct mt6797_consys *owner)
{
	phys_addr_t start = owner->reservation.start + SZ_512K;
	u8 __iomem *window;
	u32 nonzero_bytes = 0;
	unsigned int populated_pages = 0, page, offset;
	int first_page = -1, last_page = -1;

	window = ioremap(start, SZ_512K);
	if (!window)
		return -ENOMEM;
	for (page = 0; page < SZ_512K / SZ_4K; page++) {
		unsigned int page_nonzero = 0;

		for (offset = 0; offset < SZ_4K; offset++)
			page_nonzero += !!readb(window + page * SZ_4K + offset);
		nonzero_bytes += page_nonzero;
		if (page_nonzero) {
			populated_pages++;
			if (first_page < 0)
				first_page = page;
			last_page = page;
		}
	}
	owner->region19_window = window;
	dev_info(dev,
		 "one-shot region 19 read-only: start=%pa bytes=%u nonzero=%u pages=%u first=%d last=%d\n",
		 &start, SZ_512K, nonzero_bytes, populated_pages,
		 first_page, last_page);
	return 0;
}

/* Root-only private export of the same validated, passive no-map window. */
static ssize_t region19_snapshot_read(struct file *file, struct kobject *kobj,
				      struct bin_attribute *attr, char *buf,
				      loff_t off, size_t count)
{
	struct mt6797_consys *owner = dev_get_drvdata(kobj_to_dev(kobj));

	if (!owner || !owner->region19_window || off < 0)
		return -ENODEV;
	if (off >= SZ_512K)
		return 0;
	count = min_t(size_t, count, SZ_512K - off);
	memcpy_fromio(buf, owner->region19_window + off, count);
	return count;
}

static BIN_ATTR_ADMIN_RO(region19_snapshot, SZ_512K);

static u32 mt6797_consys_read_emi(u32 offset);

/* Called with the owner lock held; no CONN power or firmware action. */
static int mt6797_consys_prepare_wmt(struct device *dev,
				    struct mt6797_consys *owner)
{
	struct arm_smccc_res res;
	phys_addr_t start, end;
	u32 remap_before, remap_after, requested, expected_range;
	u32 region1, range18, policy18, range19, policy19;
	u32 range23, policy23, range, policy;
	unsigned int i;
	int ret;

	if (owner != &mt6797_consys || !owner->bound ||
	    !owner->region19_window || owner->wmt_init_attempted) {
		ret = -ENODEV;
		goto out;
	}
	ret = mtk_pm_domain_confirmed_off(owner->conn_domain);
	if (ret)
		goto out;
	remap_before = readl(owner->remap);
	region1 = mt6797_consys_read_emi(MT6797_EMI_REGION1_RANGE);
	range18 = mt6797_consys_read_emi(MT6797_EMI_REGION18_RANGE);
	policy18 = mt6797_consys_read_emi(MT6797_EMI_REGION18_POLICY);
	range19 = mt6797_consys_read_emi(MT6797_EMI_REGION19_RANGE);
	policy19 = mt6797_consys_read_emi(MT6797_EMI_REGION19_POLICY);
	range23 = mt6797_consys_read_emi(MT6797_EMI_REGION23_RANGE);
	policy23 = mt6797_consys_read_emi(MT6797_EMI_REGION23_POLICY);
	dev_info(dev, "one-shot WMT before: remap=0x%08x region1=0x%08x region18=0x%08x/0x%08x\n",
		 remap_before, region1, range18, policy18);
	dev_info(dev, "one-shot WMT before: region19=0x%08x/0x%08x region23=0x%08x/0x%08x CONN=off\n",
		 range19, policy19, range23, policy23);
	if (remap_before != MT6797_REMAP_OFF_VALUE ||
	    (region1 != 0x44604460 && region1 != 0x04600460) ||
	    range18 || policy18 || range19 ||
	    policy19 || range23 || policy23) {
		ret = -EBUSY;
		goto out;
	}
	start = owner->reservation.start + SZ_512K;
	end = start + SZ_512K - 1;
	expected_range = ((u32)(start >> 16) << 16) | (u32)(end >> 16);
	requested = ((u32)owner->reservation.start >> 20) | BIT(12);
	owner->wmt_init_attempted = true;
	arm_smccc_smc(MT6797_EMI_MPU_SET, start, end,
		      (MT6797_EMI_REGION19 << 27) | MT6797_EMI_COPY_POLICY,
		      0, 0, 0, 0, &res);
	ret = (s32)(u32)res.a0;
	range = mt6797_consys_read_emi(MT6797_EMI_REGION19_RANGE);
	policy = mt6797_consys_read_emi(MT6797_EMI_REGION19_POLICY);
	dev_info(dev, "one-shot WMT region19: status=%d range=0x%08x policy=0x%08x\n",
		 ret, range, policy);
	if (ret || range != expected_range ||
	    policy != MT6797_EMI_COPY_POLICY) {
		ret = ret ?: -EIO;
		goto stopped;
	}
	ret = mtk_pm_domain_confirmed_off(owner->conn_domain);
	if (ret)
		goto stopped;
	writel(remap_before | requested, owner->remap);
	remap_after = readl(owner->remap);
	dev_info(dev, "one-shot WMT remap: before=0x%08x after=0x%08x expected=0x%08x\n",
		 remap_before, remap_after, remap_before | requested);
	if (remap_after != (remap_before | requested)) {
		ret = -EIO;
		goto stopped;
	}
	ret = mtk_pm_domain_confirmed_off(owner->conn_domain);
	if (ret)
		goto stopped;
	memset_io(owner->region19_window, 0, MT6797_WMT_CLEAR_BYTES);
	/* Complete the AP clear before checking every byte through the mapping. */
	mb();
	for (i = 0; i < MT6797_WMT_CLEAR_BYTES; i++) {
		if (readb(owner->region19_window + i)) {
			ret = -EIO;
			goto stopped;
		}
	}
	ret = mtk_pm_domain_confirmed_off(owner->conn_domain);
	if (ret || readl(owner->remap) != remap_after ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION19_RANGE) != expected_range ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION19_POLICY) !=
						MT6797_EMI_COPY_POLICY) {
		ret = ret ?: -EIO;
		goto stopped;
	}
	dev_info(dev, "one-shot WMT setup complete: clear=%u verified, CONN held off\n",
		 MT6797_WMT_CLEAR_BYTES);
	owner->wmt_init_complete = true;
	ret = 0;
	goto out;

stopped:
	dev_err(dev, "one-shot WMT setup stopped (%d); state retained\n", ret);
out:
	return ret;
}

static ssize_t region19_prepare_store(struct device *dev,
				      struct device_attribute *attr,
				      const char *buf, size_t count)
{
	int ret;

	if (count != 2 || memcmp(buf, "1\n", 2))
		return -EINVAL;
	mutex_lock(&mt6797_consys_lock);
	ret = mt6797_consys_prepare_wmt(dev, dev_get_drvdata(dev));
	mutex_unlock(&mt6797_consys_lock);
	return ret ?: count;
}

static DEVICE_ATTR_WO(region19_prepare);

/* Associate with CONN only after acquiring the independent shared resources. */
static int mt6797_consys_attach_off_domain(struct device *dev,
					   struct generic_pm_domain **domain)
{
	struct of_phandle_args spec;
	int ret;

	if (dev->pm_domain)
		return -EINVAL;

	ret = of_parse_phandle_with_args(dev->of_node,
					 "mediatek,conn-power-domain",
					 "#power-domain-cells", 0, &spec);
	if (ret == -ENOENT) {
		/* nikel: no SCPSYS genpd provider for MT6797.  The power-on
		 * path performs the SPM CONN handshake itself. */
		*domain = NULL;
		return 0;
	}
	if (ret)
		return ret;
	if (spec.args_count != 1 || spec.args[0] != MT6797_POWER_DOMAIN_CONN ||
	    !of_device_is_compatible(spec.np, "mediatek,mt6797-power-controller")) {
		ret = -EINVAL;
		goto put_node;
	}
	ret = of_genpd_add_device(&spec, dev);
	if (ret == -ENOENT) {
		/* nikel: this kernel has no SCPSYS genpd provider for
		 * MT6797.  The CONSYS power-on path performs the SPM CONN
		 * handshake itself, so continue without a genpd. */
		*domain = NULL;
		of_node_put(spec.np);
		return 0;
	}
	if (ret)
		goto put_node;
	*domain = pd_to_genpd(dev->pm_domain);
	ret = mtk_pm_domain_confirmed_off(*domain);
	if (ret)
		pm_genpd_remove_device(dev);
put_node:
	of_node_put(spec.np);
	return ret;
}

/* This service reads one EMI MPU register; it does not change protection. */
static u32 mt6797_consys_read_emi(u32 offset)
{
	struct arm_smccc_res res;

	arm_smccc_smc(MT6797_EMI_MPU_READ, offset, 0, 0, 0, 0, 0, 0, &res);
	return (u32)res.a0;
}

/* WMT leaves region 19 protected; the earlier probe expects it unused. */
static bool mt6797_consys_region19_admitted(struct mt6797_consys *owner,
					     u32 range, u32 policy)
{
	if (!owner->deferred_start_armed)
		return !range && !policy;

	return owner->wmt_init_complete && owner->deferred_start_attempted &&
	       range ==
	       (((u32)((owner->reservation.start + SZ_512K) >> 16) << 16) |
		(u32)((owner->reservation.start + SZ_1M - 1) >> 16)) &&
	       policy == MT6797_EMI_COPY_POLICY;
}

/* Sample the first-load protection premise only after powered ID admission. */
static bool mt6797_consys_probe_powered_emi(struct device *dev,
					     struct mt6797_consys *owner)
{
	u32 region23_before, region23_after, control;
	u32 region18, policy18, region19, policy19, policy23;
	bool region19_admitted;
	int ret;

	ret = mtk_pm_domain_confirmed_on(owner->conn_domain);
	if (ret)
		goto skipped;
	ret = reset_control_status(owner->conmcu_reset);
	if (ret != 1) {
		ret = ret < 0 ? ret : -EIO;
		goto skipped;
	}
	region23_before = mt6797_consys_read_emi(0x0398);
	control = mt6797_consys_read_emi(0x0168);
	region18 = mt6797_consys_read_emi(0x0370);
	policy18 = mt6797_consys_read_emi(0x03b0);
	region19 = mt6797_consys_read_emi(0x0378);
	policy19 = mt6797_consys_read_emi(0x03b8);
	policy23 = mt6797_consys_read_emi(0x03bc);
	region23_after = mt6797_consys_read_emi(0x0398);
	ret = mtk_pm_domain_confirmed_on(owner->conn_domain);
	if (ret)
		goto skipped;
	ret = reset_control_status(owner->conmcu_reset);
	if (ret != 1) {
		ret = ret < 0 ? ret : -EIO;
		goto skipped;
	}
	region19_admitted = mt6797_consys_region19_admitted(owner, region19,
							   policy19);
	dev_info(dev,
		 "one-shot CONN EMI powered: control1=0x%08x region23-before=0x%08x region23-after=0x%08x\n",
		 control, region23_before, region23_after);
	dev_info(dev,
		 "one-shot CONN EMI powered: region18=0x%08x policy18=0x%08x region19=0x%08x policy19=0x%08x policy23=0x%08x\n",
		 region18, policy18, region19, policy19, policy23);
	/* nikel's first-load region1 value is 0x04600460 (bit 30 clear). */
	return (control == 0x44604460 || control == 0x04600460) &&
	       !region23_before && !region23_after &&
	       !region18 && !policy18 && !policy23 && region19_admitted;

skipped:
	dev_err(dev, "one-shot CONN EMI powered skipped: owner status %d\n", ret);
	return false;
}

/* Caller has confirmed CONN power, chip identity and asserted MCU reset. */
static void mt6797_consys_init_afe(struct mt6797_consys *owner)
{
	static const struct {
		u32 offset;
		u32 value;
	} settings[] = {
		{ 0x20, 0x180b0160 },
		{ 0x50, 0xb8925421 },
		{ 0x54, 0x00006401 },
		{ 0x60, 0xb8925421 },
		{ 0x64, 0x00006401 },
		{ 0x68, 0x08400000 },
		{ 0x6c, 0x0c110200 },
		{ 0x70, 0x012a020a },
		{ 0x84, 0x00006401 },
		{ 0x88, 0x08400000 },
		{ 0x90, 0x012a020a },
	};
	unsigned int i;

	if (!owner->afe)
		return;

	for (i = 0; i < ARRAY_SIZE(settings); i++)
		writel(settings[i].value, owner->afe + settings[i].offset);
}

/* Do not undo an uncertain MCU write or reset transition in this one-shot boot. */
static bool mt6797_consys_probe_reset_release(struct device *dev,
					       struct mt6797_consys *owner)
{
	u32 before, after, chip_id;
	int ret;

	ret = mtk_pm_domain_confirmed_on(owner->conn_domain);
	if (ret)
		goto stopped;
	ret = reset_control_status(owner->conmcu_reset);
	if (ret != 1) {
		ret = ret < 0 ? ret : -EIO;
		goto stopped;
	}
	chip_id = readl(owner->chip_id);
	if (chip_id != 0x0279) {
		ret = -ENODEV;
		goto stopped;
	}
	before = readl(owner->mcu_acr);
	writel(before | MT6797_CONSYS_MCU_ACR_MBIST, owner->mcu_acr);
	after = readl(owner->mcu_acr);
	dev_info(dev, "one-shot CONN MCU ACR: before=0x%08x after=0x%08x\n",
		 before, after);
	if (after != (before | MT6797_CONSYS_MCU_ACR_MBIST)) {
		ret = -EIO;
		goto stopped;
	}
	mt6797_consys_init_afe(owner);
	ret = reset_control_deassert(owner->conmcu_reset);
	if (ret)
		goto stopped;
	ret = reset_control_status(owner->conmcu_reset);
	if (ret != 0) {
		ret = ret < 0 ? ret : -EIO;
		goto stopped;
	}
	msleep(20);
	ret = mtk_pm_domain_confirmed_on(owner->conn_domain);
	if (ret)
		goto stopped;
	ret = reset_control_status(owner->conmcu_reset);
	if (ret != 0) {
		ret = ret < 0 ? ret : -EIO;
		goto stopped;
	}
	chip_id = readl(owner->chip_id);
	dev_info(dev, "one-shot CONN MCU reset released: chip-id=0x%08x, domain ON\n",
		 chip_id);
	if (chip_id != 0x0279) {
		dev_err(dev, "one-shot CONN MCU reset release: unexpected chip ID; state retained\n");
		return false;
	}
	return true;

stopped:
	dev_err(dev, "one-shot CONN MCU reset release stopped (%d); state retained\n",
		ret);
	return false;
}

/* CMD52 function-zero access through the claimed AHB SDIO-like aperture. */
static u8 mt6797_consys_hif_cccr_read(struct mt6797_consys *owner, u32 reg)
{
	writel(reg << 9, owner->hif + MT6797_HIF_CMD_SETUP);
	return readl(owner->hif + MT6797_HIF_CMD52_DATA);
}

static void mt6797_consys_hif_cccr_write(struct mt6797_consys *owner,
					 u32 reg, u8 value)
{
	writel(BIT(31) | (reg << 9) | value,
	       owner->hif + MT6797_HIF_CMD_SETUP);
	writel(value, owner->hif + MT6797_HIF_CMD52_DATA);
}

/* Match only the Gemian PALDO, function-enable and pre-DMA WCIR path. */
static bool mt6797_consys_probe_hif(struct device *dev,
				    struct mt6797_consys *owner)
{
	struct regmap *pmic;
	unsigned int bt_control, wifi_control;
	u32 wcir;
	u8 ioex, iorx;
	int ret;

	ret = mtk_pm_domain_confirmed_on(owner->conn_domain);
	if (ret)
		goto stopped;
	ret = reset_control_status(owner->conmcu_reset);
	if (ret != 0) {
		ret = ret < 0 ? ret : -EIO;
		goto stopped;
	}
	if (readl(owner->chip_id) != MT6797_HIF_WCIR_ID) {
		ret = -ENODEV;
		goto stopped;
	}
	ret = regulator_is_enabled(owner->vcn33_wifi);
	if (ret) {
		ret = ret < 0 ? ret : -EBUSY;
		goto stopped;
	}
	pmic = regulator_get_regmap(owner->vcn33_wifi);
	if (IS_ERR(pmic)) {
		ret = PTR_ERR(pmic);
		goto stopped;
	}
	ret = regmap_read(pmic, MT6351_LDO_VCN33_BT_CON0, &bt_control);
	if (ret)
		goto stopped;
	ret = regmap_read(pmic, MT6351_LDO_VCN33_WIFI_CON0, &wifi_control);
	if (ret)
		goto stopped;
	dev_info(dev, "one-shot HIF VCN33 before: BT=0x%04x WiFi=0x%04x\n",
		 bt_control, wifi_control);
	if ((bt_control | wifi_control) & MT6351_VCN33_ACTIVE) {
		ret = -EBUSY;
		goto stopped;
	}
	ret = regulator_set_voltage(owner->vcn33_wifi, 3300000, 3300000);
	if (ret)
		goto stopped;
	ret = regulator_enable(owner->vcn33_wifi);
	if (ret)
		goto stopped;
	ret = regulator_is_enabled(owner->vcn33_wifi);
	if (ret != 1) {
		ret = ret < 0 ? ret : -EIO;
		goto stopped;
	}
	ret = mtk_pm_domain_confirmed_on(owner->conn_domain);
	if (ret)
		goto stopped;
	ret = reset_control_status(owner->conmcu_reset);
	if (ret != 0) {
		ret = ret < 0 ? ret : -EIO;
		goto stopped;
	}
	ioex = mt6797_consys_hif_cccr_read(owner, MT6797_HIF_CCCR_IOEX);
	iorx = mt6797_consys_hif_cccr_read(owner, MT6797_HIF_CCCR_IORX);
	dev_info(dev, "one-shot HIF before enable: IOEx=0x%02x IORx=0x%02x\n",
		 ioex, iorx);
	if (ioex || iorx) {
		ret = -EBUSY;
		goto stopped;
	}
	mt6797_consys_hif_cccr_write(owner, MT6797_HIF_CCCR_IOEX,
				     MT6797_HIF_WIFI_FUNCTION);
	ioex = mt6797_consys_hif_cccr_read(owner, MT6797_HIF_CCCR_IOEX);
	iorx = mt6797_consys_hif_cccr_read(owner, MT6797_HIF_CCCR_IORX);
	dev_info(dev, "one-shot HIF after enable: IOEx=0x%02x IORx=0x%02x\n",
		 ioex, iorx);
	if (ioex != MT6797_HIF_WIFI_FUNCTION ||
	    iorx != MT6797_HIF_WIFI_FUNCTION) {
		ret = -EIO;
		goto stopped;
	}
	writel(BIT(28) | 4, owner->hif + MT6797_HIF_CMD_SETUP);
	wcir = readl(owner->hif + MT6797_HIF_CMD53_DATA);
	dev_info(dev, "one-shot HIF WCIR=0x%08x\n", wcir);
	if ((wcir & 0xffff) != MT6797_HIF_WCIR_ID) {
		ret = -ENODEV;
		goto stopped;
	}
	dev_info(dev, "one-shot HIF function ready; firmware and DMA held\n");
	return true;

stopped:
	dev_err(dev, "one-shot HIF stopped (%d); state retained\n", ret);
	return false;
}

#if IS_ENABLED(CONFIG_MT6797_HIF_CORE)
/* These function-1 CMD53 accesses share the owner's serial setup/data pair. */
static u32 mt6797_consys_hif_f1_read(struct mt6797_consys *owner, u32 reg)
{
	writel(BIT(28) | (reg << 9) | 4, owner->hif + MT6797_HIF_CMD_SETUP);
	return readl(owner->hif + MT6797_HIF_CMD53_DATA);
}

static void mt6797_consys_hif_f1_write(struct mt6797_consys *owner,
					      u32 reg, u32 value)
{
	writel(BIT(31) | BIT(28) | (reg << 9) | 4,
	       owner->hif + MT6797_HIF_CMD_SETUP);
	writel(value, owner->hif + MT6797_HIF_CMD53_DATA);
}

#if IS_ENABLED(CONFIG_MT6797_HIF_TX_STATUS_PROBE)
static int mt6797_consys_observe_tx_status(struct device *dev,
					struct mt6797_consys *owner, bool post)
{
	struct mt6797_hif_tx_status status[2];
	struct mt6797_normal_release account[2];
	unsigned int count = post ? 2 : 1;
	unsigned int n, i, snapshot;
	int ret;

	if (IS_ENABLED(CONFIG_MT6797_HIF_TC4_RECONCILE))
		ret = mt6797_hif_account_tx_status(owner->fw_hif,
				ktime_get_ns() + NSEC_PER_SEC, count, status,
				account);
	else
		ret = mt6797_hif_observe_tx_status(owner->fw_hif,
				ktime_get_ns() + NSEC_PER_SEC, count, status);
	for (n = 0; n < count; n++) {
		snapshot = n + (post ? 1 : 0);
		dev_info(dev,
			 "one-shot WLAN TX status: snapshot=%u status=%d valid=0x%03x WHCR=0x%08x WHISR=0x%08x\n",
			 snapshot, ret, status[n].valid_words,
			 status[n].whcr, status[n].whisr);
		for (i = 0; i < 8; i++)
			if (status[n].valid_words & (1U << (i + 2)))
				dev_info(dev,
					 "one-shot WLAN returned pages: snapshot=%u word=%u value=0x%08x\n",
					 snapshot, i, status[n].wtqcr[i]);
	}
	if (IS_ENABLED(CONFIG_MT6797_HIF_TC4_RECONCILE)) {
		for (n = 0; n < count; n++)
			dev_info(dev,
				 "one-shot WLAN TC4 reconciliation: snapshot=%u status=%d released=%u free=%u pending_cpu=%u pending_ffa=%u\n",
				 n + (post ? 1 : 0), ret,
				 account[n].released_pages, account[n].tc4_free,
				 account[n].pending_cpu, account[n].pending_ffa);
	}
	return ret;
}
#endif

/* Debug and sleepy notices precede normal configuration. Keep active host
 * ownership through the exact sleepy notice; no low-power handoff is made.
 * Any other event or malformed notice stops this bounded session.
 */
static int mt6797_consys_drain_boot_events(struct device *dev,
					   struct mt6797_consys *owner)
{
	struct mt6797_hif_rx_result rx;
	u64 deadline = ktime_get_ns() + NSEC_PER_SEC;
	u8 *packet;
	u32 last = 0, whlpcr;
	unsigned int count = 0;
	unsigned int debug = 0, sleepy = 0;
	int ret = -E2BIG;

	packet = kmalloc(MT6797_HIF_RX_MAX_PACKET, GFP_KERNEL);
	if (!packet)
		return -ENOMEM;
	while (count < MT6797_BOOT_EVENT_MAX) {
		ret = mt6797_hif_receive_packet(owner->fw_hif, 0, deadline,
						packet, MT6797_HIF_RX_MAX_PACKET,
						&rx);
		/* Keep metadata from this existing read before admission refuses it.
		 * Do not dump event bodies or consume another packet for diagnosis.
		 */
		dev_info(dev,
			 "one-shot WLAN boot RX: attempt=%u status=%d pre_valid=%u pre=0x%08x setup=%u complete=%u staging=%zu post_valid=%u post=0x%08x len=%zu type=0x%04x\n",
			 count + 1, ret, rx.pre_valid, rx.pre_wrplr,
			 rx.rx_setup, rx.rx_complete, rx.staging_bytes,
			 rx.post_valid, rx.post_wrplr, rx.logical_bytes,
			 rx.packet_type);
		if (!ret && rx.logical_bytes >= 8 && rx.packet_type == 0xe000)
			dev_info(dev,
				 "one-shot WLAN boot event: attempt=%u id=0x%02x seq=%u\n",
				 count + 1, packet[4], packet[5]);
		if (ret == -EAGAIN) {
			last = rx.pre_wrplr;
			ret = last >> 16 ? -EBUSY : 0;
			break;
		}
		if (ret)
			break;
		last = rx.post_wrplr;
		if (rx.logical_bytes < 8 || rx.packet_type != 0xe000) {
			ret = -EPROTO;
			break;
		}
		if (packet[4] == MT6797_BOOT_DEBUG_EVENT) {
			debug++;
		} else if (packet[4] == MT6797_BOOT_SLEEPY_EVENT) {
			if (rx.logical_bytes != 12) {
				ret = -EPROTO;
				break;
			}
			/* Admit only boolean state values; retain the active owner.
			 * Reserved bytes and unsolicited sequence are not an ACK.
			 */
			whlpcr = 0;
			ret = -EPROTO;
			if (packet[8] <= 1)
				ret = mt6797_hif_read32(owner->fw_hif,
						       MT6797_HIF_WHLPCR,
						       deadline, &whlpcr);
			if (!ret && !(whlpcr & MT6797_HIF_DRIVER_OWN))
				ret = -EACCES;
			dev_info(dev,
				 "one-shot WLAN boot sleepy: status=%d state=%u WHLPCR=0x%08x\n",
				 ret, packet[8], whlpcr);
			if (ret)
				break;
			sleepy++;
		} else {
			ret = -EPROTO;
			break;
		}
		count++;
		if (!last)
			break;
		if (last >> 16) {
			ret = -EBUSY;
			break;
		}
	}
	if (!ret && count == MT6797_BOOT_EVENT_MAX && last)
		ret = -E2BIG;
	dev_info(dev,
		 "one-shot WLAN boot event drain: status=%d count=%u debug=%u sleepy=%u post=0x%08x\n",
		 ret, count, debug, sleepy, last);
	kfree_sensitive(packet);
	return ret;
}

/* No IRQ consumer or competing HIF driver is registered in this one-shot boot. */
static void mt6797_consys_probe_firmware_start(struct device *dev,
					       struct mt6797_consys *owner)
{
	struct mt6797_wifi_record *record = NULL;
	static const u8 start[16] = {
		16, 0, 0, 0x80, 2, 0xa0, 0, 3,
	};
	struct mt6797_wlan_ordinary_result ordinary = {};
	struct mt6797_normal_capability capability;
	struct mt6797_capability_trace cap_trace;
	u64 deadline;
	u32 whlpcr, wrplr, wcir = 0;
	unsigned int i;
	bool own_requested = false;
	int ret;

	ret = mtk_pm_domain_confirmed_on(owner->conn_domain);
	if (ret)
		goto stopped;
	ret = reset_control_status(owner->conmcu_reset);
	if (ret != 0) {
		ret = ret < 0 ? ret : -EIO;
		goto stopped;
	}
	if (!owner->emi_sealed || !owner->emi_window || !owner->wlan_image ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION18_POLICY) !=
	    MT6797_EMI_FINAL_POLICY) {
		ret = -EINVAL;
		goto stopped;
	}
	whlpcr = mt6797_consys_hif_f1_read(owner, MT6797_HIF_WHLPCR);
	dev_info(dev, "one-shot WLAN HIF ownership before: WHLPCR=0x%08x\n",
		 whlpcr);
	if (!(whlpcr & MT6797_HIF_DRIVER_OWN)) {
		own_requested = true;
		mt6797_consys_hif_f1_write(owner, MT6797_HIF_WHLPCR,
					  MT6797_HIF_DRIVER_OWN_REQUEST);
		for (i = 0; i < 2048; i++) {
			usleep_range(1000, 1500);
			whlpcr = mt6797_consys_hif_f1_read(owner,
							 MT6797_HIF_WHLPCR);
			if (whlpcr & MT6797_HIF_DRIVER_OWN)
				break;
		}
	}
	dev_info(dev,
		 "one-shot WLAN HIF ownership after: WHLPCR=0x%08x requested=%d\n",
		 whlpcr, own_requested);
	if (!(whlpcr & MT6797_HIF_DRIVER_OWN)) {
		ret = -ETIMEDOUT;
		goto stopped;
	}
	wrplr = mt6797_consys_hif_f1_read(owner, MT6797_HIF_WRPLR);
	wcir = mt6797_consys_hif_f1_read(owner, 0);
	dev_info(dev,
		 "one-shot WLAN INIT before: WRPLR=0x%08x WCIR=0x%08x\n",
		 wrplr, wcir);
	if (wrplr || (wcir & 0xffff) != MT6797_HIF_WCIR_ID ||
	    (wcir & MT6797_HIF_WLAN_READY)) {
		ret = -EBUSY;
		goto stopped;
	}
	/* This is the first INIT transaction after function enable in this boot. */
	owner->fw_transaction.free_pages = 104;
	owner->fw_transaction.start_free_pages = 104;
	owner->fw_hif = mt6797_hif_alloc(owner->hif,
					  MT6797_CONSYS_HIF_SIZE,
					  &owner->fw_transaction);
	if (IS_ERR(owner->fw_hif)) {
		ret = PTR_ERR(owner->fw_hif);
		owner->fw_hif = NULL;
		goto stopped;
	}
	ret = mt6797_wlan_firmware_submit_ordinary(owner->wlan_image,
						 owner->fw_hif, &ordinary);
	dev_info(dev,
		 "one-shot WLAN ordinary transfer: status=%d completed=%u/2 bytes=%zu/14832 failed_index=%u firmware_status=%u partial=%zu\n",
		 ret, ordinary.sections, ordinary.bytes, ordinary.failed_index,
		 ordinary.firmware_status, ordinary.partial_submitted);
	if (ret)
		goto stopped;
	ret = mt6797_hif_read32(owner->fw_hif, 0,
				ktime_get_ns() + NSEC_PER_SEC, &wcir);
	if (ret || (wcir & MT6797_HIF_WLAN_READY) ||
	    (wcir & 0xffff) != MT6797_HIF_WCIR_ID ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION18_POLICY) !=
	    MT6797_EMI_FINAL_POLICY) {
		ret = ret ?: -EIO;
		goto stopped;
	}
	owner->fw_start_attempted = true;
	deadline = ktime_get_ns() + NSEC_PER_SEC;
	ret = mt6797_hif_start_submit(owner->fw_hif, start, sizeof(start), 3,
					     deadline);
	dev_info(dev, "one-shot WLAN START submit: status=%d\n", ret);
	if (ret)
		goto stopped;
	do {
		ret = mt6797_hif_start_observe_ready(owner->fw_hif, &wcir);
		if (ret == -EAGAIN)
			usleep_range(10000, 12000);
	} while (ret == -EAGAIN);
	dev_info(dev, "one-shot WLAN START ready: status=%d WCIR=0x%08x\n",
		 ret, wcir);
	if (ret || (wcir & 0xffff) != MT6797_HIF_WCIR_ID) {
		ret = ret ?: -ENODEV;
		goto stopped;
	}
	dev_info(dev, "one-shot WLAN firmware ready; radio commands and DMA held\n");
#if IS_ENABLED(CONFIG_MT6797_HIF_TX_STATUS_PROBE)
	ret = mt6797_consys_observe_tx_status(dev, owner, false);
	if (ret)
		goto stopped;
#endif
	ret = mt6797_hif_query_capability(owner->fw_hif, 4,
					  ktime_get_ns() + NSEC_PER_SEC,
					  &capability, &cap_trace);
	dev_info(dev, "one-shot WLAN capability query: status=%d\n", ret);
	dev_info(dev,
		 "one-shot WLAN capability trace: stage=%u pre_valid=%d pre=0x%08x tx_setup=%d tx_complete=%d tx_bytes=%zu post_valid=%d post=0x%08x rx_setup=%d rx_complete=%d rx_bytes=%zu\n",
		 (unsigned int)cap_trace.stage, cap_trace.pre_valid, cap_trace.pre_wrplr,
		 cap_trace.tx_setup, cap_trace.tx_complete, cap_trace.tx_bytes,
		 cap_trace.post_valid, cap_trace.post_wrplr, cap_trace.rx_setup,
		 cap_trace.rx_complete, cap_trace.rx_bytes);
	if (cap_trace.rx_complete)
		dev_info(dev,
			 "one-shot WLAN capability event header: len=%u type=0x%04x id=%u seq=%u\n",
			 cap_trace.event_length, cap_trace.packet_type,
			 (unsigned int)cap_trace.event_id,
			 (unsigned int)cap_trace.event_sequence);
	if (!ret)
		dev_info(dev,
			 "one-shot WLAN capability: product=0x%04x own=0x%04x peer=0x%04x 5g_disabled=%u eeprom_used=%u rf_fail=%u bb_fail=%u\n",
			 capability.product, capability.firmware_own,
			 capability.firmware_peer, capability.hw_5g_disabled,
			 capability.eeprom_used, capability.rf_cal_fail,
			 capability.bb_cal_fail);
	if (ret)
		goto stopped;
	ret = mt6797_consys_drain_boot_events(dev, owner);
	if (ret)
		goto stopped;
	ret = mt6797_wifi_record_prepare(dev, &record);
	dev_info(dev, "one-shot WLAN private record prepare: status=%d\n", ret);
#if IS_ENABLED(CONFIG_MT6797_MAC80211)
	if (!ret) {
		ret = mt6797_mac_register(dev, owner->fw_hif, &capability,
					 record, &owner->wlan_hw);
		dev_info(dev, "one-shot WLAN regulatory configuration: status=%d\n",
			 ret);
	}
#endif
	mt6797_wifi_record_release(record);
	if (ret)
		goto stopped;
#if IS_ENABLED(CONFIG_MT6797_HIF_TX_STATUS_PROBE)
	/* The only later normal sender is the RTNL-serialized notifier. */
	rtnl_lock();
	ret = mt6797_consys_observe_tx_status(dev, owner, true);
	rtnl_unlock();
	if (ret)
		goto stopped;
#if IS_ENABLED(CONFIG_MT6797_PASSIVE_SCAN)
	mt6797_mac_scan_ready(owner->wlan_hw);
#endif
#endif
	return;

stopped:
	dev_err(dev,
		"one-shot WLAN firmware stopped (%d); ordinary=%u/2 start=%d, state retained\n",
		ret, ordinary.sections, owner->fw_start_attempted);
}
#endif

/* One diagnostic SMC pair; retain the reserved window and powered owner. */
#if IS_ENABLED(CONFIG_MT6797_HIF_CORE)
static int mt6797_consys_copy_emi_section(void *context, unsigned int index,
					 u32 offset, const u8 *data, size_t bytes)
{
	struct mt6797_consys *owner = context;
	u8 verify[256];
	size_t done = 0;

	if (!owner || !owner->emi_window || !data || index < 2 || index > 3 ||
	    offset >= SZ_512K || !bytes || bytes > SZ_512K - offset)
		return -EINVAL;
	while (done < bytes) {
		size_t length = min(sizeof(verify), bytes - done);
		void __iomem *destination = (u8 __iomem *)owner->emi_window +
					    offset + done;

		owner->emi_copy_attempted = true;
		memcpy_toio(destination, data + done, length);
		/* Complete these AP stores before checking the reserved window. */
		wmb();
		memcpy_fromio(verify, destination, length);
		if (memcmp(verify, data + done, length))
			return -EIO;
		done += length;
	}
	return 0;
}
#endif

static void mt6797_consys_probe_emi_set(struct device *dev,
					struct mt6797_consys *owner,
					bool copy_probe, bool firmware_start_probe)
{
	struct arm_smccc_res res;
	struct mt6797_wlan_firmware_summary summary;
	struct mt6797_wlan_emi_copy_result copied = {};
	phys_addr_t start = owner->reservation.start;
	phys_addr_t end = start + SZ_512K - 1;
	u32 expected = ((u32)(start >> 16) << 16) | (u32)(end >> 16);
	u32 before18, before19, before19_policy, before23, range, policy;
	u32 selector;
	unsigned long raw;
	int ret, copy_ret = 0;

	ret = mtk_pm_domain_confirmed_on(owner->conn_domain);
	if (ret)
		goto stopped;
	ret = reset_control_status(owner->conmcu_reset);
	if (ret != 0) {
		ret = ret < 0 ? ret : -EIO;
		goto stopped;
	}
	selector = readl(owner->emi_selector);
	if (readl(owner->chip_id) != MT6797_HIF_WCIR_ID ||
	    !(selector & BIT(13)) ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION1_RANGE) != 0x44604460) {
		ret = -ENODEV;
		goto stopped;
	}
	before18 = mt6797_consys_read_emi(MT6797_EMI_REGION18_RANGE);
	before19 = mt6797_consys_read_emi(MT6797_EMI_REGION19_RANGE);
	before19_policy = mt6797_consys_read_emi(MT6797_EMI_REGION19_POLICY);
	before23 = mt6797_consys_read_emi(MT6797_EMI_REGION23_RANGE);
	if (before18 || before23 ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION18_POLICY) ||
	    !mt6797_consys_region19_admitted(owner, before19, before19_policy)) {
		ret = -EBUSY;
		goto stopped;
	}
	if (copy_probe) {
#if IS_ENABLED(CONFIG_MT6797_HIF_CORE)
		ret = mt6797_wlan_firmware_prepare(dev, &owner->wlan_image);
		if (ret)
			goto stopped;
		ret = mt6797_wlan_firmware_summary(owner->wlan_image, &summary);
		if (ret || summary.sections != 4 ||
		    summary.ordinary_sections != 2 ||
		    summary.ordinary_bytes != 14832 ||
		    summary.emi_sections != 2 ||
		    summary.emi_bytes != 396688) {
			ret = ret ?: -EINVAL;
			goto stopped;
		}
		owner->emi_window = ioremap(start, SZ_512K);
		if (!owner->emi_window) {
			ret = -ENOMEM;
			goto stopped;
		}
#else
		ret = -EOPNOTSUPP;
		goto stopped;
#endif
	}
	dev_info(dev,
		 "one-shot EMI before: selector=0x%08x region18=0x%08x region19=0x%08x region23=0x%08x\n",
		 selector, before18, before19, before23);
	owner->emi_set_attempted = true;
	arm_smccc_smc(MT6797_EMI_MPU_SET, start, end,
		      (MT6797_EMI_REGION18 << 27) | MT6797_EMI_COPY_POLICY,
		      0, 0, 0, 0, &res);
	raw = res.a0;
	ret = (s32)(u32)raw;
	range = mt6797_consys_read_emi(MT6797_EMI_REGION18_RANGE);
	policy = mt6797_consys_read_emi(MT6797_EMI_REGION18_POLICY);
	dev_info(dev,
		 "one-shot EMI copy policy: raw=0x%016lx status=%d range=0x%08x policy=0x%08x\n",
		 raw, ret, range, policy);
	if (ret || range != expected || policy != MT6797_EMI_COPY_POLICY) {
		ret = ret ?: -EIO;
		goto stopped;
	}
	if (copy_probe) {
#if IS_ENABLED(CONFIG_MT6797_HIF_CORE)
		copy_ret = mt6797_wlan_firmware_copy_emi(owner->wlan_image,
					      mt6797_consys_copy_emi_section,
					      owner, &copied);
		dev_info(dev,
			 "one-shot EMI firmware copy: status=%d completed=%u/%u bytes=%zu/%zu attempted=%d\n",
			 copy_ret, copied.sections, summary.emi_sections,
			 copied.bytes, summary.emi_bytes,
			 owner->emi_copy_attempted);
		/* After an admitted copy attempt, seal even if readback failed. */
		if (copy_ret)
			goto seal;
		/* Publish the verified bytes before the secure policy transition. */
		mb();
#endif
	}
seal:
	arm_smccc_smc(MT6797_EMI_MPU_SET, start, end,
		      (MT6797_EMI_REGION18 << 27) | MT6797_EMI_FINAL_POLICY,
		      0, 0, 0, 0, &res);
	raw = res.a0;
	ret = (s32)(u32)raw;
	range = mt6797_consys_read_emi(MT6797_EMI_REGION18_RANGE);
	policy = mt6797_consys_read_emi(MT6797_EMI_REGION18_POLICY);
	dev_info(dev,
		 "one-shot EMI final policy: raw=0x%016lx status=%d range=0x%08x policy=0x%08x\n",
		 raw, ret, range, policy);
	if (ret || copy_ret || (copy_probe &&
	    (copied.sections != summary.emi_sections ||
	     copied.bytes != summary.emi_bytes)) ||
	    range != expected || policy != MT6797_EMI_FINAL_POLICY ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION19_RANGE) != before19 ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION19_POLICY) != before19_policy ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION23_RANGE) != before23 ||
	    readl(owner->emi_selector) != selector) {
		ret = ret ?: (copy_ret ?: -EIO);
		goto stopped;
	}
	owner->emi_sealed = true;
	dev_info(dev,
		 "one-shot EMI region 18 sealed; copy=%d, firmware start gated and DMA held\n",
		 copy_probe);
#if IS_ENABLED(CONFIG_MT6797_HIF_CORE)
	if (firmware_start_probe)
		mt6797_consys_probe_firmware_start(dev, owner);
#else
	if (firmware_start_probe)
		dev_err(dev, "one-shot WLAN firmware unavailable: HIF core disabled\n");
#endif
	return;

stopped:
	if (!owner->emi_set_attempted) {
		if (owner->emi_window) {
			iounmap(owner->emi_window);
			owner->emi_window = NULL;
		}
#if IS_ENABLED(CONFIG_MT6797_HIF_CORE)
		mt6797_wlan_firmware_release(owner->wlan_image);
		owner->wlan_image = NULL;
#endif
	}
	dev_err(dev,
		"one-shot EMI set stopped (%d); attempted=%d copied=%d sealed=%d, state retained\n",
		ret, owner->emi_set_attempted, owner->emi_copy_attempted,
		owner->emi_sealed);
}

/* One attempt per boot. Keep every acquired vote after any uncertain effect. */
static int mt6797_consys_wmt_versions(struct device *dev,
				      struct mt6797_consys *owner)
{
	struct mt6797_wmt_versions *versions = &owner->wmt_versions;
	unsigned int ordinal;
	char prefix[32];
	int ret;

	ret = mt6797_wmt_query_setup(&owner->wmt_query);
	if (!ret) {
		versions->btif = owner->wmt_query.btif;
		versions->irq = owner->wmt_query.irq;
		versions->clocks_held = owner->wmt_query.clocks_held;
		ret = mt6797_wmt_versions_once(versions);
	}
	dev_info(dev,
		 "one-shot WMT versions: result=%d completed=%u clocks-held=%d\n",
		 ret, versions->completed, owner->wmt_query.clocks_held);
	for (ordinal = 0; ordinal < 3; ordinal++) {
		struct mt6797_wmt_version_io *io = &versions->reads[ordinal];

		if (!io->prepared)
			continue;
		dev_info(dev,
			 "WMT version %u: result=%d tx=%u rx=%u services=%u terminal=%d\n",
			 ordinal, io->result, io->tx_count, io->rx_count,
			 io->services, io->terminal);
		snprintf(prefix, sizeof(prefix), "WMT version %u TX: ", ordinal);
		print_hex_dump(KERN_INFO, prefix, DUMP_PREFIX_OFFSET, 16, 1,
			       io->command, io->tx_count, false);
		snprintf(prefix, sizeof(prefix), "WMT version %u RX: ", ordinal);
		print_hex_dump(KERN_INFO, prefix, DUMP_PREFIX_OFFSET, 16, 1,
			       io->received, io->rx_count, false);
	}
	return ret;
}

static int mt6797_consys_bt_h1(struct device *dev, struct mt6797_consys *owner)
{
	struct mt6797_bt_h1 *bt = &owner->bt_h1;
	struct mt6797_wmt_full_io *io;
	char prefix[32];
	unsigned int i;
	int ret;

	ret = mt6797_bt_h1_once(bt, &owner->wmt_negotiate, owner->vcn33_bt);
	dev_info(dev,
		 "one-shot BT H1: result=%d completed=%u/%u vcn33-bt-held=%d tx-seq=%u rx-seq=%u peer-ack=%u local-ack=%u\n",
		 ret, bt->completed, BT_H1_STEPS, bt->regulator_on,
		 owner->wmt_negotiate.link.transport.tx_next,
		 owner->wmt_negotiate.link.transport.rx_next,
		 owner->wmt_negotiate.link.transport.peer_ack,
		 owner->wmt_negotiate.link.transport.local_ack);
	/* Bounded raw bytes for the private sealed session log only. */
	for (i = 0; i < BT_H1_STEPS && bt->io[i].prepared; i++) {
		io = &bt->io[i];
		dev_info(dev,
			 "BT H1 %s: result=%d tx=%u rx=%u services=%u frames=%u\n",
			 bt_h1_steps[i].name, io->result, io->tx_count,
			 io->rx_count, io->services, io->frames);
		snprintf(prefix, sizeof(prefix), "BT H1 %u TX: ", i);
		print_hex_dump(KERN_INFO, prefix, DUMP_PREFIX_OFFSET, 16, 1,
			       io->command,
			       min_t(unsigned int, io->tx_count,
				     bt_h1_steps[i].length + 6), false);
		snprintf(prefix, sizeof(prefix), "BT H1 %u RX: ", i);
		print_hex_dump(KERN_INFO, prefix, DUMP_PREFIX_OFFSET, 16, 1,
			       io->received, io->rx_count, false);
	}
	return ret;
}

#define MT6797_WMT_INIT_BUDGET_MS 60000U
/* Vendor WMT_LIB_RX_TIMEOUT, used for every WMT event including calibration. */
#define MT6797_WMT_INIT_EXCHANGE_MS 2000U

/* Retained Gemian pair, in download order; contents stay outside the kernel. */
static const struct {
	const char *name;
	u8 sha256[SHA256_DIGEST_SIZE];
} mt6797_rom_patches[2] = {
	{ "mediatek/mt6797/ROMv3_patch_1_1_hdr.bin", {
		0x57, 0x32, 0xc0, 0x73, 0x03, 0x80, 0xe9, 0x37, 0xb4, 0x8a, 0xd1, 0x69,
		0xf2, 0x80, 0x5b, 0x65, 0xe8, 0xd4, 0xa1, 0x78, 0x26, 0x55, 0x66, 0xc5,
		0x08, 0x3c, 0xb2, 0xcc, 0x2d, 0x24, 0x9f, 0x1e } },
	{ "mediatek/mt6797/ROMv3_patch_1_0_hdr.bin", {
		0x45, 0x0c, 0x2b, 0x09, 0x49, 0xcf, 0x87, 0x92, 0x17, 0xac, 0x9a, 0xef,
		0x81, 0xb1, 0x8b, 0x86, 0x09, 0x82, 0xf0, 0xe6, 0x93, 0x40, 0x78, 0x4b,
		0x44, 0x8b, 0x54, 0x36, 0x5d, 0x8c, 0xf6, 0x30 } },
};

static int mt6797_consys_init_rail(struct regulator *rail, bool on, bool *state)
{
	int ret;

	if (*state == on)
		return -EPROTO;
	if (!on) {
		ret = regulator_disable(rail);
		if (!ret)
			*state = false;
		return ret;
	}
	ret = regulator_is_enabled(rail);
	if (ret < 0)
		return ret;
	/* nikel: fixed rails report always-on; balance the reference below. */
	ret = regulator_set_voltage(rail, 3300000, 3300000);
	if (!ret)
		ret = regulator_enable(rail);
	if (ret)
		return ret;
	*state = true;
	ret = regulator_is_enabled(rail);
	return ret == 1 ? 0 : (ret < 0 ? ret : -EIO);
}

/*
 * Fixed common initialization on the negotiated link. The first failure
 * stops the sequence; power, clocks and rails stay as they are for reviewed
 * recovery. WLAN START and scan are not part of this sequence.
 */
static int mt6797_consys_common_init(struct device *dev, struct mt6797_consys *owner)
{
	struct mt6797_wmt_negotiate *n = &owner->wmt_negotiate;
	typeof(owner->common_init) *ci = &owner->common_init;
	const struct firmware *fw[2] = {};
	struct wmt_rom_patch pair[2];
	u8 digest[SHA256_DIGEST_SIZE];
	unsigned long budget, wait;
	unsigned int i;
	int ret;

	for (i = 0; i < 2; i++) {
		ret = request_firmware(&fw[i], mt6797_rom_patches[i].name, dev);
		if (ret)
			goto out;
		sha256(fw[i]->data, fw[i]->size, digest);
		if (memcmp(digest, mt6797_rom_patches[i].sha256, sizeof(digest)) ||
		    wmt_rom_patch_parse(fw[i]->data, fw[i]->size, i + 1, &pair[i])) {
			ret = -EINVAL;
			goto out;
		}
	}
	budget = jiffies + msecs_to_jiffies(MT6797_WMT_INIT_BUDGET_MS);
	wait = msecs_to_jiffies(MT6797_WMT_INIT_EXCHANGE_MS);
	for (i = 0; i < WMT_INIT_STEPS; i++) {
		if (time_after_eq(jiffies, budget)) {
			ret = -ETIMEDOUT;
			goto out;
		}
		ret = mt6797_wmt_init_step(pair, ci->antenna_mode, i, ci->command,
					   sizeof(ci->command), &ci->step) ? -EINVAL : 0;
		if (ret)
			goto out;
		switch (ci->step.kind) {
		case WMT_INIT_BT_RAIL_ON:
		case WMT_INIT_BT_RAIL_OFF:
			ret = mt6797_consys_init_rail(owner->vcn33_bt,
						      ci->step.kind == WMT_INIT_BT_RAIL_ON,
						      &ci->bt_rail);
			break;
		case WMT_INIT_WIFI_RAIL_ON:
		case WMT_INIT_WIFI_RAIL_OFF:
			ret = mt6797_consys_init_rail(owner->vcn33_wifi,
						      ci->step.kind == WMT_INIT_WIFI_RAIL_ON,
						      &ci->wifi_rail);
			break;
		default:
			ret = mt6797_stp_task_prepare(&ci->io, n->first.btif, n->first.irq,
						      &n->link, STP_FULL_TASK_WMT,
						      ci->command, ci->step.length,
						      ci->step.expected, ci->step.prefix,
						      ci->step.expected_length,
						      jiffies + wait);
			if (!ret)
				ret = mt6797_wmt_full_exchange(&ci->io);
			if (!ret && i == WMT_INIT_CALIBRATION) {
				ci->calibration_bytes = min_t(unsigned int, ci->io.rx_count,
							      sizeof(ci->calibration));
				memcpy(ci->calibration, ci->io.received,
				       ci->calibration_bytes);
			}
		}
		if (ret)
			goto out;
		ci->completed = i + 1;
	}
out:
	ci->result = ret;
	for (i = 0; i < 2; i++)
		release_firmware(fw[i]);
	dev_info(dev,
		 "one-shot WMT common init: result=%d completed=%u/%u bt-rail=%d wifi-rail=%d link=%u/%u/%u/%u\n",
		 ret, ci->completed, WMT_INIT_STEPS, ci->bt_rail, ci->wifi_rail,
		 n->link.transport.tx_next, n->link.transport.rx_next,
		 n->link.transport.peer_ack, n->link.transport.local_ack);
	print_hex_dump(KERN_INFO, "WMT common init calibration RX: ", DUMP_PREFIX_OFFSET,
		       16, 1, ci->calibration, ci->calibration_bytes, false);
	if (ret && ci->completed < WMT_INIT_STEPS && ci->io.prepared) {
		dev_info(dev, "WMT common init failed step %u: tx=%u rx=%u services=%u frames=%u\n",
			 ci->completed, ci->io.tx_count, ci->io.rx_count,
			 ci->io.services, ci->io.frames);
		print_hex_dump(KERN_INFO, "WMT common init failed RX: ", DUMP_PREFIX_OFFSET,
			       16, 1, ci->io.received, ci->io.rx_count, false);
	}
	return ret;
}

#define MT6797_STP_ACK_TIMEOUT_MS 2000U
#define MT6797_STP_WMT_TIMEOUT_MS 2000U
#define MT6797_STP_TICK_MS 100U
#define MT6797_STP_RX_BUDGET 256U
#define MT6797_STP_SEND_WAIT_MS 1000U
#define MT6797_BTIF_IER 0x04
#define MT6797_BTIF_IIR 0x08
#define MT6797_BTIF_LSR 0x14

/* Lock held. Fill the FIFO while it is empty; TX-empty IRQ only while needed. */
static void mt6797_stp_pump(struct mt6797_stp *s)
{
	const unsigned char *bytes;
	unsigned int pending, n, i;

	while ((pending = stp_engine_tx_pending(&s->engine))) {
		if (!(readl(s->btif + MT6797_BTIF_LSR) & BIT(5)))
			break;
		n = min(pending, 16U);
		bytes = stp_engine_tx_bytes(&s->engine);
		for (i = 0; i < n; i++)
			writeb(bytes[i], s->btif);
		if (stp_engine_tx_done(&s->engine, n, jiffies))
			break;
	}
	writel(s->engine.failed ? 0 : stp_engine_tx_pending(&s->engine) ? 3 : 1,
	       s->btif + MT6797_BTIF_IER);
}

/* Lock held. Fail-stop: no retry or resync; power and clocks stay as they are. */
static void mt6797_stp_stop_locked(struct mt6797_stp *s)
{
	if (s->stopped)
		return;
	s->stopped = true;
	if (!s->engine.failed)
		stp_engine_fail(&s->engine, STP_ENGINE_EIO);
	writel(0, s->btif + MT6797_BTIF_IER);
	if (s->wmt_waiting) {
		s->wmt_waiting = false;
		complete(&s->wmt_done);
	}
	wake_up(&s->tx_wait);
	schedule_work(&s->stop_work);
}

static void mt6797_stp_stop_work(struct work_struct *work)
{
	struct mt6797_stp *s = container_of(work, struct mt6797_stp, stop_work);
	const struct mt6797_bt_ops *ops;
	unsigned long flags;
	void *context;

	spin_lock_irqsave(&s->lock, flags);
	ops = s->bt_ops;
	context = s->bt_context;
	spin_unlock_irqrestore(&s->lock, flags);
	pr_err("mt6797-consys: persistent STP link stopped (%d): rx=%u discarded=%u dup=%u tx=%u acks=%u wmt-discarded=%u\n",
	       s->engine.failed, s->engine.rx_frames, s->engine.rx_discarded,
	       s->engine.rx_duplicates, s->engine.tx_frames, s->engine.tx_acks,
	       s->wmt_discarded);
	if (ops)
		ops->failed(context);
}

static irqreturn_t mt6797_stp_irq(int irq, void *data)
{
	struct mt6797_stp *s = data;
	unsigned int iir, budget = 0;
	unsigned long flags;

	spin_lock_irqsave(&s->lock, flags);
	if (s->stopped) {
		writel(0, s->btif + MT6797_BTIF_IER);
		goto out;
	}
	iir = readl(s->btif + MT6797_BTIF_IIR);
	while ((iir & 0x44) && budget++ < MT6797_STP_RX_BUDGET) {
		if (stp_engine_rx(&s->engine, readb(s->btif), jiffies))
			break;
		iir = readl(s->btif + MT6797_BTIF_IIR);
	}
	mt6797_stp_pump(s);
	if (s->engine.failed)
		mt6797_stp_stop_locked(s);
	else if (s->engine.count < STP_ENGINE_QUEUE)
		wake_up(&s->tx_wait);
out:
	spin_unlock_irqrestore(&s->lock, flags);
	return IRQ_HANDLED;
}

static void mt6797_stp_tick(struct timer_list *t)
{
	struct mt6797_stp *s = from_timer(s, t, tick);
	unsigned long flags;

	spin_lock_irqsave(&s->lock, flags);
	if (!s->stopped) {
		if (stp_engine_tick(&s->engine, jiffies,
				    msecs_to_jiffies(MT6797_STP_ACK_TIMEOUT_MS)))
			mt6797_stp_stop_locked(s);
		else
			mod_timer(&s->tick, jiffies + msecs_to_jiffies(MT6797_STP_TICK_MS));
	}
	spin_unlock_irqrestore(&s->lock, flags);
}

/* IRQ context, lock held: accept the awaited event; drop anything else. */
static int mt6797_stp_wmt_rx(void *context, const unsigned char *payload,
			     unsigned int length)
{
	struct mt6797_stp *s = context;

	if (s->wmt_waiting && length == s->wmt_length &&
	    !memcmp(payload, s->wmt_expect, s->wmt_prefix)) {
		s->wmt_waiting = false;
		complete(&s->wmt_done);
		return 0;
	}
	s->wmt_discarded++;
	return 0;
}

/* IRQ context, lock held: refused while no Bluetooth client is attached. */
static int mt6797_stp_bt_rx(void *context, const unsigned char *payload,
			    unsigned int length)
{
	struct mt6797_stp *s = context;

	return s->bt_ops ? s->bt_ops->rx(s->bt_context, payload, length) : -1;
}

/* Process context, cmd_lock held. A timeout stops the link; no retry. */
static int mt6797_stp_wmt_cmd(struct mt6797_stp *s, const u8 *command, unsigned int length,
			      const u8 *expect, unsigned int prefix,
			      unsigned int expected_length)
{
	unsigned long flags;
	int ret;

	reinit_completion(&s->wmt_done);
	spin_lock_irqsave(&s->lock, flags);
	if (s->stopped) {
		ret = -EIO;
	} else {
		s->wmt_expect = expect;
		s->wmt_prefix = prefix;
		s->wmt_length = expected_length;
		s->wmt_waiting = true;
		ret = stp_engine_queue_msg(&s->engine, STP_FULL_TASK_WMT, command, length);
		if (ret)
			s->wmt_waiting = false;
		else
			mt6797_stp_pump(s);
	}
	spin_unlock_irqrestore(&s->lock, flags);
	if (ret)
		return ret;
	wait_for_completion_timeout(&s->wmt_done,
				    msecs_to_jiffies(MT6797_STP_WMT_TIMEOUT_MS));
	spin_lock_irqsave(&s->lock, flags);
	if (s->wmt_waiting) {
		s->wmt_waiting = false;
		stp_engine_fail(&s->engine, STP_ENGINE_ETIMEDOUT);
		mt6797_stp_stop_locked(s);
		ret = -ETIMEDOUT;
	} else if (s->stopped) {
		ret = -EIO;
	}
	spin_unlock_irqrestore(&s->lock, flags);
	return ret;
}

static bool mt6797_stp_has_room(struct mt6797_stp *s)
{
	unsigned long flags;
	bool room;

	spin_lock_irqsave(&s->lock, flags);
	room = s->stopped || s->engine.count < STP_ENGINE_QUEUE;
	spin_unlock_irqrestore(&s->lock, flags);
	return room;
}

/* After a successful negotiation: keep the BTIF IRQ for this power lifetime. */
static int mt6797_stp_start(struct device *dev, struct mt6797_consys *owner)
{
	struct mt6797_stp *s = &owner->stp;
	struct mt6797_wmt_negotiate *n = &owner->wmt_negotiate;
	unsigned long flags;
	int ret;

	spin_lock_init(&s->lock);
	mutex_init(&s->cmd_lock);
	init_waitqueue_head(&s->tx_wait);
	init_completion(&s->wmt_done);
	INIT_WORK(&s->stop_work, mt6797_stp_stop_work);
	timer_setup(&s->tick, mt6797_stp_tick, 0);
	s->btif = n->first.btif;
	s->irq = n->first.irq;
	stp_engine_adopt(&s->engine, &n->link.transport, jiffies);
	if (stp_engine_bind(&s->engine, STP_FULL_TASK_WMT, mt6797_stp_wmt_rx, s) ||
	    stp_engine_bind(&s->engine, STP_FULL_TASK_BT, mt6797_stp_bt_rx, s))
		return -EINVAL;
	writel(0, s->btif + MT6797_BTIF_IER);
	ret = request_irq(s->irq, mt6797_stp_irq, 0, "mt6797-stp", s);
	if (ret)
		return ret;
	s->running = true;
	spin_lock_irqsave(&s->lock, flags);
	writel(1, s->btif + MT6797_BTIF_IER);
	spin_unlock_irqrestore(&s->lock, flags);
	mod_timer(&s->tick, jiffies + msecs_to_jiffies(MT6797_STP_TICK_MS));
	s->bt_pdev = platform_device_register_data(dev, "btmt6797", PLATFORM_DEVID_NONE,
						   NULL, 0);
	if (IS_ERR(s->bt_pdev)) {
		dev_err(dev, "Bluetooth HCI device unavailable (%ld)\n",
			PTR_ERR(s->bt_pdev));
		s->bt_pdev = NULL;
	}
	dev_info(dev, "persistent STP link running: tx-seq=%u rx-seq=%u peer-ack=%u local-ack=%u\n",
		 s->engine.link.tx_next, s->engine.link.rx_next,
		 s->engine.link.peer_ack, s->engine.link.local_ack);
	return 0;
}

int mt6797_consys_bt_attach(const struct mt6797_bt_ops *ops, void *context)
{
	struct mt6797_stp *s = &mt6797_consys.stp;
	struct regulator *rail = mt6797_consys.vcn33_bt;
	unsigned long flags;
	int ret;

	if (!ops || !ops->rx || !ops->failed)
		return -EINVAL;
	if (!s->running || !rail)
		return -ENODEV;
	mutex_lock(&s->cmd_lock);
	if (s->bt_attached) {
		ret = -EBUSY;
		goto out;
	}
	ret = regulator_is_enabled(rail);
	if (ret < 0)
		goto out;
	/* nikel: fixed rails report always-on; balance the reference below. */
	ret = regulator_set_voltage(rail, 3300000, 3300000);
	if (!ret)
		ret = regulator_enable(rail);
	if (ret)
		goto out;
	spin_lock_irqsave(&s->lock, flags);
	s->bt_ops = ops;
	s->bt_context = context;
	spin_unlock_irqrestore(&s->lock, flags);
	ret = mt6797_stp_wmt_cmd(s, bt_h1_on, sizeof(bt_h1_on), bt_h1_func_event,
				 sizeof(bt_h1_func_event), sizeof(bt_h1_func_event));
	spin_lock_irqsave(&s->lock, flags);
	if (ret) {
		/* The rail stays on for the reviewed WMT close or recovery. */
		s->bt_ops = NULL;
		s->bt_context = NULL;
	} else {
		s->bt_attached = true;
	}
	spin_unlock_irqrestore(&s->lock, flags);
out:
	mutex_unlock(&s->cmd_lock);
	return ret;
}
EXPORT_SYMBOL_GPL(mt6797_consys_bt_attach);

void mt6797_consys_bt_detach(void)
{
	struct mt6797_stp *s = &mt6797_consys.stp;
	unsigned long flags;

	if (!s->running)
		return;
	mutex_lock(&s->cmd_lock);
	spin_lock_irqsave(&s->lock, flags);
	if (!s->bt_attached) {
		spin_unlock_irqrestore(&s->lock, flags);
		goto out;
	}
	/* The IRQ calls the client only under this lock, so none is in flight. */
	s->bt_attached = false;
	s->bt_ops = NULL;
	s->bt_context = NULL;
	spin_unlock_irqrestore(&s->lock, flags);
	/*
	 * A stop already in progress may have read the old client before the
	 * clear; wait for it so the client can be freed after detach returns.
	 * stop_work never takes cmd_lock.
	 */
	flush_work(&s->stop_work);
	if (!mt6797_stp_wmt_cmd(s, bt_h1_off, sizeof(bt_h1_off), bt_h1_func_event,
				sizeof(bt_h1_func_event), sizeof(bt_h1_func_event)))
		regulator_disable(mt6797_consys.vcn33_bt);
out:
	mutex_unlock(&s->cmd_lock);
}
EXPORT_SYMBOL_GPL(mt6797_consys_bt_detach);

/* Process context. Waits up to 1 s for queue room; never retries a frame. */
int mt6797_consys_bt_send(const u8 *h4, unsigned int length)
{
	struct mt6797_stp *s = &mt6797_consys.stp;
	long left = msecs_to_jiffies(MT6797_STP_SEND_WAIT_MS);
	unsigned long flags;
	int ret;

	if (!s->running)
		return -ENODEV;
	for (;;) {
		spin_lock_irqsave(&s->lock, flags);
		if (!s->bt_attached || s->stopped) {
			ret = -EIO;
		} else {
			ret = stp_engine_queue_msg(&s->engine, STP_FULL_TASK_BT, h4, length);
			if (!ret)
				mt6797_stp_pump(s);
		}
		spin_unlock_irqrestore(&s->lock, flags);
		if (ret != STP_ENGINE_ENOSPC)
			return ret;
		left = wait_event_timeout(s->tx_wait, mt6797_stp_has_room(s), left);
		if (!left)
			return -ETIMEDOUT;
	}
}
EXPORT_SYMBOL_GPL(mt6797_consys_bt_send);

static int mt6797_consys_wmt_exchange(struct device *dev,
				      struct mt6797_consys *owner)
{
	struct mt6797_wmt_negotiate *n = &owner->wmt_negotiate;
	int ret;

	ret = platform_get_irq(to_platform_device(dev), 0);
	if (ret < 0)
		return ret;
	owner->wmt_query.irq = ret;
	if (owner->wmt_identity_only)
		return mt6797_consys_wmt_versions(dev, owner);
	if (!owner->wmt_negotiate_only) {
		ret = mt6797_wmt_query_once(&owner->wmt_query);
		dev_info(dev,
			 "one-shot WMT default query: result=%d rx=%u irqs=%u clocks-held=%d\n",
			 ret, owner->wmt_query.rx_count,
			 owner->wmt_query.irq_count, owner->wmt_query.clocks_held);
		return ret;
	}
	n->first = owner->wmt_query;
	ret = mt6797_wmt_negotiate_once(n);
	dev_info(dev,
		 "one-shot WMT negotiation: result=%d phase=%u clocks-held=%d\n",
		 ret, (unsigned int)n->phase, n->first.clocks_held);
	dev_info(dev,
		 "WMT negotiation mandatory: default-rx=%u default-irqs=%u set-tx=%u set-rx=%u set-services=%u\n",
		 n->first.rx_count, n->first.irq_count,
		 n->set.tx_count, n->set.rx_count, n->set.services);
	dev_info(dev,
		 "WMT negotiation full: tx=%u rx=%u services=%u frames=%u tx-seq=%u rx-seq=%u peer-ack=%u local-ack=%u\n",
		 n->full.tx_count, n->full.rx_count, n->full.services, n->full.frames,
		 n->link.transport.tx_next, n->link.transport.rx_next,
		 n->link.transport.peer_ack, n->link.transport.local_ack);
	/* These bounded raw bytes belong to the private sealed session log.
	 * No extra hardware reads occur after the exchange has retired.
	 */
	print_hex_dump(KERN_INFO, "WMT negotiation default TX: ", DUMP_PREFIX_OFFSET,
		       16, 1, wmt_default_query,
		       n->first.tx_written ? sizeof(wmt_default_query) : 0, false);
	print_hex_dump(KERN_INFO, "WMT negotiation default RX: ", DUMP_PREFIX_OFFSET,
		       16, 1, n->first.received, n->first.rx_count, false);
	print_hex_dump(KERN_INFO, "WMT negotiation set TX: ", DUMP_PREFIX_OFFSET,
		       16, 1, n->set.command, n->set.tx_count, false);
	print_hex_dump(KERN_INFO, "WMT negotiation set RX: ", DUMP_PREFIX_OFFSET,
		       16, 1, n->set.received, n->set.rx_count, false);
	print_hex_dump(KERN_INFO, "WMT negotiation full TX: ", DUMP_PREFIX_OFFSET,
		       16, 1, n->full.command,
		       min_t(unsigned int, n->full.tx_count,
			     sizeof(wmt_stp_full_query) + 6), false);
	if (n->full.tx_count > sizeof(wmt_stp_full_query) + 6)
		print_hex_dump(KERN_INFO, "WMT negotiation full ACK TX: ",
			       DUMP_PREFIX_OFFSET, 16, 1, n->full.ack,
			       n->full.tx_count - (sizeof(wmt_stp_full_query) + 6),
			       false);
	print_hex_dump(KERN_INFO, "WMT negotiation full RX: ", DUMP_PREFIX_OFFSET,
		       16, 1, n->full.received, n->full.rx_count, false);
	if (!ret && owner->bt_h1_after_negotiate)
		ret = mt6797_consys_bt_h1(dev, owner);
	if (!ret && owner->common_init.enabled)
		ret = mt6797_consys_common_init(dev, owner);
	if (!ret && owner->bt_hci)
		ret = mt6797_stp_start(dev, owner);
	return ret;
}

static void mt6797_consys_probe_power_on(struct device *dev, struct mt6797_consys *owner,
					 bool chip_id_probe, bool reset_release_probe,
					 bool hif_probe, bool emi_set_probe,
					 bool emi_copy_probe,
					 bool firmware_start_probe)
{
	struct regmap *pmic;
	unsigned int vcn28;
	u32 sleep_mask, chip_id;
	int ret;

	ret = mtk_pm_domain_confirmed_off(owner->conn_domain);
	if (ret)
		goto held;
	pmic = regulator_get_regmap(owner->vcn28);
	if (IS_ERR(pmic)) {
		/* nikel: the VCN rails are fixed regulators here (no PMIC
		 * regmap); the rails are already on from the bootloader. */
		dev_warn(dev, "no PMIC regmap (%ld), skipping VCN28 checks\n",
			 PTR_ERR(pmic));
		pmic = NULL;
	}
	/* nikel: these are fixed regulators that report "always on" because
	 * they have no GPIO/enable op.  They are already up from the
	 * bootloader, so an enabled state is expected; keep the reference
	 * balanced by calling regulator_enable() below. */
	ret = regulator_is_enabled(owner->vcn18);
	if (ret < 0)
		goto held;
	ret = regulator_is_enabled(owner->vcn28);
	if (ret < 0)
		goto held;
	if (pmic) {
		ret = regmap_read(pmic, MT6351_LDO_VCN28_CON0, &vcn28);
		if (ret)
			goto held;
		if (vcn28 & (MT6351_VCN28_HW_CONTROL | MT6351_VCN28_ENABLE)) {
			ret = -EBUSY;
			goto held;
		}
		if ((vcn28 & MT6351_VCN28_CLOCK_SELECT) !=
		    MT6351_VCN28_CLOCK_EXPECTED) {
			ret = -EINVAL;
			goto held;
		}
	}
	ret = regulator_set_voltage(owner->vcn18, 1800000, 1800000);
	if (ret)
		goto held;
	ret = regulator_set_voltage(owner->vcn28, 2800000, 2800000);
	if (ret)
		goto held;

	ret = regulator_enable(owner->vcn18);
	if (ret)
		goto held;
	usleep_range(240, 300);
	if (pmic) {
		ret = regmap_update_bits(pmic, MT6351_LDO_VCN28_CON0,
					 MT6351_VCN28_HW_CONTROL,
					 MT6351_VCN28_HW_CONTROL);
		if (ret)
			goto held;
	}
	ret = regulator_enable(owner->vcn28);
	if (ret)
		goto held;
	if (pmic) {
		ret = regmap_read(pmic, MT6351_LDO_VCN28_CON0, &vcn28);
		if (ret)
			goto held;
		if ((vcn28 & (MT6351_VCN28_HW_CONTROL | MT6351_VCN28_ENABLE)) !=
		    (MT6351_VCN28_HW_CONTROL | MT6351_VCN28_ENABLE)) {
			ret = -EIO;
			goto held;
		}
	}

	sleep_mask = readl(owner->sleep_mask);
	writel(sleep_mask | MT6797_CONSYS_SLEEP_MASK, owner->sleep_mask);
	if (!(readl(owner->sleep_mask) & MT6797_CONSYS_SLEEP_MASK)) {
		ret = -EIO;
		goto held;
	}
	ret = reset_control_assert(owner->conmcu_reset);
	if (ret)
		goto held;
	ret = reset_control_status(owner->conmcu_reset);
	if (ret != 1) {
		ret = ret < 0 ? ret : -EIO;
		goto held;
	}
	ret = mtk_pm_domain_confirmed_off(owner->conn_domain);
	if (ret)
		goto held;

	pm_runtime_enable(dev);
	ret = pm_runtime_resume_and_get(dev);
	/* This diagnostic admits exactly one request, including on failure. */
	pm_runtime_disable(dev);
	if (ret)
		goto held;
	ret = mtk_pm_domain_confirmed_on(owner->conn_domain);
	if (ret)
		goto held;

	dev_info(dev, "one-shot CONN power probe: domain confirmed ON, reset held\n");
	if (chip_id_probe) {
		udelay(30);
		ret = mtk_pm_domain_confirmed_on(owner->conn_domain);
		if (ret) {
			dev_err(dev, "one-shot CONN chip ID skipped: domain status %d\n", ret);
			return;
		}
		ret = reset_control_status(owner->conmcu_reset);
		if (ret != 1) {
			dev_err(dev, "one-shot CONN chip ID skipped: reset status %d\n", ret);
			return;
		}
		chip_id = readl(owner->chip_id);
		dev_info(dev, "one-shot CONN chip ID: 0x%08x, reset held\n", chip_id);
		if (chip_id != 0x0279) {
			msleep(20);
			ret = mtk_pm_domain_confirmed_on(owner->conn_domain);
			if (ret) {
				dev_err(dev,
					"one-shot CONN chip ID skipped: "
					"delayed domain status %d\n", ret);
				return;
			}
			ret = reset_control_status(owner->conmcu_reset);
			if (ret != 1) {
				dev_err(dev,
					"one-shot CONN chip ID skipped: "
					"delayed reset status %d\n", ret);
				return;
			}
			chip_id = readl(owner->chip_id);
			dev_info(dev,
				 "one-shot CONN chip ID after 20 ms: 0x%08x, reset held\n",
				 chip_id);
		}
		if (chip_id != 0x0279) {
			msleep(20);
			ret = mtk_pm_domain_confirmed_on(owner->conn_domain);
			if (ret) {
				dev_err(dev,
					"one-shot CONN chip ID skipped: "
					"final domain status %d\n", ret);
				return;
			}
			ret = reset_control_status(owner->conmcu_reset);
			if (ret != 1) {
				dev_err(dev,
					"one-shot CONN chip ID skipped: "
					"final reset status %d\n", ret);
				return;
			}
			chip_id = readl(owner->chip_id);
			dev_info(dev,
				 "one-shot CONN chip ID after 40 ms: 0x%08x, reset held\n",
				 chip_id);
		}
		if (chip_id == 0x0279) {
			bool emi_clear = mt6797_consys_probe_powered_emi(dev, owner);

			if (reset_release_probe && emi_clear) {
				bool released;

				released = mt6797_consys_probe_reset_release(dev, owner);
				if (released && owner->wmt_query_only) {
					owner->wmt_query_result =
						mt6797_consys_wmt_exchange(dev, owner);
					/* Only completed common init continues to WLAN. */
					if (owner->wmt_query_result ||
					    !owner->common_init.enabled)
						return;
					dev_info(dev, "WMT common init complete; continuing to WLAN HIF\n");
				}
				if (hif_probe && released &&
				    mt6797_consys_probe_hif(dev, owner) &&
				    emi_set_probe)
					mt6797_consys_probe_emi_set(dev, owner,
								     emi_copy_probe,
								     firmware_start_probe);
			}
			else if (reset_release_probe)
				dev_err(dev, "one-shot CONN MCU reset release skipped: EMI gate\n");
		}
	}
	return;

held:
	dev_err(dev, "one-shot CONN power probe stopped (%d); state retained\n", ret);
}

/* One root request after the caller preserved and prepared the WMT window. */
static ssize_t firmware_start_after_wmt_store(struct device *dev,
					      struct device_attribute *attr,
					      const char *buf, size_t count)
{
	struct mt6797_consys *owner = dev_get_drvdata(dev);
	bool start;
	int ret;

	if (count != 2 || memcmp(buf, "1\n", 2))
		return -EINVAL;
	mutex_lock(&mt6797_consys_lock);
	if (owner != &mt6797_consys || !owner->bound ||
	    !owner->deferred_start_armed || !owner->wmt_init_complete ||
	    owner->deferred_start_attempted) {
		ret = -ENODEV;
		goto out;
	}
	ret = mtk_pm_domain_confirmed_off(owner->conn_domain);
	if (ret)
		goto out;
	if (mt6797_consys_read_emi(MT6797_EMI_REGION19_RANGE) !=
	    (((u32)((owner->reservation.start + SZ_512K) >> 16) << 16) |
	     (u32)((owner->reservation.start + SZ_1M - 1) >> 16)) ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION19_POLICY) !=
						MT6797_EMI_COPY_POLICY ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION1_RANGE) != 0x44604460 ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION18_RANGE) ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION18_POLICY) ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION23_RANGE) ||
	    mt6797_consys_read_emi(MT6797_EMI_REGION23_POLICY) ||
	    readl(owner->remap) !=
		(MT6797_REMAP_OFF_VALUE |
		 ((u32)owner->reservation.start >> 20) | BIT(12))) {
		ret = -EBUSY;
		goto out;
	}
	owner->deferred_start_attempted = true;
	dev_info(dev, "one-shot CONSYS after WMT: prepower admission passed\n");
	owner->wmt_query_result = -ENODEV;
	start = !owner->wmt_query_only || owner->common_init.enabled;
	mt6797_consys_probe_power_on(dev, owner, true, true, start, start, start, start);
	ret = owner->wmt_query_only ? owner->wmt_query_result : 0;
out:
	mutex_unlock(&mt6797_consys_lock);
	return ret ?: count;
}

static DEVICE_ATTR_WO(firmware_start_after_wmt);
static ssize_t wmt_default_query_store(struct device *dev,
				       struct device_attribute *attr,
				       const char *buf, size_t count)
{
	return firmware_start_after_wmt_store(dev, attr, buf, count);
}

static DEVICE_ATTR_WO(wmt_default_query);

static ssize_t wmt_versions_store(struct device *dev,
				  struct device_attribute *attr,
				  const char *buf, size_t count)
{
	return firmware_start_after_wmt_store(dev, attr, buf, count);
}

static DEVICE_ATTR_WO(wmt_versions);

static ssize_t wmt_negotiate_store(struct device *dev,
				   struct device_attribute *attr,
				   const char *buf, size_t count)
{
	return firmware_start_after_wmt_store(dev, attr, buf, count);
}

static DEVICE_ATTR_WO(wmt_negotiate);

static int mt6797_consys_probe(struct platform_device *pdev)
{
	struct resource *remap_resource, *sleep_resource, *chip_resource, *acr_resource;
	struct resource *hif_resource;
	struct resource *selector_resource, *afe_resource;
	struct regulator *vcn18, *vcn28, *vcn33_wifi, *vcn33_bt = NULL;
	struct reset_control *conmcu_reset;
	struct generic_pm_domain *conn_domain;
	void __iomem *remap;
	void __iomem *sleep_mask = NULL, *chip_id = NULL, *mcu_acr = NULL;
	void __iomem *hif = NULL, *emi_selector = NULL, *afe = NULL;
	bool power_probe, chip_id_probe, reset_release_probe, hif_probe;
	bool emi_set_probe, emi_copy_probe, firmware_start_probe;
	bool region19_observe, deferred_start, wmt_query, wmt_negotiate, wmt_identity;
	bool bt_h1, common_init, bt_hci;
	u32 antenna_mode = 0;
	struct resource reservation = {};
	int ret;

	mutex_lock(&mt6797_consys_lock);
	power_probe = of_property_read_bool(pdev->dev.of_node,
					    "mediatek,one-shot-power-probe");
	chip_id_probe = of_property_read_bool(pdev->dev.of_node,
					      "mediatek,one-shot-chip-id-probe");
	reset_release_probe = of_property_read_bool(pdev->dev.of_node,
					      "mediatek,one-shot-reset-release-probe");
	hif_probe = of_property_read_bool(pdev->dev.of_node,
					  "mediatek,one-shot-hif-probe");
	emi_set_probe = of_property_read_bool(pdev->dev.of_node,
					      "mediatek,one-shot-emi-set-probe");
	emi_copy_probe = of_property_read_bool(pdev->dev.of_node,
					       "mediatek,one-shot-emi-copy-probe");
	firmware_start_probe = of_property_read_bool(pdev->dev.of_node,
						   "mediatek,one-shot-firmware-start-probe");
	region19_observe = of_property_read_bool(pdev->dev.of_node,
						 "mediatek,one-shot-region19-observe");
	deferred_start = of_property_read_bool(pdev->dev.of_node,
						"mediatek,deferred-wmt-firmware-start");
	wmt_query = of_property_read_bool(pdev->dev.of_node,
					  "mediatek,one-shot-wmt-default-query");
	wmt_negotiate = of_property_read_bool(pdev->dev.of_node,
					      "mediatek,one-shot-wmt-negotiate");
	wmt_identity = of_property_read_bool(pdev->dev.of_node,
					     "mediatek,one-shot-wmt-identity-capture");
	bt_h1 = of_property_read_bool(pdev->dev.of_node,
				      "mediatek,one-shot-bt-reset");
	common_init = of_property_read_bool(pdev->dev.of_node,
					    "mediatek,one-shot-wmt-common-init");
	bt_hci = of_property_read_bool(pdev->dev.of_node, "mediatek,bt-hci");
	if ((bt_h1 || common_init || bt_hci) && !wmt_negotiate) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (bt_hci && (bt_h1 || common_init)) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (bt_h1 && common_init) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if ((wmt_query && wmt_negotiate) ||
	    (wmt_identity && (wmt_query || wmt_negotiate))) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	wmt_query |= wmt_negotiate | wmt_identity;
	/* nikel: allow the one-shot negotiation without the deferred WLAN
	 * start; Bluetooth-only bring-up does not need the Wi-Fi firmware. */
	if (region19_observe && power_probe && !deferred_start) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (deferred_start && (!region19_observe || !power_probe ||
			       !firmware_start_probe)) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (chip_id_probe && !power_probe) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (reset_release_probe && !chip_id_probe) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (hif_probe && !reset_release_probe) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (emi_set_probe && !hif_probe) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (emi_copy_probe && !emi_set_probe) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (firmware_start_probe &&
	    (!emi_copy_probe || !IS_ENABLED(CONFIG_MT6797_HIF_CORE))) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (mt6797_consys.bound) {
		ret = -EBUSY;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	ret = mt6797_consys_resolve(pdev->dev.of_node, &reservation);
	if (ret)
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	ret = mt6797_consys_boot_reserved(&reservation);
	if (ret)
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	ret = mt6797_consys_check_supplies(pdev->dev.of_node);
	if (ret)
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	vcn18 = devm_regulator_get_optional(&pdev->dev, "vcn18");
	if (IS_ERR(vcn18)) {
		ret = dev_err_probe(&pdev->dev, PTR_ERR(vcn18),
				    "failed to get VCN18 supply\n");
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	vcn28 = devm_regulator_get_optional(&pdev->dev, "vcn28");
	if (IS_ERR(vcn28)) {
		ret = dev_err_probe(&pdev->dev, PTR_ERR(vcn28),
				    "failed to get VCN28 supply\n");
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	vcn33_wifi = devm_regulator_get_optional(&pdev->dev, "vcn33-wifi");
	if (IS_ERR(vcn33_wifi)) {
		ret = dev_err_probe(&pdev->dev, PTR_ERR(vcn33_wifi),
				    "failed to get VCN33 Wi-Fi supply\n");
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (common_init &&
	    (of_property_read_u32(pdev->dev.of_node, "mediatek,coex-antenna-mode",
				  &antenna_mode) || antenna_mode > 255)) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (bt_h1 || common_init || bt_hci) {
		vcn33_bt = devm_regulator_get(&pdev->dev, "vcn33-bt");
		if (IS_ERR(vcn33_bt)) {
			ret = dev_err_probe(&pdev->dev, PTR_ERR(vcn33_bt),
					    "failed to get VCN33 BT supply\n");
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
	}
	conmcu_reset = devm_reset_control_get_exclusive(&pdev->dev, "con-mcu");
	if (IS_ERR(conmcu_reset)) {
		ret = dev_err_probe(&pdev->dev, PTR_ERR(conmcu_reset),
				    "failed to get CONMCU reset\n");
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	remap_resource = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	if (!remap_resource ||
	    remap_resource->start != MT6797_CONSYS_REMAP_REG ||
	    resource_size(remap_resource) != sizeof(u32)) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	remap = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(remap)) {
		ret = PTR_ERR(remap);
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	sleep_resource = platform_get_resource(pdev, IORESOURCE_MEM, 1);
	if (power_probe) {
		if (!sleep_resource ||
		    (!chip_id_probe && platform_get_resource(pdev, IORESOURCE_MEM, 2)) ||
		    sleep_resource->start != MT6797_CONSYS_SLEEP_MASK_REG ||
		    resource_size(sleep_resource) != sizeof(u32)) {
			ret = -EINVAL;
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
		ret = mt6797_consys_check_vcn28_source(pdev->dev.of_node);
		if (ret)
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		sleep_mask = devm_platform_ioremap_resource(pdev, 1);
		if (IS_ERR(sleep_mask)) {
			ret = PTR_ERR(sleep_mask);
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
	} else if (sleep_resource) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (chip_id_probe) {
		chip_resource = platform_get_resource(pdev, IORESOURCE_MEM, 2);
		if (!chip_resource ||
		    (!reset_release_probe &&
		     platform_get_resource(pdev, IORESOURCE_MEM, 3)) ||
		    chip_resource->start != MT6797_CONSYS_CHIP_ID_REG ||
		    resource_size(chip_resource) != sizeof(u32)) {
			ret = -EINVAL;
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
		chip_id = devm_platform_ioremap_resource(pdev, 2);
		if (IS_ERR(chip_id)) {
			ret = PTR_ERR(chip_id);
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
	}
	if (reset_release_probe) {
		acr_resource = platform_get_resource(pdev, IORESOURCE_MEM, 3);
		/* nikel: keep the Wi-Fi register windows in the BT-only node so
		 * the later BTIF indices stay stable; they are simply not mapped
		 * unless the corresponding one-shot Wi-Fi probe is enabled. */
		if (!acr_resource ||
		    acr_resource->start != MT6797_CONSYS_MCU_ACR_REG ||
		    resource_size(acr_resource) != sizeof(u32)) {
			ret = -EINVAL;
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
		mcu_acr = devm_platform_ioremap_resource(pdev, 3);
		if (IS_ERR(mcu_acr)) {
			ret = PTR_ERR(mcu_acr);
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
	}
	if (hif_probe) {
		hif_resource = platform_get_resource(pdev, IORESOURCE_MEM, 4);
		if (!hif_resource ||
		    (!emi_set_probe &&
		     platform_get_resource(pdev, IORESOURCE_MEM, 5)) ||
		    hif_resource->start != MT6797_CONSYS_HIF_REG ||
		    resource_size(hif_resource) != MT6797_CONSYS_HIF_SIZE) {
			ret = -EINVAL;
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
		hif = devm_platform_ioremap_resource(pdev, 4);
		if (IS_ERR(hif)) {
			ret = PTR_ERR(hif);
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
	}
	if (emi_set_probe) {
		selector_resource = platform_get_resource(pdev, IORESOURCE_MEM, 5);
		if (!selector_resource ||
		    (!wmt_query && platform_get_resource(pdev, IORESOURCE_MEM, 6)) ||
		    selector_resource->start != MT6797_CONSYS_EMI_SELECTOR_REG ||
		    resource_size(selector_resource) != sizeof(u32)) {
			ret = -EINVAL;
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
		emi_selector = devm_platform_ioremap_resource(pdev, 5);
		if (IS_ERR(emi_selector)) {
			ret = PTR_ERR(emi_selector);
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
	}
	afe_resource = platform_get_resource(pdev, IORESOURCE_MEM, 9);
	/* Common init owns the AFE stage unconditionally. */
	if (common_init && !afe_resource) {
		ret = -EINVAL;
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (afe_resource) {
		if (!wmt_query || !afe_resource->name ||
		    strcmp(afe_resource->name, "afe") ||
		    afe_resource->start != MT6797_CONSYS_AFE_REG ||
		    resource_size(afe_resource) != MT6797_CONSYS_AFE_SIZE) {
			ret = -EINVAL;
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
		afe = devm_platform_ioremap_resource(pdev, 9);
		if (IS_ERR(afe)) {
			ret = PTR_ERR(afe);
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
	}
	ret = mt6797_consys_attach_off_domain(&pdev->dev, &conn_domain);
	if (ret)
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	mt6797_consys.reservation = reservation;
	mt6797_consys.remap = remap;
	mt6797_consys.sleep_mask = sleep_mask;
	mt6797_consys.chip_id = chip_id;
	mt6797_consys.mcu_acr = mcu_acr;
	mt6797_consys.hif = hif;
	mt6797_consys.emi_selector = emi_selector;
	if (power_probe) {
		struct resource *spm_resource, *infra_resource;

		spm_resource = platform_get_resource(pdev, IORESOURCE_MEM, 10);
		infra_resource = platform_get_resource(pdev, IORESOURCE_MEM, 11);
		if (!spm_resource || !infra_resource ||
		    spm_resource->start != 0x10006000 ||
		    resource_size(spm_resource) != 0x1000 ||
		    infra_resource->start != 0x10001000 ||
		    resource_size(infra_resource) != 0x1000) {
			ret = -EINVAL;
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
		nikel_conn_spm = devm_platform_ioremap_resource(pdev, 10);
		if (IS_ERR(nikel_conn_spm)) {
			ret = PTR_ERR(nikel_conn_spm);
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
		/* infracfg is owned by its syscon; map the same window for the
		 * bus-protect registers without claiming the resource again. */
		nikel_conn_infra = devm_ioremap(&pdev->dev, infra_resource->start,
						resource_size(infra_resource));
		if (!nikel_conn_infra || IS_ERR(nikel_conn_infra)) {
			ret = nikel_conn_infra ? PTR_ERR(nikel_conn_infra) : -ENOMEM;
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
	}
	if (wmt_query) {
		static const resource_size_t bases[] = {
			0x1100c000, 0x11000a00, 0x11000a80
		};
		struct of_phandle_args irq_spec;
		void __iomem *mapped[3];
		unsigned int i;

		if (platform_get_resource(pdev, IORESOURCE_MEM, 12) ||
		    platform_irq_count(pdev) != 1) {
			ret = -EINVAL;
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
		ret = of_irq_parse_one(pdev->dev.of_node, 0, &irq_spec);
		if (ret)
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		ret = irq_spec.args_count == 3 && irq_spec.args[0] == 0 &&
		      irq_spec.args[1] == 130 && irq_spec.args[2] == IRQ_TYPE_LEVEL_LOW &&
		      of_device_is_compatible(irq_spec.np,
					      "mediatek,mt6797-sysirq") ? 0 : -EINVAL;
		of_node_put(irq_spec.np);
		if (ret)
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		for (i = 0; i < ARRAY_SIZE(bases); i++) {
			struct resource *resource;

			resource = platform_get_resource(pdev, IORESOURCE_MEM, i + 6);
			if (!resource || resource->start != bases[i] ||
			    resource_size(resource) != (i ? 0x80 : 0x1000)) {
				ret = -EINVAL;
				{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
			}
			mapped[i] = devm_platform_ioremap_resource(pdev, i + 6);
			if (IS_ERR(mapped[i])) {
				ret = PTR_ERR(mapped[i]);
				{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
			}
		}
		mt6797_consys.wmt_query.btif_clk = devm_clk_get(&pdev->dev, "btif");
		if (IS_ERR(mt6797_consys.wmt_query.btif_clk)) {
			ret = PTR_ERR(mt6797_consys.wmt_query.btif_clk);
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
		mt6797_consys.wmt_query.dma_clk = devm_clk_get(&pdev->dev, "ap-dma");
		if (IS_ERR(mt6797_consys.wmt_query.dma_clk)) {
			ret = PTR_ERR(mt6797_consys.wmt_query.dma_clk);
			{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
		}
		mt6797_consys.wmt_query.btif = mapped[0];
		mt6797_consys.wmt_query.dma_tx = mapped[1];
		mt6797_consys.wmt_query.dma_rx = mapped[2];
	}
	mt6797_consys.afe = afe;
	mt6797_consys.wmt_query_only = wmt_query;
	mt6797_consys.wmt_negotiate_only = wmt_negotiate;
	mt6797_consys.wmt_identity_only = wmt_identity;
	mt6797_consys.vcn18 = vcn18;
	mt6797_consys.vcn28 = vcn28;
	mt6797_consys.vcn33_wifi = vcn33_wifi;
	mt6797_consys.vcn33_bt = vcn33_bt;
	mt6797_consys.bt_h1_after_negotiate = bt_h1;
	mt6797_consys.common_init.enabled = common_init;
	mt6797_consys.bt_hci = bt_hci;
	mt6797_consys.common_init.antenna_mode = antenna_mode;
	mt6797_consys.conmcu_reset = conmcu_reset;
	mt6797_consys.conn_domain = conn_domain;
	mt6797_consys.bound = true;
	mt6797_consys.deferred_start_armed = deferred_start;
	platform_set_drvdata(pdev, &mt6797_consys);
	ret = devm_of_platform_populate(&pdev->dev);
	if (ret) {
		platform_set_drvdata(pdev, NULL);
		memset(&mt6797_consys, 0, sizeof(mt6797_consys));
		pm_genpd_remove_device(&pdev->dev);
		{ pr_err("nikel-consys: fail %d ret %d\n", __LINE__, ret); goto out_unlock; }
	}
	if (region19_observe) {
		int observed = mt6797_consys_observe_region19(&pdev->dev,
							&mt6797_consys);

		if (!observed)
			observed = device_create_bin_file(&pdev->dev,
							  &bin_attr_region19_snapshot);
		if (!observed) {
			observed = device_create_file(&pdev->dev,
						      &dev_attr_region19_prepare);
			if (observed)
				device_remove_bin_file(&pdev->dev,
						       &bin_attr_region19_snapshot);
		}
		if (observed) {
			if (mt6797_consys.region19_window) {
				iounmap(mt6797_consys.region19_window);
				mt6797_consys.region19_window = NULL;
			}
			dev_err(&pdev->dev,
				"one-shot region 19 private export failed (%d)\n", observed);
		}
	}
	if (deferred_start && mt6797_consys.region19_window) {
		ret = device_create_file(&pdev->dev,
					 wmt_identity ? &dev_attr_wmt_versions :
				 wmt_negotiate ? &dev_attr_wmt_negotiate :
					 wmt_query ? &dev_attr_wmt_default_query :
					 &dev_attr_firmware_start_after_wmt);
		if (ret)
			dev_err(&pdev->dev,
				"one-shot WMT firmware trigger unavailable (%d)\n", ret);
		ret = 0;
	}
	dev_info(&pdev->dev,
		 "bound boot CONSYS reserve, remap, VCN, CONMCU reset and checked-OFF CONN domain; populated passive children\n");
	if (power_probe && !deferred_start)
		mt6797_consys_probe_power_on(&pdev->dev, &mt6797_consys,
					    chip_id_probe, reset_release_probe,
					    hif_probe, emi_set_probe,
					    emi_copy_probe, firmware_start_probe);
out_unlock:
	mutex_unlock(&mt6797_consys_lock);
	return ret;
}

static const struct of_device_id mt6797_consys_of_match[] = {
	{ .compatible = "mediatek,mt6797-consys" },
	{}
};

static struct platform_driver mt6797_consys_driver = {
	.probe = mt6797_consys_probe,
	.driver = {
		.name = "mt6797-consys",
		.of_match_table = mt6797_consys_of_match,
		.suppress_bind_attrs = true,
	},
};
builtin_platform_driver(mt6797_consys_driver);
