// SPDX-License-Identifier: GPL-2.0-only
/* nikel: link stubs for the Wi-Fi half of the MT6797 CONSYS owner.
 * Bluetooth bring-up does not enable the WLAN probes, but the owner's
 * firmware-start paths are compiled unconditionally. */
#include <linux/module.h>
#include <linux/errno.h>
#include <linux/device.h>
#include "net/wireless/mediatek/mt6797/hif.h"
#include "net/wireless/mediatek/mt6797/record-prepare.h"

struct mt6797_hif *mt6797_hif_alloc(void __iomem *base, size_t span,
				   struct mt6797_init_transaction *transaction)
{
	return ERR_PTR(-ENODEV);
}

void mt6797_hif_free(struct mt6797_hif *hif) { }

int mt6797_hif_read32(struct mt6797_hif *hif, unsigned int reg,
		      u64 deadline_ns, u32 *value)
{
	return -ENODEV;
}

int mt6797_hif_start_submit(struct mt6797_hif *hif, const u8 *command,
			    size_t bytes, unsigned int sequence, u64 deadline_ns)
{
	return -ENODEV;
}

int mt6797_hif_start_observe_ready(struct mt6797_hif *hif, u32 *wcir)
{
	return -ENODEV;
}

int mt6797_hif_observe_tx_status(struct mt6797_hif *hif, u64 deadline_ns,
				 unsigned int count,
				 struct mt6797_hif_tx_status *status)
{
	return -ENODEV;
}

int mt6797_hif_account_tx_status(struct mt6797_hif *hif, u64 deadline_ns,
				 unsigned int count,
				 struct mt6797_hif_tx_status *status,
				 struct mt6797_normal_release *account)
{
	return -ENODEV;
}

int mt6797_hif_query_capability(struct mt6797_hif *hif, unsigned int sequence,
				u64 deadline_ns,
				struct mt6797_normal_capability *capability,
				struct mt6797_capability_trace *trace)
{
	return -ENODEV;
}

int mt6797_hif_receive_packet(struct mt6797_hif *hif, unsigned int port,
			      u64 deadline_ns, u8 *buffer, size_t capacity,
			      struct mt6797_hif_rx_result *result)
{
	return -ENODEV;
}

int mt6797_wifi_record_prepare(struct device *dev,
			       struct mt6797_wifi_record **out)
{
	return -ENODEV;
}

void mt6797_wifi_record_release(struct mt6797_wifi_record *record) { }

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("nikel MT6797 CONNSYS/STP owner (mainline port)");
