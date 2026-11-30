/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MT6797_FIXED_CHANNELS_H
#define MT6797_FIXED_CHANNELS_H

#define MT6797_2G_CHANNELS 13U
#define MT6797_5G_CHANNELS 4U
#define MT6797_CHANNELS (MT6797_2G_CHANNELS + MT6797_5G_CHANNELS)

/* Fixed 20 MHz set: channels 1-13 and non-DFS UNII-1 channels 36-48. */
static inline unsigned int mt6797_channel_number(unsigned int slot)
{
	if (slot < MT6797_2G_CHANNELS)
		return slot + 1;
	if (slot < MT6797_CHANNELS)
		return 36 + 4 * (slot - MT6797_2G_CHANNELS);
	return 0;
}

static inline int mt6797_channel_slot(unsigned int channel)
{
	if (channel >= 1 && channel <= MT6797_2G_CHANNELS)
		return channel - 1;
	if (channel >= 36 && channel <= 48 && !(channel % 4))
		return MT6797_2G_CHANNELS + (channel - 36) / 4;
	return -1;
}

#endif
