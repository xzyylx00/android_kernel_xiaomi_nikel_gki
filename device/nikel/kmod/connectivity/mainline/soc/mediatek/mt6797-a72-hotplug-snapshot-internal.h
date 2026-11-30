/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __MT6797_A72_HOTPLUG_SNAPSHOT_INTERNAL_H
#define __MT6797_A72_HOTPLUG_SNAPSHOT_INTERNAL_H

#include <linux/mt6797-a72-provider.h>
#include <linux/soc/mediatek/mt6797-a72-platform-state.h>
#include <linux/soc/mediatek/mt6797-bigidvfs-backend.h>
#include <linux/soc/mediatek/mt6797-dvfsp-clock-backend.h>

#include "mt6797-a72-hotplug-executor-internal.h"

#define MT6797_A72_HOTPLUG_CLOCK_POWERON_WRITES 1U
#define MT6797_A72_HOTPLUG_CLOCK_ACQUIRE_WRITES_MAX 200U
#define MT6797_A72_HOTPLUG_CLOCK_RELEASE_WRITES_MAX 200U
#define MT6797_A72_HOTPLUG_BIGIDVFS_STABLE_SAMPLES 2U
#define MT6797_A72_HOTPLUG_BIGIDVFS_READS 8U

struct device;

struct mt6797_a72_hotplug_snapshot_ops {
	int (*platform)(struct device *dev,
			struct mt6797_a72_platform_state *snapshot);
	int (*provider)(struct mt6797_a72_provider_snapshot *snapshot);
	int (*clock)(struct device *dev,
		     struct mt6797_dvfsp_clock_readback *snapshot);
	int (*bigidvfs)(struct device *dev,
			struct mt6797_bigidvfs_readback *snapshot);
};

struct mt6797_a72_hotplug_snapshot_source {
	struct device *platform;
	struct device *clock;
	struct device *bigidvfs;
	const struct mt6797_a72_hotplug_snapshot_ops *ops;
};

struct mt6797_a72_hotplug_snapshot_trace {
	u32 platform_calls;
	u32 provider_calls;
	u32 clock_calls;
	u32 bigidvfs_calls;
	u32 protected_readback_checkpoints;
	u32 direct_state_calls;
	u32 physical_source_calls;
	u32 binding_retries;
	u32 clock_poweron_writes_max;
	u32 clock_acquire_writes_max;
	u32 clock_release_writes_max;
	u32 bigidvfs_stable_samples;
	u32 bigidvfs_reads;
	u32 bigidvfs_sram_set_calls;
	bool complete;
};

void mt6797_a72_hotplug_snapshot_source_init(
	struct mt6797_a72_hotplug_snapshot_source *source,
	struct device *platform, struct device *clock,
	struct device *bigidvfs);
int mt6797_a72_hotplug_snapshot_capture(
	const struct mt6797_a72_hotplug_snapshot_source *source,
	struct mt6797_a72_hotplug_readback *readback,
	struct mt6797_a72_hotplug_snapshot_trace *trace);
int mt6797_a72_hotplug_snapshot_device_capture(
	struct device *dev, struct mt6797_a72_hotplug_readback *readback,
	struct mt6797_a72_hotplug_snapshot_trace *trace);

#endif /* __MT6797_A72_HOTPLUG_SNAPSHOT_INTERNAL_H */
