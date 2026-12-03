// SPDX-License-Identifier: GPL-2.0
/*
 * nikel-hps policy engine.
 *
 * Hysteresis model:
 *   - balanced: promote one A72 after `up_samples` consecutive samples with
 *     the A53 clusters (CPU 0-7) at >= up_pct busy; demote one A72 after
 *     `down_samples` consecutive samples with total system busy <= down_pct.
 *     Demotion uses total system load, not A53 load, so a busy A72 is not
 *     thrown away just because the A53s are idle.
 *   - performance: keep both A72s online.
 *   - powersave: keep both A72s offline.
 *
 * Safety rails:
 *   - at most one core change per step,
 *   - `dwell_ms` between changes,
 *   - `offline_cooldown_ms` after an online before the next offline,
 *   - no more than `max_changes_per_min` actions in a rolling minute,
 *   - counters are reset on a mode change.
 */
#include <string.h>

#include "hps_policy.h"

#define HPS_WINDOW_MS 60000ULL

void hps_cfg_defaults(struct hps_cfg *c)
{
	memset(c, 0, sizeof(*c));
	c->enabled = 1;
	/*
	 * Safe default: a freshly built daemon only observes/logs until the
	 * user opts in with `nikel-hps set dry_run 0`.  gpu019 also installs
	 * a /vendor/etc/nikel-hps/nikel-hps.conf with dry_run=1.
	 */
	c->dry_run = 1;
	c->sample_ms = 1000;
	c->start_delay_s = 60;
	c->max_boot_wait_s = 300;
	c->up_pct = 75;
	c->down_pct = 15;
	c->up_samples = 3;
	c->down_samples = 20;
	c->dwell_ms = 5000;
	c->offline_cooldown_ms = 15000;
	c->max_changes_per_min = 6;
	c->a72_enabled = 1;
	c->status_interval_s = 5;
	c->log_actions = 1;
}

static int clamp_int(int v, int lo, int hi)
{
	if (v < lo)
		return lo;
	if (v > hi)
		return hi;
	return v;
}

void hps_cfg_validate(struct hps_cfg *c)
{
	c->enabled = !!c->enabled;
	c->dry_run = !!c->dry_run;
	c->a72_enabled = !!c->a72_enabled;
	c->log_actions = !!c->log_actions;

	c->sample_ms = clamp_int(c->sample_ms, 200, 10000);
	c->start_delay_s = clamp_int(c->start_delay_s, 0, 3600);
	c->max_boot_wait_s = clamp_int(c->max_boot_wait_s, 0, 86400);
	c->up_pct = clamp_int(c->up_pct, 10, 100);
	c->down_pct = clamp_int(c->down_pct, 0, 90);
	if (c->down_pct >= c->up_pct)
		c->down_pct = c->up_pct > 10 ? c->up_pct - 5 : 0;
	c->up_samples = clamp_int(c->up_samples, 1, 600);
	c->down_samples = clamp_int(c->down_samples, 1, 3600);
	c->dwell_ms = clamp_int(c->dwell_ms, 0, 600000);
	c->offline_cooldown_ms = clamp_int(c->offline_cooldown_ms, 0, 3600000);
	c->max_changes_per_min = clamp_int(c->max_changes_per_min, 0, 60);
	c->status_interval_s = clamp_int(c->status_interval_s, 1, 300);
}

int hps_mode_parse(const char *s)
{
	if (!s)
		return -1;
	if (!strcmp(s, "powersave") || !strcmp(s, "power") ||
	    !strcmp(s, "battery"))
		return HPS_MODE_POWERSAVE;
	if (!strcmp(s, "balanced") || !strcmp(s, "auto") ||
	    !strcmp(s, "normal"))
		return HPS_MODE_BALANCED;
	if (!strcmp(s, "performance") || !strcmp(s, "perf") ||
	    !strcmp(s, "boost"))
		return HPS_MODE_PERFORMANCE;
	return -1;
}

const char *hps_mode_name(int mode)
{
	switch (mode) {
	case HPS_MODE_POWERSAVE:
		return "powersave";
	case HPS_MODE_PERFORMANCE:
		return "performance";
	case HPS_MODE_BALANCED:
	default:
		return "balanced";
	}
}

static void reset_counters(struct hps_policy *p)
{
	p->high_count = 0;
	p->low_count = 0;
}

void hps_policy_reset(struct hps_policy *p)
{
	reset_counters(p);
	p->last_mode = -1;
	p->last_change_ms = 0;
	p->last_online_ms = 0;
	p->last_offline_ms = 0;
	memset(p->change_hist, 0, sizeof(p->change_hist));
	p->change_idx = 0;
	p->actions_total = 0;
}

void hps_policy_init(struct hps_policy *p, const struct hps_cfg *c)
{
	memset(p, 0, sizeof(*p));
	p->cfg = *c;
	hps_policy_reset(p);
}

void hps_policy_config(struct hps_policy *p, const struct hps_cfg *c)
{
	p->cfg = *c;
	/* A threshold change should not inherit a half-built decision. */
	reset_counters(p);
}

static unsigned int recent_changes(const struct hps_policy *p, uint64_t now)
{
	unsigned int n = 0;
	int i;

	for (i = 0; i < HPS_CHANGE_HISTORY; i++) {
		uint64_t t = p->change_hist[i];

		if (t && now >= t && now - t < HPS_WINDOW_MS)
			n++;
	}
	return n;
}

static void record_change(struct hps_policy *p, uint64_t now)
{
	p->change_hist[p->change_idx] = now;
	p->change_idx = (p->change_idx + 1) % HPS_CHANGE_HISTORY;
	p->last_change_ms = now;
	p->actions_total++;
}

static int rate_allowed(const struct hps_policy *p, uint64_t now)
{
	if (p->cfg.max_changes_per_min <= 0)
		return 1;
	return recent_changes(p, now) < (unsigned int)p->cfg.max_changes_per_min;
}

static int dwell_allowed(const struct hps_policy *p, uint64_t now)
{
	if (p->last_change_ms == 0)
		return 1;
	return now >= p->last_change_ms &&
	       now - p->last_change_ms >= (uint64_t)p->cfg.dwell_ms;
}

static int cooldown_allowed(const struct hps_policy *p, uint64_t now)
{
	if (p->last_online_ms == 0)
		return 1;
	return now >= p->last_online_ms &&
	       now - p->last_online_ms >=
		       (uint64_t)p->cfg.offline_cooldown_ms;
}

static int want_from_counters(const struct hps_policy *p, int online)
{
	if (p->high_count >= p->cfg.up_samples && online < HPS_MAX_A72)
		return online + 1;
	if (p->low_count >= p->cfg.down_samples && online > 0)
		return online - 1;
	return online;
}

struct hps_decision hps_policy_step(struct hps_policy *p,
				    const struct hps_obs *o)
{
	struct hps_decision d;
	int online = o->a72_online;
	int mode_changed;

	memset(&d, 0, sizeof(d));
	d.action = HPS_ACT_NONE;
	d.reason = "hold";
	d.want_a72 = online;
	d.blocked = 0;
	d.blocked_reason = "";

	if (online < 0)
		online = 0;
	if (online > HPS_MAX_A72)
		online = HPS_MAX_A72;
	d.want_a72 = online;

	if (!p->cfg.enabled || !o->enabled) {
		d.reason = "disabled";
		return d;
	}
	if (!p->cfg.a72_enabled) {
		d.reason = "a72-disabled";
		return d;
	}
	if (!o->a72_present) {
		d.reason = "a72-absent";
		return d;
	}

	mode_changed = (p->last_mode != o->mode);
	if (mode_changed) {
		reset_counters(p);
		p->last_mode = o->mode;
		/*
		 * A user mode change should take effect promptly.  Pretend the
		 * dwell has elapsed; rate limiting still applies.
		 */
		if (p->cfg.dwell_ms > 0 &&
		    p->last_change_ms != 0 &&
		    o->now_ms >= p->last_change_ms)
			p->last_change_ms =
				o->now_ms > (uint64_t)p->cfg.dwell_ms ?
				o->now_ms - (uint64_t)p->cfg.dwell_ms : 0;
	}

	switch (o->mode) {
	case HPS_MODE_POWERSAVE:
		d.want_a72 = 0;
		if (online > 0) {
			if (!dwell_allowed(p, o->now_ms)) {
				d.blocked = 1;
				d.blocked_reason = "dwell";
				d.reason = "want-offline";
				break;
			}
			if (!rate_allowed(p, o->now_ms)) {
				d.blocked = 1;
				d.blocked_reason = "rate";
				d.reason = "want-offline";
				break;
			}
			d.action = HPS_ACT_OFFLINE;
			d.reason = "powersave";
		} else {
			d.reason = "powersave-off";
		}
		break;

	case HPS_MODE_PERFORMANCE:
		d.want_a72 = HPS_MAX_A72;
		if (online < HPS_MAX_A72) {
			if (!dwell_allowed(p, o->now_ms)) {
				d.blocked = 1;
				d.blocked_reason = "dwell";
				d.reason = "want-online";
				break;
			}
			if (!rate_allowed(p, o->now_ms)) {
				d.blocked = 1;
				d.blocked_reason = "rate";
				d.reason = "want-online";
				break;
			}
			d.action = HPS_ACT_ONLINE;
			d.reason = "performance";
		} else {
			d.reason = "performance-on";
		}
		break;

	case HPS_MODE_BALANCED:
	default: {
		int high = 0, low = 0;

		if (o->a53_busy_pct >= p->cfg.up_pct)
			high = 1;
		else if (o->a53_busy_pct >= 0 &&
			 o->a53_busy_pct <= p->cfg.down_pct)
			low = 1;

		if (high) {
			p->high_count++;
			p->low_count = 0;
		} else if (low) {
			p->low_count++;
			p->high_count = 0;
		} else {
			/* Require consecutive samples, not a leaky average. */
			p->high_count = 0;
			p->low_count = 0;
		}

		d.high_count = p->high_count;
		d.low_count = p->low_count;
		d.want_a72 = want_from_counters(p, online);
		/* A busy A72 keeps itself online even if the A53s are idle. */
		if (p->low_count >= p->cfg.down_samples && online > 0 &&
		    o->sys_busy_pct >= 0 &&
		    o->sys_busy_pct > p->cfg.down_pct)
			d.want_a72 = online;

		if (p->high_count >= p->cfg.up_samples && online < HPS_MAX_A72) {
			d.reason = "a53-hot";
			if (!dwell_allowed(p, o->now_ms)) {
				d.blocked = 1;
				d.blocked_reason = "dwell";
				break;
			}
			if (!rate_allowed(p, o->now_ms)) {
				d.blocked = 1;
				d.blocked_reason = "rate";
				break;
			}
			d.action = HPS_ACT_ONLINE;
			d.reason = "a53-hot";
		} else if (p->low_count >= p->cfg.down_samples &&
			   online > 0) {
			/*
			 * Demote on total load so a busy A72 is kept even when
			 * the A53s are mostly idle.
			 */
			if (o->sys_busy_pct < 0 ||
			    o->sys_busy_pct > p->cfg.down_pct) {
				d.reason = "a72-in-use";
				p->low_count = 0;
				break;
			}
			d.reason = "system-cold";
			if (!dwell_allowed(p, o->now_ms)) {
				d.blocked = 1;
				d.blocked_reason = "dwell";
				break;
			}
			if (!cooldown_allowed(p, o->now_ms)) {
				d.blocked = 1;
				d.blocked_reason = "cooldown";
				break;
			}
			if (!rate_allowed(p, o->now_ms)) {
				d.blocked = 1;
				d.blocked_reason = "rate";
				break;
			}
			d.action = HPS_ACT_OFFLINE;
		} else {
			d.reason = "hold";
		}
		break;
	}
	}

	if (d.action == HPS_ACT_ONLINE) {
		record_change(p, o->now_ms);
		p->last_online_ms = o->now_ms;
		p->high_count = 0;
		p->low_count = 0;
		online++;
		d.reason = d.reason ? d.reason : "online";
	} else if (d.action == HPS_ACT_OFFLINE) {
		record_change(p, o->now_ms);
		p->last_offline_ms = o->now_ms;
		p->high_count = 0;
		p->low_count = 0;
		online--;
	}

	d.high_count = p->high_count;
	d.low_count = p->low_count;
	if (online < 0)
		online = 0;
	if (online > HPS_MAX_A72)
		online = HPS_MAX_A72;
	d.want_a72 = online;

	return d;
}
