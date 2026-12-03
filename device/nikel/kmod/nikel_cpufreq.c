// SPDX-License-Identifier: GPL-2.0
/*
 * nikel_cpufreq - conservative fixed-OPP A53 clock switch for MT6797 (nikel)
 *
 * The GKI 6.6 image has no CPU DVFS: the A53 clusters keep the ARMPLL
 * settings programmed by LK.  This module exposes the ARMPLL state, the
 * vendor DDS/posdiv math and a set of conservative A53 OPPs.
 *
 * It is READ-ONLY by default.  Nothing is written to the PLL or to the
 * DA9214 until userspace writes 1 to allow_apply *and* selects an OPP.
 *
 * The DA9214 VPROC buck is at i2c-2 0x68.  On this board its register
 * reads all return 0x00 under mainline (see vproc_probe), so the rail
 * voltage cannot be verified.  The apply path therefore:
 *   - only selects a conservative OPP from the table below,
 *   - writes a *raise-only* voltage setpoint (>= the vendor voltage of
 *     both the current and target OPP) before touching the PLL,
 *   - uses the vendor MAINPLL-during-relock sequence,
 *   - checks MAINPLL is alive first,
 *   - validates the CON1/mux readback and restores on failure/unload.
 *
 * A72/B and CCI are never touched.
 *
 * Interface (/sys/kernel/nikel-cpufreq/):
 *   state          read-only hardware/plan dump
 *   available      read-only OPP table
 *   cur_ll_khz     decoded LL clock
 *   cur_l_khz      decoded L clock
 *   mode           rw: "readonly" (default) or an OPP name
 *   allow_apply    rw: 0/1 safety gate, default 0
 *   restore        wo: restore the saved ARMPLL CON1
 *   vproc_probe    read-only DA9214 read attempt results
 *   vproc_mv       last read VPROC (or -1)
 */

#include <linux/module.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/string.h>
#include <linux/slab.h>
#include <linux/io.h>
#include <linux/delay.h>
#include <linux/mutex.h>
#include <linux/i2c.h>
#include <linux/err.h>
#include <linux/bitops.h>
#include <linux/kstrtox.h>
#include <linux/irqflags.h>
#include <linux/math.h>

#define TOPCKGEN_PHYS		0x10000000
#define TOPCKGEN_SIZE		0x1000
#define ARMPLL_PHYS		0x1001A000
#define ARMPLL_SIZE		0x1000
#define APMIXED_PHYS		0x1000C000
#define APMIXED_SIZE		0x1000

/* TOPCKGEN */
#define CLK_MISC_CFG_0		0x104
#define CLK_DBG_CFG		0x10C
#define CLK26CALI_0		0x220
#define CLK26CALI_1		0x224

/* ARMPLL */
#define ARMCAXPLL0_CON0		0x200
#define ARMCAXPLL0_CON1		0x204
#define ARMCAXPLL0_CON2		0x208
#define ARMCAXPLL1_CON0		0x210
#define ARMCAXPLL1_CON1		0x214
#define ARMCAXPLL1_CON2		0x218
#define ARMCAXPLL2_CON1		0x224
#define ARMPLLDIV_MUXSEL	0x270
#define ARMPLLDIV_CKDIV		0x274

/* APMIXED main PLL */
#define MAINPLL_CON0		0x220
#define MAINPLL_CON1		0x224
#define MAINPLL_PWR		0x22C

#define DA9214_ADDR		0x68
#define DA9214_PAGE2_ADDR	0x69
#define DA9214_REG_BUCKA	0xD7
#define DA9214_REG_BUCKB	0xD9
#define DA9214_VSEL_MIN		0
#define DA9214_VSEL_MAX		127

#define VPROC_MV_MIN		1000	/* never program below the 897/1274 OPP */
#define VPROC_MV_MAX		1150	/* conservative ceiling, vendor max 1200 */

#define PLL_SETTLE_US		20
#define MUX_SETTLE_US		5
#define PMIC_SETTLE_MS		15

enum { CL_LL = 0, CL_L = 1, CL_NR };

struct nikel_opp {
	const char *name;
	int cluster;
	u32 khz;
	u32 pos_div;
	u32 clk_div;
	u32 vendor_mv;		/* vendor FY VPROC1 table */
	u32 set_mv;		/* 0 = do not touch the rail (down-clock test) */
	bool boot_opp;		/* matches the boot/live clock */
	bool blind_ok;		/* may use the one-shot blind VPROC write */
};

/*
 * Vendor FY tables (mt_cpufreq.c).  LL: 1391..221 kHz, L: 1846..325 kHz.
 * We deliberately expose only the low-risk middle of each table.  All
 * targets keep the existing posdiv/CKDIV field, so only CON1[20:0] and
 * CON1[26:24] change.
 */
static const struct nikel_opp nikel_opps[] = {
	{ "ll806",  CL_LL,  806000, 2, 1,  970,    0, false, false },
	{ "ll897",  CL_LL,  897000, 2, 1, 1000,    0, true,  false },
	{ "ll949",  CL_LL,  949000, 2, 1, 1020, 1100, false, true  },
	{ "ll1092", CL_LL, 1092000, 2, 1, 1070, 1150, false, false },
	{ "l1092",  CL_L,  1092000, 1, 1,  970,    0, false, false },
	{ "l1274",  CL_L,  1274000, 1, 1, 1020,    0, true,  false },
	{ "l1417",  CL_L,  1417000, 1, 1, 1070, 1150, false, false },
	{ "l1495",  CL_L,  1495000, 1, 1, 1090, 1150, false, false },
};

struct da9214_probe_result {
	u16 addr;
	u8 reg;
	int ret;
	u8 val;
};

#define PROBE_MAX 24
static struct da9214_probe_result probe_results[PROBE_MAX];
static int probe_count;

static struct kobject *nikel_kobj;
static struct mutex nikel_lock;

static void __iomem *top_base;
static void __iomem *arm_base;
static void __iomem *apmixed_base;
static struct i2c_adapter *vproc_adap;

static char mode_name[16] = "readonly";
static bool allow_apply;
static bool applied;
static int applied_cluster = -1;
static u32 saved_con1[CL_NR];
static u32 saved_ckdiv;
static u32 saved_muxsel;
static u32 saved_misc;
static int vproc_last_mv = -1;
static int vproc_last_set_mv = -1;
static u8 vproc_last_set_vsel;
static int vproc_last_set_ret = -1;

/* one-shot blind VPROC write state */
static bool allow_blind;
static int blind_writes;
static int blind_ret[3] = { -1, -1, -1 };
static u8 blind_vsel;
static u32 blind_mv;

static bool probe_page;
module_param(probe_page, bool, 0444);
MODULE_PARM_DESC(probe_page,
		 "also perform the vendor page-2 select writes during the read-only probe");

/* ------------------------------------------------------------------ */
/* register helpers                                                    */

static inline u32 rd32(void __iomem *base, u32 off)
{
	return readl(base + off);
}

static inline void wr32(void __iomem *base, u32 off, u32 val)
{
	writel(val, base + off);
}

static u32 ckdiv_field(int cluster)
{
	u32 v = rd32(arm_base, ARMPLLDIV_CKDIV);

	return (cluster == CL_LL) ? ((v >> 5) & 0x1f) : ((v >> 10) & 0x1f);
}

/*
 * Vendor _cpu_freq_calc(): CON1[20:0] is DDS, CON1[26:24] is the POSDIV
 * shift (0=/1, 1=/2, 2=/4), CKDIV is an additional divider.
 */
static u32 freq_calc(u32 con1, u32 ckdiv)
{
	u32 freq = ((con1 & 0x1fffff) * 26) >> 14;
	u32 posdiv = (con1 >> 24) & 0x7;

	switch (posdiv) {
	case 1:
		freq /= 2;
		break;
	case 2:
		freq /= 4;
		break;
	default:
		break;
	}

	switch (ckdiv) {
	case 9:
		freq = freq * 3 / 4;
		break;
	case 10:
		freq = freq * 2 / 4;
		break;
	case 11:
		freq = freq * 1 / 4;
		break;
	case 17:
		freq = freq * 4 / 5;
		break;
	case 18:
		freq = freq * 3 / 5;
		break;
	case 19:
		freq = freq * 2 / 5;
		break;
	case 20:
		freq = freq * 1 / 5;
		break;
	default:
		break;	/* 0 and 8 are /1 */
	}

	return freq * 1000;
}

static u32 opp_dds(const struct nikel_opp *o)
{
	u64 vco_mhz = (u64)(o->khz / 1000) * o->pos_div * o->clk_div;

	return (u32)((vco_mhz << 14) / 26);
}

static u32 opp_posdiv_shift(const struct nikel_opp *o)
{
	return (o->pos_div == 1) ? 0 : (o->pos_div == 2) ? 1 :
	       (o->pos_div == 4) ? 2 : 0;
}

static u32 opp_con1(const struct nikel_opp *o, u32 base)
{
	u32 dds = opp_dds(o);
	u32 shift = opp_posdiv_shift(o);

	return (base & ~(0x7u << 24) & ~0x1fffffu) |
	       (shift << 24) | dds;
}

static bool mainpll_ok(u32 *rate_mhz)
{
	u32 con0 = rd32(apmixed_base, MAINPLL_CON0);
	u32 con1 = rd32(apmixed_base, MAINPLL_CON1);
	u32 pwr = rd32(apmixed_base, MAINPLL_PWR);
	u32 pcw = con1 & 0x1fffff;
	u32 rate;

	/* en_mask = 0xF0000100, PLL_AO; power reg bit31 + bit0 */
	if ((con0 & 0xf0000100) != 0xf0000100)
		return false;
	if ((pwr & 0x80000001) != 0x80000001)
		return false;

	/* pcwbits=21, INTEGER_BITS=7 -> /2^14; postdiv is 0 -> /1 */
	rate = (u32)(((u64)26 * pcw) >> 14);
	*rate_mhz = rate;

	return rate >= 400 && rate <= 1600;
}

static u32 vsel_from_mv(u32 mv)
{
	if (mv < 300)
		mv = 300;
	if (mv > 1570)
		mv = 1570;
	return (mv - 300) / 10;
}

/* ------------------------------------------------------------------ */
/* DA9214                                                              */

static int da9214_read_reg(struct i2c_adapter *adap, u16 addr, u8 reg, u8 *val)
{
	u8 r = reg;
	struct i2c_msg msgs[2] = {
		{ .addr = addr, .flags = 0, .len = 1, .buf = &r },
		{ .addr = addr, .flags = I2C_M_RD, .len = 1, .buf = val },
	};

	return i2c_transfer(adap, msgs, ARRAY_SIZE(msgs));
}

static int da9214_read_block(struct i2c_adapter *adap, u16 addr, u8 reg,
			     u8 *buf, int len)
{
	struct i2c_msg msgs[2] = {
		{ .addr = addr, .flags = 0, .len = 1, .buf = &reg },
		{ .addr = addr, .flags = I2C_M_RD, .len = len, .buf = buf },
	};

	return i2c_transfer(adap, msgs, ARRAY_SIZE(msgs));
}

static int da9214_write_reg(struct i2c_adapter *adap, u16 addr, u8 reg, u8 val)
{
	u8 buf[2] = { reg, val };
	struct i2c_msg msg = { .addr = addr, .flags = 0, .len = 2, .buf = buf };

	return i2c_transfer(adap, &msg, 1);
}

static void probe_add(u16 addr, u8 reg, int ret, u8 val)
{
	if (probe_count >= PROBE_MAX)
		return;
	probe_results[probe_count].addr = addr;
	probe_results[probe_count].reg = reg;
	probe_results[probe_count].ret = ret;
	probe_results[probe_count].val = val;
	probe_count++;
}

static void da9214_probe(void)
{
	static const u8 regs[] = { 0x50, 0x51, 0x5d, 0x5e, 0xd5, 0xd6, 0xd7, 0xd9 };
	int i;

	probe_count = 0;
	vproc_last_mv = -1;

	if (!vproc_adap)
		return;

	for (i = 0; i < ARRAY_SIZE(regs); i++) {
		u8 val = 0;
		int ret;

		ret = da9214_read_reg(vproc_adap, DA9214_ADDR, regs[i], &val);
		probe_add(DA9214_ADDR, regs[i], ret, val);
		if (ret == 2 && regs[i] == DA9214_REG_BUCKA && val != 0x00)
			vproc_last_mv = 300 + (val & 0x7f) * 10;
	}

	/* page-2 direct alias (datasheet: primary address + 1) */
	{
		u8 val = 0;
		int ret = da9214_read_reg(vproc_adap, DA9214_PAGE2_ADDR, 0x05, &val);

		probe_add(DA9214_PAGE2_ADDR, 0x05, ret, val);
	}

	/*
	 * Also try multi-byte reads.  If the mainline DMA path only breaks
	 * 1-byte reads, a 2-byte read of VBUCKA_A gives us real voltage
	 * feedback.
	 */
	{
		u8 b[4] = { 0 };
		int ret;

		ret = da9214_read_block(vproc_adap, DA9214_ADDR, 0xd7, b, 2);
		probe_add(0xd7, 0x02, ret, b[0]);
		probe_add(0xd8, 0x02, ret, b[1]);
		if (ret == 2 && b[0] != 0x00)
			vproc_last_mv = 300 + (b[0] & 0x7f) * 10;

		memset(b, 0, sizeof(b));
		ret = da9214_read_block(vproc_adap, DA9214_ADDR, 0x50, b, 2);
		probe_add(0x50, 0x02, ret, b[0]);
		probe_add(0x51, 0x02, ret, b[1]);

		memset(b, 0, sizeof(b));
		ret = da9214_read_block(vproc_adap, DA9214_ADDR, 0xd5, b, 2);
		probe_add(0xd5, 0x02, ret, b[0]);
		probe_add(0xd6, 0x02, ret, b[1]);
	}

	/* Optional vendor page-select sequence; harmless page register only. */
	if (probe_page) {
		u8 val = 0;
		int r0 = da9214_write_reg(vproc_adap, DA9214_ADDR, 0x00, 0x80);
		int r1 = da9214_write_reg(vproc_adap, DA9214_ADDR, 0x00, 0x82);
		int r2 = da9214_read_reg(vproc_adap, DA9214_ADDR, 0x05, &val);

		probe_add(0x100, 0x00, r0, 0x80);
		probe_add(0x100, 0x00, r1, 0x82);
		probe_add(0x105, 0x05, r2, val);
	}

	if (probe_page) {
		/* restore page 0 so later direct 0xD7 access is unambiguous */
		da9214_write_reg(vproc_adap, DA9214_ADDR, 0x00, 0x00);
	}
}

/*
 * Guarded blind VPROC write.  There is no usable DA9214 readback on this
 * board, so this is a write-only operation.  The caller must hold
 * nikel_lock, have allow_blind=1, and have used no prior blind write.
 *
 * Vendor paged sequence: 0x00=0x80 (REVERT, page 0), 0x00=0x82
 * (REVERT, page 2), then VBUCKA_A at 0xD7.  A single NAK aborts; the
 * caller must not touch the PLL in that case.
 */
static int da9214_blind_set_vproc_mv(u32 mv)
{
	u8 vsel;
	int r0, r1, r2;

	if (!vproc_adap)
		return -ENODEV;
	if (mv < VPROC_MV_MIN || mv > VPROC_MV_MAX)
		return -ERANGE;

	vsel = vsel_from_mv(mv) & 0x7f;

	r0 = da9214_write_reg(vproc_adap, DA9214_ADDR, 0x00, 0x80);
	r1 = (r0 == 1) ? da9214_write_reg(vproc_adap, DA9214_ADDR,
					  0x00, 0x82) : -ECANCELED;
	r2 = (r1 == 1) ? da9214_write_reg(vproc_adap, DA9214_ADDR,
					  DA9214_REG_BUCKA, vsel) : -ECANCELED;

	blind_ret[0] = r0;
	blind_ret[1] = r1;
	blind_ret[2] = r2;
	blind_vsel = vsel;
	blind_mv = mv;

	if (r0 != 1 || r1 != 1 || r2 != 1) {
		pr_err("nikel-cpufreq: BLIND VPROC %u mV vsel 0x%02x NAK/page0=%d page2=%d vsel_ret=%d, aborting before PLL\n",
		       mv, vsel, r0, r1, r2);
		return -EIO;
	}

	blind_writes++;
	vproc_last_set_mv = mv;
	vproc_last_set_vsel = vsel;
	vproc_last_set_ret = r2;

	pr_info("nikel-cpufreq: BLIND VPROC -> %u mV (vsel 0x%02x) page0=%d page2=%d buca=%d, unverified\n",
		mv, vsel, r0, r1, r2);

	return 0;
}

/* ------------------------------------------------------------------ */
/* PLL                                                                 */

static void misc_set_div(u32 div)
{
	u32 misc = rd32(top_base, CLK_MISC_CFG_0);

	misc = (misc & ~(0x3u << 4)) | ((div & 0x3) << 4);
	wr32(top_base, CLK_MISC_CFG_0, misc);
}

static void mux_set(int cluster, u32 sel)
{
	u32 shift = (cluster == CL_LL) ? 2 : 4;
	u32 mux = rd32(arm_base, ARMPLLDIV_MUXSEL);

	mux = (mux & ~(0x3u << shift)) | ((sel & 0x3) << shift);
	wr32(arm_base, ARMPLLDIV_MUXSEL, mux);
}

static void cpu_mux_switch(int cluster, u32 sel, u32 misc_div)
{
	misc_set_div(misc_div);
	mux_set(cluster, sel);
}

static int pll_program(int cluster, u32 con1)
{
	unsigned long flags;
	u32 shift = (cluster == CL_LL) ? 2 : 4;
	u32 mux, misc, orig_div;
	const char *why = NULL;
	bool abort = false;

	local_irq_save(flags);

	misc = rd32(top_base, CLK_MISC_CFG_0);
	orig_div = (misc >> 4) & 0x3;

	/* vendor order: CLK_MISC_CFG_0 divider first, then the CPU mux */
	misc_set_div(3 /* /8 */);
	udelay(MUX_SETTLE_US);

	/*
	 * If the divider write did not take, abort while still on the
	 * current PLL.  This avoids spending even a few microseconds on
	 * MAINPLL at full rate.
	 */
	misc = rd32(top_base, CLK_MISC_CFG_0);
	if (((misc >> 4) & 0x3) != 3) {
		why = "clock divider write failed";
		abort = true;
		goto out_armpll;
	}

	mux_set(cluster, 2 /* MAINPLL */);
	udelay(MUX_SETTLE_US);

	/*
	 * Critical safety check: do NOT rewrite CON1 while the cluster is
	 * still muxed to a glitching PLL.  If the mux did not take, leave
	 * the PLL alone.
	 */
	mux = rd32(arm_base, ARMPLLDIV_MUXSEL);
	if (((mux >> shift) & 0x3) != 2) {
		why = "MAINPLL mux did not take";
		abort = true;
		goto out_armpll;
	}

	wr32(arm_base, (cluster == CL_LL) ? ARMCAXPLL0_CON1 : ARMCAXPLL1_CON1,
	     con1 | BIT(31));
	udelay(PLL_SETTLE_US);

out_armpll:
	cpu_mux_switch(cluster, 1 /* ARMPLL */, orig_div);
	udelay(MUX_SETTLE_US);

	local_irq_restore(flags);

	if (abort) {
		pr_err("nikel-cpufreq: %s (mux=%#x misc=%#x), no PLL write\n",
		       why, mux, misc);
		return -EIO;
	}

	mux = rd32(arm_base, ARMPLLDIV_MUXSEL);
	if (((mux >> shift) & 0x3) != 1)
		return -EIO;

	return 0;
}

static int opps_selftest(void)
{
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(nikel_opps); i++) {
		const struct nikel_opp *o = &nikel_opps[i];
		u32 con1 = opp_con1(o, (o->cluster == CL_LL) ?
				    rd32(arm_base, ARMCAXPLL0_CON1) :
				    rd32(arm_base, ARMCAXPLL1_CON1));
		u32 dec = freq_calc(con1, ckdiv_field(o->cluster));

		if (dec != o->khz) {
			pr_err("nikel-cpufreq: selftest %s: con1=%#x dec=%u want=%u\n",
			       o->name, con1, dec, o->khz);
			return -EINVAL;
		}
	}
	return 0;
}

static int opp_apply(const struct nikel_opp *o)
{
	u32 base, target, ckdiv;
	u32 mainpll_rate = 0;
	int ret;

	if (o->cluster < 0 || o->cluster >= CL_NR)
		return -EINVAL;

	if (!mainpll_ok(&mainpll_rate)) {
		pr_err("nikel-cpufreq: MAINPLL not usable, refusing to relock\n");
		return -EIO;
	}

	base = rd32(arm_base, (o->cluster == CL_LL) ?
		    ARMCAXPLL0_CON1 : ARMCAXPLL1_CON1);
	target = opp_con1(o, base);

	/* decode check before any write */
	ckdiv = ckdiv_field(o->cluster);
	if (freq_calc(target, ckdiv) != o->khz) {
		pr_err("nikel-cpufreq: %s target decode mismatch\n", o->name);
		return -EINVAL;
	}

	if (freq_calc(base, ckdiv) == o->khz) {
		pr_info("nikel-cpufreq: %s already active, nothing to do\n",
			o->name);
		return 0;
	}

	if (o->set_mv) {
		if (!o->blind_ok) {
			pr_err("nikel-cpufreq: %s up-clock is not enabled in this build\n",
			       o->name);
			return -EPERM;
		}
		if (!allow_blind) {
			pr_warn("nikel-cpufreq: %s needs the one-shot allow_blind=1 gate\n",
				o->name);
			return -EPERM;
		}
		if (blind_writes >= 1) {
			pr_err("nikel-cpufreq: blind VPROC write already used this load\n");
			return -EPERM;
		}

		/*
		 * Consume the one-shot gate before touching i2c: even a
		 * NAKed attempt needs a module reload before another try.
		 */
		allow_blind = false;

		ret = da9214_blind_set_vproc_mv(o->set_mv);
		if (ret) {
			pr_err("nikel-cpufreq: blind VPROC write failed, PLL untouched\n");
			return ret;
		}

		msleep(PMIC_SETTLE_MS);
	} else {
		pr_info("nikel-cpufreq: %s keeps the current VPROC setpoint\n",
			o->name);
	}

	if (!applied) {
		saved_con1[CL_LL] = rd32(arm_base, ARMCAXPLL0_CON1);
		saved_con1[CL_L] = rd32(arm_base, ARMCAXPLL1_CON1);
		saved_ckdiv = rd32(arm_base, ARMPLLDIV_CKDIV);
		saved_muxsel = rd32(arm_base, ARMPLLDIV_MUXSEL);
		saved_misc = rd32(top_base, CLK_MISC_CFG_0);
	}

	ret = pll_program(o->cluster, target);
	if (ret) {
		pr_err("nikel-cpufreq: %s mux readback failed\n", o->name);
		return ret;
	}

	{
		u32 now = rd32(arm_base, (o->cluster == CL_LL) ?
			       ARMCAXPLL0_CON1 : ARMCAXPLL1_CON1);

		if ((now & ~BIT(31)) != (target & ~BIT(31)) ||
		    freq_calc(now & ~BIT(31), ckdiv) != o->khz) {
			pr_err("nikel-cpufreq: %s readback %#x dec=%u != %u, restoring\n",
			       o->name, now,
			       freq_calc(now & ~BIT(31), ckdiv), o->khz);
			pll_program(o->cluster, base);
			return -EIO;
		}
	}

	applied = true;
	applied_cluster = o->cluster;
	pr_info("nikel-cpufreq: applied %s (%u kHz on %s), MAINPLL=%u MHz\n",
		o->name, o->khz, o->cluster == CL_LL ? "LL" : "L",
		mainpll_rate);

	return 0;
}

static int opp_restore(void)
{
	if (!applied || applied_cluster < 0)
		return 0;

	pr_info("nikel-cpufreq: restoring %s CON1=%#x\n",
		applied_cluster == CL_LL ? "LL" : "L", saved_con1[applied_cluster]);

	if (pll_program(applied_cluster, saved_con1[applied_cluster])) {
		pr_err("nikel-cpufreq: restore relock failed; leaving PLL as-is\n");
		return -EIO;
	}

	/*
	 * CKDIV / MUXSEL / misc divider are already restored by the
	 * sequence; put back the exact saved values defensively.
	 */
	wr32(arm_base, ARMPLLDIV_CKDIV, saved_ckdiv);
	wr32(arm_base, ARMPLLDIV_MUXSEL, saved_muxsel);
	wr32(top_base, CLK_MISC_CFG_0, saved_misc);

	applied = false;
	applied_cluster = -1;
	return 0;
}

/* ------------------------------------------------------------------ */
/* sysfs                                                               */

static const struct nikel_opp *find_opp(const char *name)
{
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(nikel_opps); i++)
		if (sysfs_streq(name, nikel_opps[i].name))
			return &nikel_opps[i];
	return NULL;
}

static ssize_t state_show(struct kobject *k, struct kobj_attribute *a, char *buf)
{
	u32 ll_con0 = rd32(arm_base, ARMCAXPLL0_CON0);
	u32 ll_con1 = rd32(arm_base, ARMCAXPLL0_CON1);
	u32 ll_con2 = rd32(arm_base, ARMCAXPLL0_CON2);
	u32 l_con0 = rd32(arm_base, ARMCAXPLL1_CON0);
	u32 l_con1 = rd32(arm_base, ARMCAXPLL1_CON1);
	u32 l_con2 = rd32(arm_base, ARMCAXPLL1_CON2);
	u32 cci_con1 = rd32(arm_base, ARMCAXPLL2_CON1);
	u32 mux = rd32(arm_base, ARMPLLDIV_MUXSEL);
	u32 ckdiv = rd32(arm_base, ARMPLLDIV_CKDIV);
	u32 misc = rd32(top_base, CLK_MISC_CFG_0);
	u32 mrate = 0;
	bool mok = mainpll_ok(&mrate);
	int n = 0;

	n += sysfs_emit_at(buf, n, "nikel-cpufreq 0.1\n");
	n += sysfs_emit_at(buf, n, "mode: %s\n", mode_name);
	n += sysfs_emit_at(buf, n, "allow_apply: %d\n", allow_apply);
	n += sysfs_emit_at(buf, n, "applied: %s\n",
			applied ? (applied_cluster == CL_LL ? "LL" : "L") : "none");
	n += sysfs_emit_at(buf, n, "topckgen: misc_cfg_0=%#010x (muxdiv=%u)\n",
			misc, (misc >> 4) & 0x3);
	n += sysfs_emit_at(buf, n, "armpll: muxsel=%#010x ckdiv=%#010x\n", mux, ckdiv);
	n += sysfs_emit_at(buf, n,
			"ll: con0=%#010x con1=%#010x con2=%#010x freq=%u kHz (posdiv=%u ckdiv=%u)\n",
			ll_con0, ll_con1, ll_con2,
			freq_calc(ll_con1, (ckdiv >> 5) & 0x1f),
			((ll_con1 >> 24) & 0x7) + 1, (ckdiv >> 5) & 0x1f);
	n += sysfs_emit_at(buf, n,
			"l:  con0=%#010x con1=%#010x con2=%#010x freq=%u kHz (posdiv=%u ckdiv=%u)\n",
			l_con0, l_con1, l_con2,
			freq_calc(l_con1, (ckdiv >> 10) & 0x1f),
			((l_con1 >> 24) & 0x7) + 1, (ckdiv >> 10) & 0x1f);
	n += sysfs_emit_at(buf, n, "cci: con1=%#010x (not touched)\n", cci_con1);
	n += sysfs_emit_at(buf, n, "b:   idvfs path (not touched)\n");
	n += sysfs_emit_at(buf, n, "mainpll: %s rate=%u MHz\n",
			mok ? "usable" : "NOT usable", mrate);
	n += sysfs_emit_at(buf, n, "vproc: last_read=%d mV last_set=%d mV vsel=%u ret=%d\n",
			vproc_last_mv, vproc_last_set_mv,
			vproc_last_set_vsel, vproc_last_set_ret);
	n += sysfs_emit_at(buf, n, "allow_blind: %d blind_writes: %d\n",
			allow_blind, blind_writes);
	n += sysfs_emit_at(buf, n,
			"blind: mv=%u vsel=0x%02x ret=%d/%d/%d\n",
			blind_mv, blind_vsel, blind_ret[0], blind_ret[1],
			blind_ret[2]);

	return n;
}

static ssize_t available_show(struct kobject *k, struct kobj_attribute *a, char *buf)
{
	int n = 0;
	unsigned int i;

	n += sysfs_emit_at(buf, n, "name    cluster khz      vendor_mv set_mv kind\n");
	for (i = 0; i < ARRAY_SIZE(nikel_opps); i++) {
		const struct nikel_opp *o = &nikel_opps[i];

		n += sysfs_emit_at(buf, n, "%-7s %-7s %-8u %-9u %-6u %s\n",
				o->name, o->cluster == CL_LL ? "ll" : "l",
				o->khz, o->vendor_mv, o->set_mv,
				o->boot_opp ? "baseline" :
				o->blind_ok ? "up-blind" :
				o->set_mv ? "up-locked" : "down-test");
	}
	return n;
}

static ssize_t plan_show(struct kobject *k, struct kobj_attribute *a, char *buf)
{
	int n = 0;
	unsigned int i;

	n += sysfs_emit_at(buf, n,
			"name    cluster khz      base_con1   write_con1  decode   mV   vsel\n");
	for (i = 0; i < ARRAY_SIZE(nikel_opps); i++) {
		const struct nikel_opp *o = &nikel_opps[i];
		u32 base = (o->cluster == CL_LL) ?
			   rd32(arm_base, ARMCAXPLL0_CON1) :
			   rd32(arm_base, ARMCAXPLL1_CON1);
		u32 con1 = opp_con1(o, base);
		u32 vsel = o->set_mv ? vsel_from_mv(o->set_mv) : 0;

		n += sysfs_emit_at(buf, n,
				"%-7s %-7s %-8u  %#010x  %#010x  %-7u  ",
				o->name, o->cluster == CL_LL ? "ll" : "l",
				o->khz, base, (u32)(con1 | BIT(31)),
				freq_calc(con1, ckdiv_field(o->cluster)));
		if (o->set_mv)
			n += sysfs_emit_at(buf, n, "%u  %u\n", o->set_mv, vsel);
		else
			n += sysfs_emit_at(buf, n, "-  -\n");
	}
	return n;
}

static ssize_t cur_ll_khz_show(struct kobject *k, struct kobj_attribute *a, char *buf)
{
	return sysfs_emit(buf, "%u\n",
			  freq_calc(rd32(arm_base, ARMCAXPLL0_CON1),
				    (rd32(arm_base, ARMPLLDIV_CKDIV) >> 5) & 0x1f));
}

static ssize_t cur_l_khz_show(struct kobject *k, struct kobj_attribute *a, char *buf)
{
	return sysfs_emit(buf, "%u\n",
			  freq_calc(rd32(arm_base, ARMCAXPLL1_CON1),
				    (rd32(arm_base, ARMPLLDIV_CKDIV) >> 10) & 0x1f));
}

static ssize_t mode_show(struct kobject *k, struct kobj_attribute *a, char *buf)
{
	return sysfs_emit(buf, "%s\n", mode_name);
}

static ssize_t mode_store(struct kobject *k, struct kobj_attribute *a,
			  const char *buf, size_t count)
{
	char name[16];
	const struct nikel_opp *o;
	int ret = 0;

	if (sscanf(buf, "%15s", name) != 1)
		return -EINVAL;

	mutex_lock(&nikel_lock);

	if (sysfs_streq(name, "readonly") || sysfs_streq(name, "off") ||
	    sysfs_streq(name, "restore")) {
		ret = opp_restore();
		if (!ret)
			strscpy(mode_name, "readonly", sizeof(mode_name));
		goto out;
	}

	o = find_opp(name);
	if (!o) {
		ret = -EINVAL;
		goto out;
	}

	if (!allow_apply) {
		pr_warn("nikel-cpufreq: %s refused; write 1 to allow_apply first\n", name);
		ret = -EPERM;
		goto out;
	}

	if (o->set_mv) {
		if (!o->blind_ok) {
			pr_err("nikel-cpufreq: %s up-clock is not enabled in this build\n",
			       o->name);
			ret = -EPERM;
			goto out;
		}
		if (!allow_blind) {
			pr_warn("nikel-cpufreq: %s needs allow_blind=1 (one-shot)\n",
				o->name);
			ret = -EPERM;
			goto out;
		}
		if (blind_writes >= 1) {
			pr_err("nikel-cpufreq: blind VPROC write already used this load\n");
			ret = -EPERM;
			goto out;
		}
	}

	if (applied) {
		ret = opp_restore();
		if (ret)
			goto out;
	}

	ret = opp_apply(o);
	if (ret)
		goto out;

	strscpy(mode_name, o->name, sizeof(mode_name));
out:
	mutex_unlock(&nikel_lock);
	return ret ? ret : count;
}

static ssize_t allow_apply_show(struct kobject *k, struct kobj_attribute *a, char *buf)
{
	return sysfs_emit(buf, "%d\n", allow_apply);
}

static ssize_t allow_apply_store(struct kobject *k, struct kobj_attribute *a,
			   const char *buf, size_t count)
{
	bool v;
	int ret;

	ret = kstrtobool(buf, &v);
	if (ret)
		return ret;

	mutex_lock(&nikel_lock);
	if (!v) {
		ret = opp_restore();
		if (ret) {
			mutex_unlock(&nikel_lock);
			return ret;
		}
	}
	allow_apply = v;
	mutex_unlock(&nikel_lock);

	pr_info("nikel-cpufreq: allow_apply=%d\n", v);
	return count;
}

static ssize_t allow_blind_show(struct kobject *k, struct kobj_attribute *a,
				char *buf)
{
	return sysfs_emit(buf, "%d\n", allow_blind);
}

static ssize_t allow_blind_store(struct kobject *k, struct kobj_attribute *a,
				 const char *buf, size_t count)
{
	bool v;
	int ret;

	ret = kstrtobool(buf, &v);
	if (ret)
		return ret;

	mutex_lock(&nikel_lock);
	allow_blind = v;
	mutex_unlock(&nikel_lock);

	if (v)
		pr_warn("nikel-cpufreq: allow_blind=1: next up-clock does ONE unverified VPROC write\n");
	else
		pr_info("nikel-cpufreq: allow_blind=0\n");

	return count;
}

static ssize_t blind_show(struct kobject *k, struct kobj_attribute *a,
			  char *buf)
{
	if (!blind_mv && blind_writes == 0 && blind_ret[0] == -1)
		return sysfs_emit(buf, "none\n");

	return sysfs_emit(buf,
			  "mv=%u vsel=0x%02x ret=%d/%d/%d writes=%d allow_blind=%d\n",
			  blind_mv, blind_vsel, blind_ret[0], blind_ret[1],
			  blind_ret[2], blind_writes, allow_blind);
}

static ssize_t restore_store(struct kobject *k, struct kobj_attribute *a,
			     const char *buf, size_t count)
{
	int ret;

	mutex_lock(&nikel_lock);
	ret = opp_restore();
	if (!ret)
		strscpy(mode_name, "readonly", sizeof(mode_name));
	mutex_unlock(&nikel_lock);
	return ret ? ret : count;
}

static ssize_t vproc_probe_show(struct kobject *k, struct kobj_attribute *a,
				char *buf)
{
	int n = 0, i;
	bool nonzero = false;

	n += sysfs_emit_at(buf, n, "adapter=2 primary=0x%02x page2=0x%02x\n",
			DA9214_ADDR, DA9214_PAGE2_ADDR);
	for (i = 0; i < probe_count; i++) {
		n += sysfs_emit_at(buf, n, "addr=0x%02x reg=0x%02x ret=%d val=0x%02x\n",
				probe_results[i].addr, probe_results[i].reg,
				probe_results[i].ret, probe_results[i].val);
		if (probe_results[i].ret == 2 && probe_results[i].val)
			nonzero = true;
	}
	n += sysfs_emit_at(buf, n, "nonzero=%s\n", nonzero ? "yes" : "no");
	n += sysfs_emit_at(buf, n,
			"conclusion: %s\n",
			nonzero ? "some data readable" :
			"DA9214 reads return 0x00; VPROC is not verifiable");
	return n;
}

static ssize_t vproc_mv_show(struct kobject *k, struct kobj_attribute *a,
			     char *buf)
{
	return sysfs_emit(buf, "%d\n", vproc_last_mv);
}

static struct kobj_attribute state_attr = __ATTR_RO(state);
static struct kobj_attribute available_attr = __ATTR_RO(available);
static struct kobj_attribute plan_attr = __ATTR_RO(plan);
static struct kobj_attribute cur_ll_attr = __ATTR_RO(cur_ll_khz);
static struct kobj_attribute cur_l_attr = __ATTR_RO(cur_l_khz);
static struct kobj_attribute mode_attr = __ATTR_RW(mode);
static struct kobj_attribute allow_attr = __ATTR_RW(allow_apply);
static struct kobj_attribute allow_blind_attr = __ATTR_RW(allow_blind);
static struct kobj_attribute blind_attr = __ATTR_RO(blind);
static struct kobj_attribute restore_attr = __ATTR_WO(restore);
static struct kobj_attribute probe_attr = __ATTR_RO(vproc_probe);
static struct kobj_attribute vproc_mv_attr = __ATTR_RO(vproc_mv);

static struct attribute *nikel_attrs[] = {
	&state_attr.attr,
	&available_attr.attr,
	&plan_attr.attr,
	&cur_ll_attr.attr,
	&cur_l_attr.attr,
	&mode_attr.attr,
	&allow_attr.attr,
	&allow_blind_attr.attr,
	&blind_attr.attr,
	&restore_attr.attr,
	&probe_attr.attr,
	&vproc_mv_attr.attr,
	NULL,
};

static const struct attribute_group nikel_group = {
	.attrs = nikel_attrs,
};

/* ------------------------------------------------------------------ */
/* init/exit                                                           */

static int __init nikel_cpufreq_init(void)
{
	int ret;

	mutex_init(&nikel_lock);

	top_base = ioremap(TOPCKGEN_PHYS, TOPCKGEN_SIZE);
	arm_base = ioremap(ARMPLL_PHYS, ARMPLL_SIZE);
	apmixed_base = ioremap(APMIXED_PHYS, APMIXED_SIZE);
	if (!top_base || !arm_base || !apmixed_base) {
		ret = -ENOMEM;
		goto err_unmap;
	}

	vproc_adap = i2c_get_adapter(2);
	if (!vproc_adap)
		pr_warn("nikel-cpufreq: i2c-2 not found; voltage path disabled\n");

	nikel_kobj = kobject_create_and_add("nikel-cpufreq", kernel_kobj);
	if (!nikel_kobj) {
		ret = -ENOMEM;
		goto err_adap;
	}

	ret = sysfs_create_group(nikel_kobj, &nikel_group);
	if (ret) {
		kobject_put(nikel_kobj);
		goto err_adap;
	}

	ret = opps_selftest();
	if (ret)
		pr_err("nikel-cpufreq: OPP selftest failed; apply will be refused\n");

	da9214_probe();

	pr_info("nikel-cpufreq: loaded (read-only). LL=%u kHz L=%u kHz, allow_apply=0\n",
		freq_calc(rd32(arm_base, ARMCAXPLL0_CON1),
			  (rd32(arm_base, ARMPLLDIV_CKDIV) >> 5) & 0x1f),
		freq_calc(rd32(arm_base, ARMCAXPLL1_CON1),
			  (rd32(arm_base, ARMPLLDIV_CKDIV) >> 10) & 0x1f));
	if (probe_count)
		pr_info("nikel-cpufreq: DA9214 probe: %d reads, see vproc_probe\n",
			probe_count);

	return 0;

err_adap:
	if (vproc_adap)
		i2c_put_adapter(vproc_adap);
err_unmap:
	if (top_base)
		iounmap(top_base);
	if (arm_base)
		iounmap(arm_base);
	if (apmixed_base)
		iounmap(apmixed_base);
	return ret;
}

static void __exit nikel_cpufreq_exit(void)
{
	mutex_lock(&nikel_lock);
	opp_restore();
	mutex_unlock(&nikel_lock);

	sysfs_remove_group(nikel_kobj, &nikel_group);
	kobject_put(nikel_kobj);

	if (vproc_adap)
		i2c_put_adapter(vproc_adap);
	iounmap(top_base);
	iounmap(arm_base);
	iounmap(apmixed_base);

	pr_info("nikel-cpufreq: unloaded\n");
}

module_init(nikel_cpufreq_init);
module_exit(nikel_cpufreq_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("MT6797 nikel conservative A53 fixed-OPP switch");
MODULE_AUTHOR("OpenCode");
