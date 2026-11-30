/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __MT6797_A72_HOTPLUG_BINDING_INTERNAL_H
#define __MT6797_A72_HOTPLUG_BINDING_INTERNAL_H

#include <linux/bitops.h>
#include <linux/device.h>
#include <linux/types.h>

#define MT6797_A72_HOTPLUG_BINDING_CPU9 9U
#define MT6797_A72_RESTORE_READY_CPU8_STATUS BIT(7)
#define MT6797_A72_RESTORE_READY_CPU9_STATUS BIT(6)
#define MT6797_A72_RESTORE_READY_CPU9_PWR_CON 0x00010332U
#define MT6797_A72_RESTORE_READY_SAMPLES_MAX 51U

enum mt6797_a72_hotplug_binding_route {
	MT6797_A72_HOTPLUG_BINDING_IDLE,
	MT6797_A72_HOTPLUG_BINDING_DOWN,
	MT6797_A72_HOTPLUG_BINDING_RESTORE,
	MT6797_A72_HOTPLUG_BINDING_TERMINAL,
};

struct mt6797_a72_restore_readiness_sample {
	u32 spm_cpu_pwr_status;
	u32 spm_cpu_pwr_status_2nd;
	u32 spm_mp2_cpu1_pwr_con;
	bool valid;
};

struct mt6797_a72_restore_readiness_result {
	struct mt6797_a72_restore_readiness_sample first;
	struct mt6797_a72_restore_readiness_sample last;
	u32 sample_calls;
	u32 sleep_calls;
	s32 error;
	bool attempted;
	bool ready;
};

struct mt6797_a72_restore_readiness_ops {
	int (*sample)(void *context,
		      struct mt6797_a72_restore_readiness_sample *sample);
	void (*sleep)(void *context);
};

struct mt6797_a72_hotplug_private_ops {
	struct device *(*cpu_device)(void *context, unsigned int cpu);
	void (*lock)(void *context);
	void (*unlock)(void *context);
	bool (*cpu_online)(void *context, unsigned int cpu);
	u64 (*task_identity)(void *context);
	int (*offline)(void *context, struct device *dev);
};

int mt6797_a72_hotplug_restore_readiness_with_ops(
	const struct mt6797_a72_restore_readiness_ops *ops, void *context,
	struct mt6797_a72_restore_readiness_result *result);
bool mt6797_a72_hotplug_binding_route_matches(
	enum mt6797_a72_hotplug_binding_route route, unsigned int cpu,
	enum mt6797_a72_hotplug_binding_route expected);
int mt6797_a72_hotplug_private_down_with_ops(
	const struct mt6797_a72_hotplug_private_ops *ops, void *context,
	u64 expected_task, unsigned int cpu);

#endif /* __MT6797_A72_HOTPLUG_BINDING_INTERNAL_H */
