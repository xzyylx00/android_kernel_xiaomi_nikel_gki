/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __MT6797_A72_RESTORE_EXECUTOR_INTERNAL_H
#define __MT6797_A72_RESTORE_EXECUTOR_INTERNAL_H

#include <asm/mt6797_a72_membership.h>

#include <linux/atomic.h>
#include <linux/bitops.h>
#include <linux/types.h>

#define MT6797_A72_RESTORE_CPU8 8U
#define MT6797_A72_RESTORE_CPU9 9U
#define MT6797_A72_RESTORE_OFFLINE_MEMBERS BIT(0)
#define MT6797_A72_RESTORE_ONLINE_MEMBERS (BIT(0) | BIT(1))
#define MT6797_A72_RESTORE_OFFLINE_SYSTEM_MASK GENMASK_ULL(8, 0)
#define MT6797_A72_RESTORE_ONLINE_SYSTEM_MASK GENMASK_ULL(9, 0)

enum mt6797_a72_restore_executor_stage {
	MT6797_A72_RESTORE_STAGE_NONE,
	MT6797_A72_RESTORE_STAGE_VALIDATED,
	MT6797_A72_RESTORE_STAGE_CPU_BOOT,
	MT6797_A72_RESTORE_STAGE_PREPARED = 14,
	MT6797_A72_RESTORE_STAGE_CPU_ON_COMMITTED = 15,
	MT6797_A72_RESTORE_STAGE_P30E_REARMED = 16,
	MT6797_A72_RESTORE_STAGE_SECONDARY_COMPLETE = 17,
	MT6797_A72_RESTORE_STAGE_FULL_COMPLETE = 18,
};

enum mt6797_a72_restore_executor_terminal {
	MT6797_A72_RESTORE_TERMINAL_NONE,
	MT6797_A72_RESTORE_FAULT,
	MT6797_A72_RESTORE_SUCCESS,
};

enum mt6797_a72_restore_executor_lifecycle {
	MT6797_A72_RESTORE_IDLE,
	MT6797_A72_RESTORE_PREPARING,
	MT6797_A72_RESTORE_PREPARED,
	MT6797_A72_RESTORE_VALIDATING,
	MT6797_A72_RESTORE_VALIDATED,
	MT6797_A72_RESTORE_COMMITTING,
	MT6797_A72_RESTORE_ON_COMMITTED,
	MT6797_A72_RESTORE_REARMING,
	MT6797_A72_RESTORE_REARMED,
	MT6797_A72_RESTORE_BOOTING,
	MT6797_A72_RESTORE_ON_ISSUED,
	MT6797_A72_RESTORE_SECONDARY_RECORDING,
	MT6797_A72_RESTORE_SECONDARY_RECORDED,
	MT6797_A72_RESTORE_COMPLETING,
	MT6797_A72_RESTORE_TERMINAL,
};

struct mt6797_a72_restore_executor_controller {
	atomic_t consumed;
	atomic_t lifecycle;
};

struct mt6797_a72_restore_executor_request {
	struct mt6797_a72_hotplug_transaction down_parent;
	unsigned int cpu;
	enum cpuhp_state target;
	u32 members;
	u32 online_mask;
	u64 system_online_mask;
	u64 controller_identity;
	u64 watchdog_identity;
	bool watchdog_owned;
};

struct mt6797_a72_restore_executor_result {
	struct mt6797_a72_restore_executor_request request;
	struct mt6797_a72_hotplug_transaction restore;
	enum mt6797_a72_restore_executor_terminal terminal;
	enum mt6797_a72_restore_executor_stage last_stage;
	s32 stage_errno;
	s32 publication_errno;
	u32 prepare_calls;
	u32 validate_calls;
	u32 begin_calls;
	u32 p30e_rearm_calls;
	u32 cpu_boot_calls;
	u32 verify_calls;
	u32 complete_calls;
	u32 fail_calls;
	u32 checkpoint_calls;
	u32 terminal_calls;
	bool attempted;
	bool owner_prepared;
	bool owner_validated;
	bool cpu_on_committed;
	bool p30e_rearmed;
	bool cpu_boot_issued;
	bool secondary_completed;
	bool owner_completed;
	bool completed;
	bool rollback_suppressed;
};

struct mt6797_a72_restore_executor_ops {
	int (*checkpoint)(void *context,
			  enum mt6797_a72_restore_executor_stage stage,
			const struct mt6797_a72_restore_executor_result *result);
	int (*prepare_restore)(void *context, unsigned int cpu,
			       enum cpuhp_state target, bool cpu8_online,
			bool cpu9_online,
			struct mt6797_a72_hotplug_transaction *restore);
	int (*validate_restore)(void *context,
				const struct mt6797_a72_restore_executor_request *request,
			const struct mt6797_a72_hotplug_transaction *restore);
	int (*begin_restore)(void *context,
			     struct mt6797_a72_hotplug_transaction *restore,
			bool cpu8_online, bool cpu9_online);
	int (*p30e_rearm)(void *context, unsigned int cpu);
	int (*cpu_boot)(void *context, unsigned int cpu);
	int (*complete_restore)(void *context,
				struct mt6797_a72_hotplug_transaction *restore,
			bool cpu8_online, bool cpu9_online);
	int (*verify_terminal)(void *context,
			       const struct mt6797_a72_restore_executor_request *request,
			const struct mt6797_a72_hotplug_transaction *restore,
			u32 members, u32 online_mask,
			u64 system_online_mask);
	int (*fail_restore)(void *context,
			    struct mt6797_a72_hotplug_transaction *restore,
			int error);
	int (*terminal)(void *context,
			const struct mt6797_a72_restore_executor_result *result);
};

void mt6797_a72_restore_executor_init(
	struct mt6797_a72_restore_executor_controller *controller);
bool mt6797_a72_restore_down_parent_valid(
	const struct mt6797_a72_hotplug_transaction *down_parent);
bool mt6797_a72_restore_transaction_valid(
	const struct mt6797_a72_hotplug_transaction *down_parent,
	const struct mt6797_a72_hotplug_transaction *restore,
	bool cpu_on_committed, bool completed);
int mt6797_a72_restore_executor_preflight(
	struct mt6797_a72_restore_executor_controller *controller,
	const struct mt6797_a72_restore_executor_ops *ops, void *context,
	const struct mt6797_a72_restore_executor_request *request,
	struct mt6797_a72_restore_executor_result *result);
int mt6797_a72_restore_executor_validate(
	struct mt6797_a72_restore_executor_controller *controller,
	const struct mt6797_a72_restore_executor_ops *ops, void *context,
	bool tasks_frozen, bool cpu8_online, bool cpu9_online,
	u64 system_online_mask,
	struct mt6797_a72_restore_executor_result *result);
int mt6797_a72_restore_executor_boot(
	struct mt6797_a72_restore_executor_controller *controller,
	const struct mt6797_a72_restore_executor_ops *ops, void *context,
	unsigned int cpu, bool cpu8_online, bool cpu9_online,
	struct mt6797_a72_restore_executor_result *result);
int mt6797_a72_restore_executor_secondary_complete(
	struct mt6797_a72_restore_executor_controller *controller,
	const struct mt6797_a72_restore_executor_ops *ops, void *context,
	unsigned int cpu,
	struct mt6797_a72_restore_executor_result *result);
int mt6797_a72_restore_executor_complete(
	struct mt6797_a72_restore_executor_controller *controller,
	const struct mt6797_a72_restore_executor_ops *ops, void *context,
	unsigned int cpu, enum cpuhp_state target,
	bool cpu8_online, bool cpu9_online, u32 members, u32 online_mask,
	u64 system_online_mask,
	struct mt6797_a72_restore_executor_result *result);
int mt6797_a72_restore_executor_rollback(
	struct mt6797_a72_restore_executor_controller *controller,
	const struct mt6797_a72_restore_executor_ops *ops, void *context,
	unsigned int cpu, int error,
	struct mt6797_a72_restore_executor_result *result,
	bool *suppress_initial_rollback);

#endif /* __MT6797_A72_RESTORE_EXECUTOR_INTERNAL_H */
