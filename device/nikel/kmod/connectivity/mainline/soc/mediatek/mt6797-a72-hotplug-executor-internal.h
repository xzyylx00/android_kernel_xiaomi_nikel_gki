/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __MT6797_A72_HOTPLUG_EXECUTOR_INTERNAL_H
#define __MT6797_A72_HOTPLUG_EXECUTOR_INTERNAL_H

#include <linux/atomic.h>
#include <linux/bitops.h>
#include <linux/types.h>

#define MT6797_A72_HOTPLUG_CPU8 8U
#define MT6797_A72_HOTPLUG_CPU9 9U
#define MT6797_A72_HOTPLUG_ENTRY_MEMBERS (BIT(0) | BIT(1))
#define MT6797_A72_HOTPLUG_OFFLINE_MEMBERS BIT(0)
#define MT6797_A72_HOTPLUG_CPU8_STATUS BIT(7)
#define MT6797_A72_HOTPLUG_CPU9_STATUS BIT(6)
#define MT6797_A72_HOTPLUG_EXT_ISO_MASK BIT(1)
#define MT6797_A72_HOTPLUG_DCM_MASK GENMASK(6, 0)
#define MT6797_A72_HOTPLUG_CCI_REQUEST_MASK GENMASK(1, 0)
#define MT6797_A72_HOTPLUG_CCI_PENDING BIT(0)
#define MT6797_A72_HOTPLUG_AFFINITY_LEVEL0 0U
#define MT6797_A72_HOTPLUG_AFFINITY_OFF 1
#define MT6797_A72_HOTPLUG_CLOCK_VALUES 18U
#define MT6797_A72_HOTPLUG_BIGIDVFS_VALUES 4U

/* Word 25 keeps legacy 0/1 values distinguishable from this bitmap. */
#define MT6797_A72_HOTPLUG_READBACK_BITMAP_V1 BIT(31)
#define MT6797_A72_HOTPLUG_MISMATCH_BASELINE_NULL BIT(0)
#define MT6797_A72_HOTPLUG_MISMATCH_POST_NULL BIT(1)
#define MT6797_A72_HOTPLUG_MISMATCH_BASELINE_INVALID BIT(2)
#define MT6797_A72_HOTPLUG_MISMATCH_BASELINE_STATUS_CPU8 BIT(3)
#define MT6797_A72_HOTPLUG_MISMATCH_BASELINE_STATUS2_CPU8 BIT(4)
#define MT6797_A72_HOTPLUG_MISMATCH_BASELINE_STATUS_CPU9 BIT(5)
#define MT6797_A72_HOTPLUG_MISMATCH_BASELINE_STATUS2_CPU9 BIT(6)
#define MT6797_A72_HOTPLUG_MISMATCH_BASELINE_CCI_BEFORE BIT(7)
#define MT6797_A72_HOTPLUG_MISMATCH_BASELINE_CCI_AFTER BIT(8)
#define MT6797_A72_HOTPLUG_MISMATCH_POST_INVALID BIT(9)
#define MT6797_A72_HOTPLUG_MISMATCH_POST_STATUS_CPU8 BIT(10)
#define MT6797_A72_HOTPLUG_MISMATCH_POST_STATUS2_CPU8 BIT(11)
#define MT6797_A72_HOTPLUG_MISMATCH_POST_STATUS_CPU9 BIT(12)
#define MT6797_A72_HOTPLUG_MISMATCH_POST_STATUS2_CPU9 BIT(13)
#define MT6797_A72_HOTPLUG_MISMATCH_POST_CCI_BEFORE BIT(14)
#define MT6797_A72_HOTPLUG_MISMATCH_POST_CCI_AFTER BIT(15)
#define MT6797_A72_HOTPLUG_MISMATCH_MP2_CPUSYS_PWR_CON BIT(16)
#define MT6797_A72_HOTPLUG_MISMATCH_CPU8_PWR_CON BIT(17)
#define MT6797_A72_HOTPLUG_MISMATCH_EXT_ISO BIT(18)
#define MT6797_A72_HOTPLUG_MISMATCH_DCM BIT(19)
#define MT6797_A72_HOTPLUG_MISMATCH_CCI_REQUEST BIT(20)
#define MT6797_A72_HOTPLUG_MISMATCH_PROVIDER BIT(21)
#define MT6797_A72_HOTPLUG_MISMATCH_CLOCK BIT(22)
#define MT6797_A72_HOTPLUG_MISMATCH_BIGIDVFS BIT(23)
#define MT6797_A72_HOTPLUG_MISMATCH_MASK GENMASK(23, 0)

enum mt6797_a72_hotplug_executor_stage {
	MT6797_A72_HOTPLUG_STAGE_NONE,
	MT6797_A72_HOTPLUG_STAGE_OWNER_PREPARE,
	MT6797_A72_HOTPLUG_STAGE_WATCHDOG_VALIDATE,
	MT6797_A72_HOTPLUG_STAGE_BASELINE,
	MT6797_A72_HOTPLUG_STAGE_OWNER_VALIDATE,
	MT6797_A72_HOTPLUG_STAGE_TARGET_DISABLE,
	MT6797_A72_HOTPLUG_STAGE_OFF_COMMIT,
	MT6797_A72_HOTPLUG_STAGE_AFFINITY,
	MT6797_A72_HOTPLUG_STAGE_POST_STATE,
	MT6797_A72_HOTPLUG_STAGE_CPU8_CALLBACK,
	MT6797_A72_HOTPLUG_STAGE_OWNER_PROOF,
	MT6797_A72_HOTPLUG_STAGE_OWNER_COMPLETE,
	MT6797_A72_HOTPLUG_STAGE_COUNT,
};

enum mt6797_a72_hotplug_executor_phase {
	MT6797_A72_HOTPLUG_BEFORE,
	MT6797_A72_HOTPLUG_AFTER,
};

enum mt6797_a72_hotplug_executor_terminal {
	MT6797_A72_HOTPLUG_TERMINAL_NONE,
	MT6797_A72_HOTPLUG_REJECTED_PRECOMMIT,
	MT6797_A72_HOTPLUG_FAULT_POSTCOMMIT,
	MT6797_A72_HOTPLUG_DOWN_COMPLETE,
};

enum mt6797_a72_hotplug_executor_lifecycle {
	MT6797_A72_HOTPLUG_LIFECYCLE_IDLE,
	MT6797_A72_HOTPLUG_LIFECYCLE_PREFLIGHT,
	MT6797_A72_HOTPLUG_LIFECYCLE_PREPARED,
	MT6797_A72_HOTPLUG_LIFECYCLE_VALIDATING,
	MT6797_A72_HOTPLUG_LIFECYCLE_VALIDATED,
	MT6797_A72_HOTPLUG_LIFECYCLE_DISABLING,
	MT6797_A72_HOTPLUG_LIFECYCLE_DISABLED,
	MT6797_A72_HOTPLUG_LIFECYCLE_COMMITTING,
	MT6797_A72_HOTPLUG_LIFECYCLE_OFF_COMMITTED,
	MT6797_A72_HOTPLUG_LIFECYCLE_KILLING,
	MT6797_A72_HOTPLUG_LIFECYCLE_OFF_PROVEN,
	MT6797_A72_HOTPLUG_LIFECYCLE_COMPLETING,
	MT6797_A72_HOTPLUG_LIFECYCLE_TERMINAL,
};

struct mt6797_a72_hotplug_readback {
	u32 spm_pwr_status;
	u32 spm_pwr_status_2nd;
	u32 spm_cpu_pwr_status;
	u32 spm_cpu_pwr_status_2nd;
	u32 spm_mp2_cpusys_pwr_con;
	u32 spm_mp2_cpu0_pwr_con;
	u32 spm_mp2_cpu1_pwr_con;
	u32 spm_cpu_ext_buck_iso;
	u32 mp2_sync_dcm;
	u32 cci_mp2_port_control;
	u32 cci_status_before;
	u32 cci_status_after;
	u8 provider[5];
	u32 clock[MT6797_A72_HOTPLUG_CLOCK_VALUES];
	u32 bigidvfs[MT6797_A72_HOTPLUG_BIGIDVFS_VALUES];
	bool valid;
};

struct mt6797_a72_hotplug_executor_controller {
	atomic_t consumed;
	atomic_t lifecycle;
};

#define MT6797_A72_HOTPLUG_EXECUTOR_CONTROLLER_INIT \
	{ .consumed = ATOMIC_INIT(0), \
	  .lifecycle = ATOMIC_INIT(MT6797_A72_HOTPLUG_LIFECYCLE_IDLE) }

struct mt6797_a72_hotplug_executor_request {
	unsigned int cpu;
	u32 members;
	u32 online_mask;
	u64 watchdog_identity;
	bool owner_parent_exact;
	bool watchdog_owned;
};

struct mt6797_a72_hotplug_executor_result {
	struct mt6797_a72_hotplug_readback baseline;
	struct mt6797_a72_hotplug_readback post_state;
	enum mt6797_a72_hotplug_executor_terminal terminal;
	enum mt6797_a72_hotplug_executor_stage last_stage;
	s32 stage_errno;
	s32 publication_errno;
	u64 watchdog_identity;
	u32 cpu_off_authorizations;
	u32 affinity_calls;
	u32 snapshots;
	u32 cpu8_callbacks;
	u32 proof_calls;
	u32 fail_calls;
	u32 checkpoints;
	u32 terminal_commits;
	bool attempted;
	bool owner_prepared;
	bool watchdog_validated;
	bool off_committed;
	bool off_proven;
	bool completed;
};

struct mt6797_a72_hotplug_executor_ops {
	int (*checkpoint)(void *context,
			  enum mt6797_a72_hotplug_executor_phase phase,
			  enum mt6797_a72_hotplug_executor_stage stage,
			  const struct mt6797_a72_hotplug_executor_result *result);
	int (*prepare_down)(void *context,
			    const struct mt6797_a72_hotplug_executor_request *request);
	int (*watchdog_validate)(void *context, u64 identity);
	int (*snapshot)(void *context,
			struct mt6797_a72_hotplug_readback *readback);
	int (*validate_down)(void *context, bool tasks_frozen,
			     bool cpu8_online, bool cpu9_online);
	int (*target_disable)(void *context, unsigned int cpu);
	int (*commit_off)(void *context, unsigned int cpu);
	int (*affinity_info)(void *context, unsigned int cpu,
			     unsigned int level);
	int (*cpu8_callback)(void *context, unsigned int cpu);
	int (*prove_off)(void *context,
			 const struct mt6797_a72_hotplug_executor_result *result);
	int (*complete_down)(void *context, bool cpu8_online,
			     bool cpu9_online);
	int (*fail_down)(void *context, int error);
	int (*terminal)(void *context,
			const struct mt6797_a72_hotplug_executor_result *result);
};

u32 mt6797_a72_hotplug_readback_mismatch(
	const struct mt6797_a72_hotplug_readback *baseline,
	const struct mt6797_a72_hotplug_readback *post_state);
bool mt6797_a72_hotplug_readback_proves_cpu9_off(
	const struct mt6797_a72_hotplug_readback *baseline,
	const struct mt6797_a72_hotplug_readback *post_state);
int mt6797_a72_hotplug_executor_preflight(
	struct mt6797_a72_hotplug_executor_controller *controller,
	const struct mt6797_a72_hotplug_executor_ops *ops, void *context,
	const struct mt6797_a72_hotplug_executor_request *request,
	struct mt6797_a72_hotplug_executor_result *result);
int mt6797_a72_hotplug_executor_validate(
	struct mt6797_a72_hotplug_executor_controller *controller,
	const struct mt6797_a72_hotplug_executor_ops *ops, void *context,
	bool tasks_frozen, bool cpu8_online, bool cpu9_online,
	struct mt6797_a72_hotplug_executor_result *result);
int mt6797_a72_hotplug_executor_disable(
	struct mt6797_a72_hotplug_executor_controller *controller,
	const struct mt6797_a72_hotplug_executor_ops *ops, void *context,
	unsigned int cpu,
	struct mt6797_a72_hotplug_executor_result *result);
int mt6797_a72_hotplug_executor_commit(
	struct mt6797_a72_hotplug_executor_controller *controller,
	const struct mt6797_a72_hotplug_executor_ops *ops, void *context,
	unsigned int cpu,
	struct mt6797_a72_hotplug_executor_result *result);
int mt6797_a72_hotplug_executor_target_returned(
	struct mt6797_a72_hotplug_executor_controller *controller,
	const struct mt6797_a72_hotplug_executor_ops *ops, void *context,
	int error, struct mt6797_a72_hotplug_executor_result *result);
int mt6797_a72_hotplug_executor_kill(
	struct mt6797_a72_hotplug_executor_controller *controller,
	const struct mt6797_a72_hotplug_executor_ops *ops, void *context,
	unsigned int cpu, bool target_dead, bool cpu8_online,
	bool cpu9_online, struct mt6797_a72_hotplug_executor_result *result);
int mt6797_a72_hotplug_executor_complete(
	struct mt6797_a72_hotplug_executor_controller *controller,
	const struct mt6797_a72_hotplug_executor_ops *ops, void *context,
	bool cpu8_online, bool cpu9_online,
	struct mt6797_a72_hotplug_executor_result *result);
int mt6797_a72_hotplug_executor_fail(
	struct mt6797_a72_hotplug_executor_controller *controller,
	const struct mt6797_a72_hotplug_executor_ops *ops, void *context,
	int error, struct mt6797_a72_hotplug_executor_result *result);

#endif /* __MT6797_A72_HOTPLUG_EXECUTOR_INTERNAL_H */
