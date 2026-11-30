/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __MT6797_A72_CPU8_OBSERVER_INTERNAL_H
#define __MT6797_A72_CPU8_OBSERVER_INTERNAL_H

#include <asm/mt6797_a72_membership.h>

#include <linux/atomic.h>
#include <linux/completion.h>
#include <linux/smp.h>
#include <linux/types.h>

#define MT6797_A72_CPU8_OBSERVER_CPU 8U
#define MT6797_A72_CPU8_OBSERVER_TIMEOUT_MS 250U

enum mt6797_a72_cpu8_observer_state {
	MT6797_A72_CPU8_OBSERVER_IDLE,
	MT6797_A72_CPU8_OBSERVER_ARMED,
	MT6797_A72_CPU8_OBSERVER_SUCCEEDED,
	MT6797_A72_CPU8_OBSERVER_CALLBACK_FAILED,
	MT6797_A72_CPU8_OBSERVER_DISPATCH_FAILED,
	MT6797_A72_CPU8_OBSERVER_TIMED_OUT,
};

struct mt6797_a72_cpu8_observer_ops {
	int (*dispatch)(void *context, unsigned int cpu,
			smp_call_func_t function, void *info, bool wait);
	unsigned long (*wait_timeout)(void *context,
				      struct completion *completion,
			unsigned long timeout);
	unsigned int (*current_cpu)(void *context);
	int (*identity_check)(void *context,
			      const struct mt6797_a72_hotplug_identity *identity);
};

struct mt6797_a72_cpu8_observer {
	atomic_t state;
	struct completion completion;
	struct mt6797_a72_hotplug_identity expected;
	const struct mt6797_a72_cpu8_observer_ops *ops;
	void *ops_context;
	atomic_t dispatch_calls;
	atomic_t wait_calls;
	atomic_t callback_calls;
	atomic_t identity_checks;
	atomic_t late_callbacks;
	s32 callback_errno;
};

void mt6797_a72_cpu8_observer_init(
	struct mt6797_a72_cpu8_observer *observer);
bool mt6797_a72_cpu8_observer_identity_matches(
	const struct mt6797_a72_hotplug_snapshot *snapshot,
	const struct mt6797_a72_hotplug_identity *identity);
int mt6797_a72_cpu8_observer_run_with_ops(
	struct mt6797_a72_cpu8_observer *observer,
	const struct mt6797_a72_cpu8_observer_ops *ops,
	void *ops_context,
	const struct mt6797_a72_hotplug_identity *identity);
int mt6797_a72_cpu8_observer_run(
	struct mt6797_a72_cpu8_observer *observer,
	const struct mt6797_a72_hotplug_identity *identity);

#endif /* __MT6797_A72_CPU8_OBSERVER_INTERNAL_H */
