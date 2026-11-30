/* nikel shim: minimal MTK clock-gate API for the BTIF driver. */
#ifndef _NIKEL_MT_CLKMGR_H
#define _NIKEL_MT_CLKMGR_H
#include <linux/types.h>
/* MT_CG_PERI_* values from the vendor clkmgr (id >= 32 = pericfg). */
#define MT_CG_PERI_BTIF		54	/* 22 + 32 */
#define MT_CG_PERI_APDMA	44	/* 12 + 32 */
int enable_clock(unsigned int id, const char *user);
int disable_clock(unsigned int id, const char *user);
int clock_is_on(unsigned int id);
#endif
