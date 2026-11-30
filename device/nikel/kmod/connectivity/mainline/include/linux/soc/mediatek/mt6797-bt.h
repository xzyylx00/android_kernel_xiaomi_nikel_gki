/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __SOC_MEDIATEK_MT6797_BT_H
#define __SOC_MEDIATEK_MT6797_BT_H

#include <linux/types.h>

/*
 * Bluetooth client of the MT6797 CONSYS persistent STP link (task 0).
 * rx runs in hard IRQ context under the link lock: it must not sleep, must
 * copy the payload and return nonzero to refuse it (the peer then resends).
 * failed runs in process context once, after the link stops.
 */
struct mt6797_bt_ops {
	int (*rx)(void *context, const u8 *payload, unsigned int length);
	void (*failed)(void *context);
};

int mt6797_consys_bt_attach(const struct mt6797_bt_ops *ops, void *context);
void mt6797_consys_bt_detach(void);
int mt6797_consys_bt_send(const u8 *h4, unsigned int length);

#endif
