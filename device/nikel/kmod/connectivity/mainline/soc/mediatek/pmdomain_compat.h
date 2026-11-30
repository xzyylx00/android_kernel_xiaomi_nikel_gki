/* SPDX-License-Identifier: GPL-2.0-only */
/* nikel: the Gemini tree adds mtk_pm_domain_confirmed_on/off(); the 6.6 GKI
 * kernel has no such API.  The CONSYS owner also performs the SPM handshake
 * itself, so treat the CONN domain as already in the requested state for the
 * Bluetooth bring-up. */
#ifndef NIKEL_PMDOMAIN_COMPAT_H
#define NIKEL_PMDOMAIN_COMPAT_H
#include <linux/pm_domain.h>
/* Implemented in mt6797-consys.c: explicit, bounded MT6797 CONN SPM control. */
int nikel_conn_power_set(bool on);
static inline int mtk_pm_domain_confirmed_off(struct generic_pm_domain *d)
{
	/* nikel: leave the bootloader's CONN power state intact during
	 * bring-up; cycling the island here loses the chip-ID window. */
	(void)d;
	return 0;
}
static inline int mtk_pm_domain_confirmed_on(struct generic_pm_domain *d)
{
	(void)d;
	return nikel_conn_power_set(true);
}
/* nikel: the 6.6 kernel's dt-bindings header predates the CONN domain. */
#ifndef MT6797_POWER_DOMAIN_CONN
#define MT6797_POWER_DOMAIN_CONN 12
#endif
#endif
