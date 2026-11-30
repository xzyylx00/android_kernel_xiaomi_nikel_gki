// SPDX-License-Identifier: GPL-2.0
/* nikel shim: clock gates and register helpers for the vendor BTIF/WMT
 * drivers.  The GKI clk driver does not model the MT6797 PERICFG gates, so
 * touch the gate registers directly (the same bits the vendor clkmgr uses). */
#include <linux/module.h>
#include <linux/io.h>
#include <linux/spinlock.h>
#include <linux/timekeeping.h>
#include "mach/mt_clkmgr.h"

#define INFRA_CG_SET	0x80
#define INFRA_CG_CLR	0x84
#define PERI_CG_SET	0x08
#define PERI_CG_CLR	0x10

static void __iomem *infra;
static void __iomem *peri;
static DEFINE_SPINLOCK(cg_lock);

static void __iomem *cg_base(bool per)
{
	void __iomem **p = per ? &peri : &infra;
	unsigned long flags;

	spin_lock_irqsave(&cg_lock, flags);
	if (!*p)
		*p = ioremap(per ? 0x10003000 : 0x10001000, 0x1000);
	spin_unlock_irqrestore(&cg_lock, flags);
	return *p;
}

void nikel_gettimeofday(struct nikel_timeval *tv)
{
	struct timespec64 ts;

	ktime_get_real_ts64(&ts);
	tv->tv_sec = ts.tv_sec;
	tv->tv_usec = ts.tv_nsec / 1000;
}
EXPORT_SYMBOL(nikel_gettimeofday);

int enable_clock(unsigned int id, const char *user)
{
	bool per = id >= 32;
	void __iomem *b = cg_base(per);
	unsigned int bit = per ? id - 32 : id;

	if (!b)
		return -ENOMEM;
	/* MTK CG semantics: CLR enables, SET disables. */
	writel(BIT(bit), b + (per ? PERI_CG_CLR : INFRA_CG_CLR));

	/* BTIF also needs the INFRA gates the vendor DT lists for it
	 * (infra_btif = bit 31, infra_ap_dma = bit 18); nothing else in
	 * this kernel consumes those DT clocks. */
	if (id == MT_CG_PERI_BTIF) {
		void __iomem *inf = cg_base(false);

		if (inf) {
			writel(BIT(31), inf + INFRA_CG_CLR);
			writel(BIT(18), inf + INFRA_CG_CLR);
			pr_info("nikel-cg: infra sta=%08x peri sta=%08x\n",
				readl(inf + 0x90),
				b ? readl(b + 0x18) : 0);
		}
	}
	return 0;
}
EXPORT_SYMBOL(enable_clock);

int disable_clock(unsigned int id, const char *user)
{
	bool per = id >= 32;
	void __iomem *b = cg_base(per);
	unsigned int bit = per ? id - 32 : id;

	if (!b)
		return -ENOMEM;
	writel(BIT(bit), b + (per ? PERI_CG_SET : INFRA_CG_SET));
	return 0;
}
EXPORT_SYMBOL(disable_clock);

int clock_is_on(unsigned int id)
{
	/* Return 0 so the vendor driver actually enables the gate through
	 * enable_clock(); the status registers are not reliable here. */
	return 0;
}
EXPORT_SYMBOL(clock_is_on);

MODULE_DESCRIPTION("nikel MTK platform shim (clocks)");
MODULE_LICENSE("GPL");
