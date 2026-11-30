// SPDX-License-Identifier: GPL-2.0
/*
 * nikel WMT platform layer for the MT6797 connectivity combo.
 *
 * Replaces the vendor platform/alps files: CONNSYS power is already handled
 * by nikel_consys.ko, so this file provides the EMI control window, the
 * BGF interrupt, the callback registration and the small stubs the WMT/STP
 * core expects.
 */
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_irq.h>
#include <linux/of_reserved_mem.h>
#include <linux/io.h>
#include <linux/interrupt.h>
#include <linux/delay.h>
#include "wmt_plat.h"
#include "wmt_lib.h"
#include "stp_exp.h"
#include "wmt_dev.h"
#include <mtk_wcn_cmb_stub.h>
#include "wmt_exp.h"
#include "mtk_wcn_consys_hw.h"

#define NIKEL_EMI_CTRL_OFF	(SZ_1M / 2)
#define NIKEL_EMI_CTRL_SIZE	(343 * 1024)

static void __iomem *emi_virt;
static phys_addr_t emi_phys;
static int bgf_irq = -1;
static irq_cb bgf_cb;
static device_audio_if_cb aif_cb;
static func_ctrl_cb func_cb;
static thermal_query_ctrl_cb thermal_cb;
static deep_idle_ctrl_cb dpidle_cb;

static const EMI_CTRL_STATE_OFFSET nikel_ecso = {
	.emi_apmem_ctrl_state = EXP_APMEM_CTRL_STATE,
	.emi_apmem_ctrl_host_sync_state = EXP_APMEM_CTRL_HOST_SYNC_STATE,
	.emi_apmem_ctrl_host_sync_num = EXP_APMEM_CTRL_HOST_SYNC_NUM,
	.emi_apmem_ctrl_chip_sync_state = EXP_APMEM_CTRL_CHIP_SYNC_STATE,
	.emi_apmem_ctrl_chip_sync_num = EXP_APMEM_CTRL_CHIP_SYNC_NUM,
	.emi_apmem_ctrl_chip_sync_addr = EXP_APMEM_CTRL_CHIP_SYNC_ADDR,
	.emi_apmem_ctrl_chip_sync_len = EXP_APMEM_CTRL_CHIP_SYNC_LEN,
	.emi_apmem_ctrl_chip_print_buff_start = EXP_APMEM_CTRL_CHIP_PRINT_BUFF_START,
	.emi_apmem_ctrl_chip_print_buff_len = EXP_APMEM_CTRL_CHIP_PRINT_BUFF_LEN,
	.emi_apmem_ctrl_chip_print_buff_idx = EXP_APMEM_CTRL_CHIP_PRINT_BUFF_IDX,
	.emi_apmem_ctrl_chip_int_status = EXP_APMEM_CTRL_CHIP_INT_STATUS,
	.emi_apmem_ctrl_chip_paded_dump_end = EXP_APMEM_CTRL_CHIP_PAGED_DUMP_END,
	.emi_apmem_ctrl_host_outband_assert_w1 = EXP_APMEM_CTRL_HOST_OUTBAND_ASSERT_W1,
	.emi_apmem_ctrl_chip_page_dump_num = EXP_APMEM_CTRL_CHIP_PAGE_DUMP_NUM,
};

static CONSYS_EMI_ADDR_INFO nikel_emi_info = {
	.emi_phy_addr = 0,
	.paged_trace_off = 0x400,
	.paged_dump_off = 0x8400,
	.full_dump_off = 0x10400,
	.p_ecso = (P_EMI_CTRL_STATE_OFFSET)&nikel_ecso,
};

static irqreturn_t nikel_bgf_isr(int irq, void *arg)
{
	disable_irq_nosync(irq);
	if (bgf_cb)
		bgf_cb();
	return IRQ_HANDLED;
}

static int nikel_emi_map(void)
{
	struct device_node *np;
	struct reserved_mem *rmem;

	if (emi_virt)
		return 0;
	np = of_find_compatible_node(NULL, NULL, "mediatek,consys-reserve-memory");
	if (!np)
		return -ENODEV;
	rmem = of_reserved_mem_lookup(np);
	of_node_put(np);
	if (!rmem || rmem->size < NIKEL_EMI_CTRL_OFF + NIKEL_EMI_CTRL_SIZE)
		return -ENODEV;
	emi_phys = rmem->base + NIKEL_EMI_CTRL_OFF;
	emi_virt = ioremap(emi_phys, NIKEL_EMI_CTRL_SIZE);
	if (!emi_virt)
		return -ENOMEM;
	nikel_emi_info.emi_phy_addr = (UINT32)emi_phys;
	return 0;
}

INT32 wmt_plat_init(UINT32 co_clock_type)
{
	int ret = nikel_emi_map();

	if (ret)
		pr_err("nikel-wmt: EMI mapping failed: %d\n", ret);

	/* BT is the first function we bring up: default the host interface to
	 * BTIF (normally configured by the vendor BT userspace via ioctl). */
	wmt_lib_set_hif(STP_BTIF_FULL);
	return 0;
}
EXPORT_SYMBOL(wmt_plat_init);

INT32 wmt_plat_deinit(VOID)
{
	if (bgf_irq >= 0) {
		free_irq(bgf_irq, NULL);
		bgf_irq = -1;
	}
	if (emi_virt) {
		iounmap(emi_virt);
		emi_virt = NULL;
	}
	return 0;
}
EXPORT_SYMBOL(wmt_plat_deinit);

INT32 wmt_plat_pwr_ctrl(ENUM_FUNC_STATE state)
{
	return 0;	/* CONNSYS is powered by nikel_consys.ko */
}
EXPORT_SYMBOL(wmt_plat_pwr_ctrl);

INT32 wmt_plat_gpio_ctrl(ENUM_PIN_ID id, ENUM_PIN_STATE state)
{
	return 0;
}
EXPORT_SYMBOL(wmt_plat_gpio_ctrl);

INT32 wmt_plat_eirq_ctrl(ENUM_PIN_ID id, ENUM_PIN_STATE state)
{
	struct device_node *np;
	int irq, ret;
	u32 info[3];

	if (id != PIN_BGF_EINT) {
		if (state == PIN_STA_EINT_EN && bgf_irq >= 0)
			enable_irq(bgf_irq);
		else if (state == PIN_STA_EINT_DIS && bgf_irq >= 0)
			disable_irq_nosync(bgf_irq);
		return 0;
	}

	switch (state) {
	case PIN_STA_INIT:
		np = of_find_compatible_node(NULL, NULL, "mediatek,mt6797-consys");
		if (!np)
			return -ENODEV;
		irq = irq_of_parse_and_map(np, 0);
		if (of_property_read_u32_array(np, "interrupts", info, 3))
			info[2] = IRQF_TRIGGER_NONE;
		of_node_put(np);
		if (!irq)
			return -ENODEV;
		ret = request_irq(irq, nikel_bgf_isr, info[2],
				  "nikel_bgf", NULL);
		if (ret)
			return ret;
		bgf_irq = irq;
		break;
	case PIN_STA_DEINIT:
		if (bgf_irq >= 0) {
			free_irq(bgf_irq, NULL);
			bgf_irq = -1;
		}
		break;
	case PIN_STA_EINT_EN:
		if (bgf_irq >= 0)
			enable_irq(bgf_irq);
		break;
	case PIN_STA_EINT_DIS:
		if (bgf_irq >= 0)
			disable_irq_nosync(bgf_irq);
		break;
	default:
		break;
	}
	return 0;
}
EXPORT_SYMBOL(wmt_plat_eirq_ctrl);

INT32 wmt_plat_wake_lock_ctrl(ENUM_WL_OP opId)
{
	return 0;
}
EXPORT_SYMBOL(wmt_plat_wake_lock_ctrl);

INT32 wmt_plat_audio_ctrl(CMB_STUB_AIF_X state, CMB_STUB_AIF_CTRL ctrl)
{
	return 0;
}
EXPORT_SYMBOL(wmt_plat_audio_ctrl);

VOID wmt_plat_irq_cb_reg(irq_cb bgf_irq_cb) { bgf_cb = bgf_irq_cb; }
EXPORT_SYMBOL(wmt_plat_irq_cb_reg);
VOID wmt_plat_aif_cb_reg(device_audio_if_cb cb) { aif_cb = cb; }
EXPORT_SYMBOL(wmt_plat_aif_cb_reg);
VOID wmt_plat_func_ctrl_cb_reg(func_ctrl_cb cb) { func_cb = cb; }
EXPORT_SYMBOL(wmt_plat_func_ctrl_cb_reg);
VOID wmt_plat_thermal_ctrl_cb_reg(thermal_query_ctrl_cb cb) { thermal_cb = cb; }
EXPORT_SYMBOL(wmt_plat_thermal_ctrl_cb_reg);
VOID wmt_plat_deep_idle_ctrl_cb_reg(deep_idle_ctrl_cb cb) { dpidle_cb = cb; }
EXPORT_SYMBOL(wmt_plat_deep_idle_ctrl_cb_reg);

INT32 wmt_plat_soc_paldo_ctrl(ENUM_PALDO_TYPE ePt, ENUM_PALDO_OP ePo)
{
	return 0;
}
EXPORT_SYMBOL(wmt_plat_soc_paldo_ctrl);

UINT8 *wmt_plat_get_emi_virt_add(UINT32 offset)
{
	if (!emi_virt || offset >= NIKEL_EMI_CTRL_SIZE)
		return NULL;
	return (UINT8 *)emi_virt + offset;
}
EXPORT_SYMBOL(wmt_plat_get_emi_virt_add);

P_CONSYS_EMI_ADDR_INFO wmt_plat_get_emi_phy_add(VOID)
{
	return &nikel_emi_info;
}
EXPORT_SYMBOL(wmt_plat_get_emi_phy_add);

UINT32 wmt_plat_get_soc_chipid(VOID)
{
	return 0x6797;
}
EXPORT_SYMBOL(wmt_plat_get_soc_chipid);

INT32 wmt_plat_update_host_sync_num(VOID)
{
	void __iomem *p = wmt_plat_get_emi_virt_add(EXP_APMEM_CTRL_HOST_SYNC_NUM);
	u32 v;

	if (!p)
		return -1;
	v = readl(p);
	writel(v + 1, p);
	return 0;
}
EXPORT_SYMBOL(wmt_plat_update_host_sync_num);

INT32 wmt_plat_get_dump_info(UINT32 offset) { return 0; }
EXPORT_SYMBOL(wmt_plat_get_dump_info);
INT32 wmt_plat_set_host_dump_state(ENUM_HOST_DUMP_STATE state) { return 0; }
EXPORT_SYMBOL(wmt_plat_set_host_dump_state);
UINT32 wmt_plat_force_trigger_assert(ENUM_FORCE_TRG_ASSERT_T type) { return 0; }
EXPORT_SYMBOL(wmt_plat_force_trigger_assert);
UINT32 wmt_plat_read_cpupcr(VOID) { return 0; }
EXPORT_SYMBOL(wmt_plat_read_cpupcr);
UINT32 wmt_plat_read_dmaregs(UINT32 x) { return 0; }
EXPORT_SYMBOL(wmt_plat_read_dmaregs);
INT32 wmt_plat_set_dbg_mode(UINT32 flag) { return 0; }
EXPORT_SYMBOL(wmt_plat_set_dbg_mode);
VOID wmt_plat_set_dynamic_dumpmem(UINT32 *buf) { }
EXPORT_SYMBOL(wmt_plat_set_dynamic_dumpmem);

INT32 mtk_wcn_consys_hw_init(void) { return 0; }
EXPORT_SYMBOL(mtk_wcn_consys_hw_init);
INT32 mtk_wcn_consys_hw_deinit(void) { return 0; }
EXPORT_SYMBOL(mtk_wcn_consys_hw_deinit);

/* misc symbols the WMT core expects from the vendor platform/combo layer */
struct CONSYS_BASE_ADDRESS conn_reg = {
	.mcu_base = 0x18070000,
	.ap_rgu_base = 0x10007000,
	.topckgen_base = 0x10000000,
	.spm_base = 0x10006000,
};
EXPORT_SYMBOL(conn_reg);

bool charge_suspend;
EXPORT_SYMBOL(charge_suspend);

int mtk_wcn_wmt_chipid_query(void) { return 0x6797; }
EXPORT_SYMBOL(mtk_wcn_wmt_chipid_query);

UINT32 mtk_wcn_wmt_ic_info_get(ENUM_WMT_CHIPINFO_TYPE_T type) { return 0; }
EXPORT_SYMBOL(mtk_wcn_wmt_ic_info_get);

int mt_combo_plt_enter_deep_idle(COMBO_IF src) { return 0; }
EXPORT_SYMBOL(mt_combo_plt_enter_deep_idle);
int mt_combo_plt_exit_deep_idle(COMBO_IF src) { return 0; }
EXPORT_SYMBOL(mt_combo_plt_exit_deep_idle);

UINT32 wmt_plat_jtag_flag_ctrl(UINT32 en) { return 0; }
EXPORT_SYMBOL(wmt_plat_jtag_flag_ctrl);

MODULE_DESCRIPTION("nikel WMT platform layer");
MODULE_LICENSE("GPL");
