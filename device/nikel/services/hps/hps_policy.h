/* SPDX-License-Identifier: GPL-2.0 */
/*
 * nikel-hps policy engine (pure, no syscalls).
 *
 * The policy only decides whether one A72 (CPU 8/9) should be brought
 * online or offline.  All A53 cores are left alone: the vendor 3.18 HPS
 * uses little_num_base_perf_serv = 4 and never offlines CPU 0, and this
 * port has no per-cluster DVFS, so A53 hotplug would only add latency.
 */
#ifndef NIKEL_HPS_POLICY_H
#define NIKEL_HPS_POLICY_H

#include <stdint.h>

#define HPS_CHANGE_HISTORY 64
#define HPS_MAX_A72 2

enum hps_mode {
	HPS_MODE_POWERSAVE = 0,
	HPS_MODE_BALANCED = 1,
	HPS_MODE_PERFORMANCE = 2,
};

enum hps_action {
	HPS_ACT_OFFLINE = -1,
	HPS_ACT_NONE = 0,
	HPS_ACT_ONLINE = 1,
};

struct hps_cfg {
	int enabled;
	int dry_run;
	int sample_ms;
	int start_delay_s;
	int max_boot_wait_s;
	int up_pct;
	int down_pct;
	int up_samples;
	int down_samples;
	int dwell_ms;
	int offline_cooldown_ms;
	int max_changes_per_min;
	int a72_enabled;
	int status_interval_s;
	int log_actions;
};

struct hps_policy {
	struct hps_cfg cfg;
	int last_mode;
	int high_count;
	int low_count;
	uint64_t last_change_ms;
	uint64_t last_online_ms;
	uint64_t last_offline_ms;
	uint64_t change_hist[HPS_CHANGE_HISTORY];
	int change_idx;
	unsigned long actions_total;
};

struct hps_obs {
	uint64_t now_ms;
	int mode;
	int enabled;
	int a72_present;
	int a72_online;
	int a53_busy_pct;	/* -1 = unknown / no delta yet */
	int sys_busy_pct;	/* -1 = unknown / no delta yet */
};

struct hps_decision {
	int action;		/* enum hps_action */
	int want_a72;		/* target after pending hysteresis */
	const char *reason;	/* short reason for the decision */
	int high_count;
	int low_count;
	int blocked;		/* true if an action is wanted but held back */
	const char *blocked_reason;
};

void hps_cfg_defaults(struct hps_cfg *c);
void hps_cfg_validate(struct hps_cfg *c);
int hps_mode_parse(const char *s);
const char *hps_mode_name(int mode);

void hps_policy_init(struct hps_policy *p, const struct hps_cfg *c);
void hps_policy_config(struct hps_policy *p, const struct hps_cfg *c);
void hps_policy_reset(struct hps_policy *p);
struct hps_decision hps_policy_step(struct hps_policy *p,
				    const struct hps_obs *o);

#endif /* NIKEL_HPS_POLICY_H */
