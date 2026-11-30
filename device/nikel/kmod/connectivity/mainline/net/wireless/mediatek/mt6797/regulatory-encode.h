/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MT6797_REGULATORY_ENCODE_H
#define MT6797_REGULATORY_ENCODE_H

#ifdef __KERNEL__
#include <linux/errno.h>
#include <linux/string.h>
#include <linux/types.h>
#else
#include <errno.h>
#include <stdbool.h>
#include <string.h>
#endif

#include "fixed-channels.h"

/* An effective cfg80211 channel snapshot, never private record subbands. */
struct mt6797_channel_limit {
	bool enabled, no_ir;
	int max_power_dbm;
};

struct mt6797_regulatory_payloads {
	unsigned char passive[56], domain[56], power[32];
};

static inline int
mt6797_regulatory_ranges(const struct mt6797_channel_limit *channels,
			 bool passive, unsigned char *output)
{
	unsigned int i = 0, slot = 0, first, count;
	unsigned char *band;

	while (i < MT6797_CHANNELS) {
		if (!channels[i].enabled || (passive && !channels[i].no_ir)) {
			i++;
			continue;
		}
		first = i++;
		while (i < MT6797_CHANNELS && i != MT6797_2G_CHANNELS &&
		       channels[i].enabled &&
		       (!passive || channels[i].no_ir))
			i++;
		count = i - first;
		if (slot == 6)
			return -E2BIG;
		band = output + 4 + 8 * slot++;
		/* Source classes 81 (2.4 GHz) and 115 (non-DFS UNII-1). */
		band[0] = first < MT6797_2G_CHANNELS ? 81 : 115;
		band[1] = first < MT6797_2G_CHANNELS ? 1 : 2;
		band[2] = first < MT6797_2G_CHANNELS ? 1 : 4;
		band[3] = mt6797_channel_number(first);
		band[4] = count;
	}
	return 0;
}

/* Source wire layouts: two 56-byte domains and CID 0x38's 32-byte control.
 * Only the fixed 2.4 GHz and non-DFS UNII-1 20 MHz set is represented.
 * Disabled channels are absent from
 * both domain lists; their minimum power byte is not an RF-disable mechanism.
 * NO_IR channels appear in the passive list as well as the ordinary list.
 * A complete failed encoding returns a zero result and must gate all RF.
 */
static inline int
mt6797_regulatory_encode(const struct mt6797_channel_limit *channels,
			 const char alpha2[2],
			 struct mt6797_regulatory_payloads *result)
{
	struct mt6797_regulatory_payloads built = {0};
	unsigned int i;
	int error, power, unii1_power = 63;

	if (!result)
		return -EINVAL;
	memset(result, 0, sizeof(*result));
	if (!channels || !alpha2)
		return -EINVAL;
	if (!((alpha2[0] >= 'A' && alpha2[0] <= 'Z' &&
	       alpha2[1] >= 'A' && alpha2[1] <= 'Z') ||
	      (alpha2[0] == '0' && alpha2[1] == '0')))
		return -EINVAL;
	built.domain[0] = alpha2[1];
	built.passive[0] = alpha2[1];
	built.domain[1] = alpha2[0];
	built.passive[1] = alpha2[0];
	built.passive[2] = 1;
	built.domain[52] = 1;
	built.passive[52] = 1; /* 20 MHz only. */
	built.domain[53] = 1;
	built.passive[53] = 1;
	/* Source concurrency policy 1 selects the lower power, not the higher. */
	built.power[8] = 1;
	memset(built.power + 12, 0xc0, 18); /* -64 half-dBm units. */
	for (i = 0; i < MT6797_CHANNELS; i++) {
		if (!channels[i].enabled)
			continue;
		power = channels[i].max_power_dbm;
		if (power < -32 || power > 31)
			return -ERANGE;
		if (i < MT6797_2G_CHANNELS)
			built.power[12 + i] = (unsigned char)(2 * power);
		else if (2 * power < unii1_power)
			unii1_power = 2 * power;
	}
	/* CID 0x38 has one limit for all four UNII-1 channels, not per-channel
	 * 5 GHz limits. Use the minimum of enabled channels; retain -64 when
	 * none is enabled. The other three 5 GHz groups stay outside the domain.
	 */
	if (unii1_power != 63)
		built.power[26] = (unsigned char)unii1_power;

	error = mt6797_regulatory_ranges(channels, true, built.passive);
	if (!error)
		error = mt6797_regulatory_ranges(channels, false, built.domain);
	if (error)
		return error;
	*result = built;
	return 0;
}

#endif
