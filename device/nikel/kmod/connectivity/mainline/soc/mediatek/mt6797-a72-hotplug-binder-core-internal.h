/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __MT6797_A72_HOTPLUG_BINDER_CORE_INTERNAL_H
#define __MT6797_A72_HOTPLUG_BINDER_CORE_INTERNAL_H

#include <linux/atomic.h>
#include <linux/gemini_a72_hotplug_ledger.h>
#include <linux/types.h>

#include <linux/soc/mediatek/mt6797-a72-binder.h>

#include "mt6797-a72-restore-executor-internal.h"

#define MT6797_A72_HOTPLUG_BINDER_CPU9 9U
#define MT6797_A72_HOTPLUG_BINDER_ENTRY_STAGE \
	GEMINI_A72_HOTPLUG_BINDING_PARENT
#define MT6797_A72_HOTPLUG_BINDER_DOWN_STAGE GEMINI_A72_HOTPLUG_DOWN_COMPLETE
#define MT6797_A72_HOTPLUG_BINDER_RESTORE_STAGE \
	GEMINI_A72_HOTPLUG_RESTORE_COMPLETE

enum mt6797_a72_hotplug_binder_terminal {
	MT6797_A72_HOTPLUG_BINDER_TERMINAL_NONE,
	MT6797_A72_HOTPLUG_BINDER_REJECTED_PRECOMMIT = 1,
	MT6797_A72_HOTPLUG_BINDER_FAULT_POSTCOMMIT = 3,
	MT6797_A72_HOTPLUG_BINDER_RESTORE_FAULT = 4,
	MT6797_A72_HOTPLUG_BINDER_RESTORED_SUCCESS = 5,
};

enum mt6797_a72_hotplug_binder_lifecycle {
	MT6797_A72_HOTPLUG_BINDER_IDLE,
	MT6797_A72_HOTPLUG_BINDER_RUNNING,
	MT6797_A72_HOTPLUG_BINDER_TERMINAL,
};

struct mt6797_a72_hotplug_binder_controller {
	atomic_t consumed;
	atomic_t lifecycle;
};

struct mt6797_a72_hotplug_binder_request {
	u64 task_identity;
	u64 session_id;
};

struct mt6797_a72_hotplug_binder_result {
	struct mt6797_a72_binder_parent_proof parent;
	struct mt6797_a72_hotplug_transaction down_parent;
	struct mt6797_a72_hotplug_transaction restore;
	enum mt6797_a72_hotplug_binder_terminal terminal;
	u32 last_stage;
	s32 stage_errno;
	s32 publication_errno;
	u64 task_identity;
	u64 session_id;
	u32 current_task_calls;
	u32 parent_proof_calls;
	u32 ledger_begin_calls;
	u32 checkpoint_calls;
	u32 remove_cpu_calls;
	u32 restore_add_cpu_calls;
	s32 restore_add_cpu_ret;
	u32 terminal_calls;
	u32 retries;
	bool attempted;
	bool ledger_active;
	bool down_completed;
	bool restore_completed;
	bool restore_validation_attempted;
	bool restore_transaction_valid;
	bool completed;
};

struct mt6797_a72_hotplug_binder_ops {
	u64 (*current_task_identity)(void *context);
	int (*parent_proof)(void *context,
			    struct mt6797_a72_binder_parent_proof *proof);
	int (*ledger_begin)(void *context, u64 session_id);
	int (*checkpoint)(
		void *context, u32 stage,
		const struct mt6797_a72_hotplug_binder_result *result);
	int (*remove_cpu)(void *context, unsigned int cpu,
			  struct mt6797_a72_hotplug_transaction *down_parent);
	int (*add_cpu_restore)(
		void *context, unsigned int cpu,
		const struct mt6797_a72_hotplug_transaction *down_parent,
		struct mt6797_a72_hotplug_transaction *restore);
	int (*terminal)(
		void *context,
		const struct mt6797_a72_hotplug_binder_result *result);
};

void mt6797_a72_hotplug_binder_init(
	struct mt6797_a72_hotplug_binder_controller *controller);
bool mt6797_a72_hotplug_binder_parent_valid(
	const struct mt6797_a72_binder_parent_proof *proof);
int mt6797_a72_hotplug_binder_run(
	struct mt6797_a72_hotplug_binder_controller *controller,
	const struct mt6797_a72_hotplug_binder_ops *ops, void *context,
	const struct mt6797_a72_hotplug_binder_request *request,
	struct mt6797_a72_hotplug_binder_result *result);

#endif /* __MT6797_A72_HOTPLUG_BINDER_CORE_INTERNAL_H */
