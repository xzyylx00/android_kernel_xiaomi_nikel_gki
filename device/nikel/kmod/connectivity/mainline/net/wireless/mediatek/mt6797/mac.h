/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MT6797_MAC_H
#define MT6797_MAC_H

#include <linux/types.h>

struct device;
struct ieee80211_hw;
struct mt6797_hif;
struct mt6797_normal_capability;
struct mt6797_wifi_record;

/* Register a real regulatory owner and submit the supported configuration.
 * By itself this integration refuses interface start and all RF; the
 * default-off passive-scan option has a separately bounded runtime lifetime.
 * The shared CONSYS owner retains the successful object until shutdown.
 */
int mt6797_mac_register(struct device *dev, struct mt6797_hif *hif,
			const struct mt6797_normal_capability *capability,
			const struct mt6797_wifi_record *record,
			struct ieee80211_hw **out);

/* Called by the retained CONSYS owner only after the complete initial TC4
 * accounting pair. A default-off passive-scan profile can then open one
 * standard station-type scan interface. Other profiles stay unavailable.
 */
void mt6797_mac_scan_ready(struct ieee80211_hw *hw);

#endif
