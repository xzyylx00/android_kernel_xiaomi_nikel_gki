// SPDX-License-Identifier: GPL-2.0
/*
 * Host-side unit tests for the nikel-hps policy engine.  Built and run by
 * build-hps.sh; no device access.
 */
#include <stdio.h>
#include <string.h>

#include "hps_policy.h"

static int failures;

#define CHECK(cond, ...) do { \
	if (!(cond)) { \
		failures++; \
		printf("FAIL %s:%d: ", __FILE__, __LINE__); \
		printf(__VA_ARGS__); \
		printf("\n"); \
	} \
} while (0)

static struct hps_cfg base_cfg(void)
{
	struct hps_cfg c;

	hps_cfg_defaults(&c);
	c.start_delay_s = 0;
	c.max_boot_wait_s = 0;
	c.sample_ms = 1000;
	c.up_pct = 75;
	c.down_pct = 15;
	c.up_samples = 3;
	c.down_samples = 20;
	c.dwell_ms = 5000;
	c.offline_cooldown_ms = 15000;
	c.max_changes_per_min = 6;
	return c;
}

static struct hps_decision step(struct hps_policy *p, uint64_t now, int mode,
				int online, int a53, int sys)
{
	struct hps_obs o;

	memset(&o, 0, sizeof(o));
	o.now_ms = now;
	o.mode = mode;
	o.enabled = 1;
	o.a72_present = 1;
	o.a72_online = online;
	o.a53_busy_pct = a53;
	o.sys_busy_pct = sys;
	return hps_policy_step(p, &o);
}

static void test_cfg_defaults(void)
{
	struct hps_cfg c = base_cfg();

	hps_cfg_validate(&c);
	CHECK(c.down_pct < c.up_pct, "down %d must be below up %d",
	      c.down_pct, c.up_pct);

	c.up_pct = 10;
	c.down_pct = 90;
	hps_cfg_validate(&c);
	CHECK(c.down_pct < c.up_pct, "down repaired (%d/%d)",
	      c.down_pct, c.up_pct);

	c.sample_ms = 1;
	hps_cfg_validate(&c);
	CHECK(c.sample_ms == 200, "sample_ms clamped to 200, got %d",
	      c.sample_ms);

	CHECK(hps_mode_parse("powersave") == HPS_MODE_POWERSAVE, "powersave");
	CHECK(hps_mode_parse("balanced") == HPS_MODE_BALANCED, "balanced");
	CHECK(hps_mode_parse("performance") == HPS_MODE_PERFORMANCE,
	      "performance");
	CHECK(hps_mode_parse("warp") < 0, "invalid mode rejected");
}

static void test_balanced_promote(void)
{
	struct hps_cfg c = base_cfg();
	struct hps_policy p;
	struct hps_decision d;
	uint64_t t = 1000;

	hps_policy_init(&p, &c);

	d = step(&p, t, HPS_MODE_BALANCED, 0, 90, 90);
	CHECK(d.action == HPS_ACT_NONE && d.high_count == 1,
	      "sample1 high=%d action=%d", d.high_count, d.action);

	t += 1000;
	d = step(&p, t, HPS_MODE_BALANCED, 0, 90, 90);
	CHECK(d.action == HPS_ACT_NONE && d.high_count == 2,
	      "sample2 high=%d action=%d", d.high_count, d.action);

	t += 1000;
	d = step(&p, t, HPS_MODE_BALANCED, 0, 90, 90);
	CHECK(d.action == HPS_ACT_ONLINE, "sample3 action=%d", d.action);
	CHECK(d.want_a72 == 1, "want after online=%d", d.want_a72);

	/* Dwell holds off the second core. */
	d = step(&p, t + 1000, HPS_MODE_BALANCED, 1, 90, 90);
	CHECK(d.action == HPS_ACT_NONE && d.high_count == 1,
	      "high 1 after online, action=%d high=%d", d.action,
	      d.high_count);

	d = step(&p, t + 2000, HPS_MODE_BALANCED, 1, 90, 90);
	CHECK(d.action == HPS_ACT_NONE && d.high_count == 2,
	      "high 2 after online, action=%d high=%d", d.action,
	      d.high_count);

	d = step(&p, t + 3000, HPS_MODE_BALANCED, 1, 90, 90);
	CHECK(d.action == HPS_ACT_NONE,
	      "dwell should hold, action=%d", d.action);
	CHECK(d.blocked && !strcmp(d.blocked_reason, "dwell"),
	      "blocked=%d reason=%s", d.blocked, d.blocked_reason);

	d = step(&p, t + 5000, HPS_MODE_BALANCED, 1, 90, 90);
	CHECK(d.action == HPS_ACT_ONLINE,
	      "second core after dwell, action=%d", d.action);
}

static void test_balanced_consecutive(void)
{
	struct hps_cfg c = base_cfg();
	struct hps_policy p;
	struct hps_decision d;
	uint64_t t = 1000;

	hps_policy_init(&p, &c);
	step(&p, t, HPS_MODE_BALANCED, 0, 90, 90);
	t += 1000;
	step(&p, t, HPS_MODE_BALANCED, 0, 90, 90);
	t += 1000;
	/* Medium sample resets both counters. */
	d = step(&p, t, HPS_MODE_BALANCED, 0, 50, 50);
	CHECK(d.high_count == 0 && d.low_count == 0,
	      "medium resets counters (%d/%d)", d.high_count, d.low_count);

	t += 1000;
	d = step(&p, t, HPS_MODE_BALANCED, 0, 90, 90);
	CHECK(d.action == HPS_ACT_NONE && d.high_count == 1,
	      "restart counter, action=%d high=%d", d.action, d.high_count);
}

static void test_balanced_demote(void)
{
	struct hps_cfg c = base_cfg();
	struct hps_policy p;
	struct hps_decision d;
	uint64_t t = 1000;
	int i;

	hps_policy_init(&p, &c);
	for (i = 1; i <= 19; i++) {
		d = step(&p, t, HPS_MODE_BALANCED, 2, 5, 5);
		CHECK(d.action == HPS_ACT_NONE, "early demote at %d", i);
		t += 1000;
	}
	d = step(&p, t, HPS_MODE_BALANCED, 2, 5, 5);
	CHECK(d.action == HPS_ACT_OFFLINE, "demote at sample 20, action=%d",
	      d.action);
	/* Dwell blocks the second offline. */
	t += 1000;
	d = step(&p, t, HPS_MODE_BALANCED, 1, 5, 5);
	CHECK(d.action == HPS_ACT_NONE, "second offline after dwell");
}

static void test_busy_a72_kept(void)
{
	struct hps_cfg c = base_cfg();
	struct hps_policy p;
	struct hps_decision d;
	uint64_t t = 1000;
	int i;

	hps_policy_init(&p, &c);
	for (i = 0; i < 25; i++) {
		d = step(&p, t, HPS_MODE_BALANCED, 2, 5, 80);
		CHECK(d.action == HPS_ACT_NONE,
		      "busy A72 demoted at sample %d (action=%d)", i,
		      d.action);
		t += 1000;
	}
	CHECK(d.want_a72 == 2, "want should stay 2, got %d", d.want_a72);
}

static void test_performance(void)
{
	struct hps_cfg c = base_cfg();
	struct hps_policy p;
	struct hps_decision d;

	hps_policy_init(&p, &c);
	d = step(&p, 1000, HPS_MODE_PERFORMANCE, 0, 0, 0);
	CHECK(d.action == HPS_ACT_ONLINE, "perf first online, action=%d",
	      d.action);
	d = step(&p, 2000, HPS_MODE_PERFORMANCE, 1, 0, 0);
	CHECK(d.action == HPS_ACT_NONE && d.blocked,
	      "perf dwell, action=%d blocked=%d", d.action, d.blocked);
	d = step(&p, 7000, HPS_MODE_PERFORMANCE, 1, 0, 0);
	CHECK(d.action == HPS_ACT_ONLINE, "perf second online, action=%d",
	      d.action);
	d = step(&p, 9000, HPS_MODE_PERFORMANCE, 2, 0, 0);
	CHECK(d.action == HPS_ACT_NONE, "perf holds 2, action=%d", d.action);
}

static void test_powersave(void)
{
	struct hps_cfg c = base_cfg();
	struct hps_policy p;
	struct hps_decision d;

	hps_policy_init(&p, &c);
	d = step(&p, 1000, HPS_MODE_POWERSAVE, 2, 99, 99);
	CHECK(d.action == HPS_ACT_OFFLINE, "powersave offline, action=%d",
	      d.action);
	d = step(&p, 2000, HPS_MODE_POWERSAVE, 1, 99, 99);
	CHECK(d.action == HPS_ACT_NONE && d.blocked,
	      "powersave dwell, action=%d", d.action);
	d = step(&p, 7000, HPS_MODE_POWERSAVE, 1, 99, 99);
	CHECK(d.action == HPS_ACT_OFFLINE, "powersave second offline, action=%d",
	      d.action);
	d = step(&p, 9000, HPS_MODE_POWERSAVE, 0, 99, 99);
	CHECK(d.action == HPS_ACT_NONE, "powersave holds 0, action=%d",
	      d.action);
}

static void test_rate_limit(void)
{
	struct hps_cfg c = base_cfg();

	c.max_changes_per_min = 1;
	c.dwell_ms = 0;

	struct hps_policy p;
	struct hps_decision d;

	hps_policy_init(&p, &c);
	d = step(&p, 1000, HPS_MODE_PERFORMANCE, 0, 0, 0);
	CHECK(d.action == HPS_ACT_ONLINE, "rate first action=%d", d.action);

	/* Mode change must not bypass the rolling-minute limit. */
	d = step(&p, 2000, HPS_MODE_POWERSAVE, 2, 0, 0);
	CHECK(d.action == HPS_ACT_NONE && d.blocked &&
	      !strcmp(d.blocked_reason, "rate"),
	      "rate blocked action=%d blocked=%d reason=%s", d.action,
	      d.blocked, d.blocked_reason);
}

static void test_absent_and_disabled(void)
{
	struct hps_cfg c = base_cfg();
	struct hps_policy p;
	struct hps_obs o;
	struct hps_decision d;

	hps_policy_init(&p, &c);
	memset(&o, 0, sizeof(o));
	o.now_ms = 1000;
	o.mode = HPS_MODE_PERFORMANCE;
	o.enabled = 1;
	o.a72_present = 0;
	o.a72_online = 0;
	o.a53_busy_pct = o.sys_busy_pct = 90;
	d = hps_policy_step(&p, &o);
	CHECK(d.action == HPS_ACT_NONE && !strcmp(d.reason, "a72-absent"),
	      "absent reason=%s", d.reason);

	c.a72_enabled = 0;
	hps_policy_init(&p, &c);
	o.a72_present = 1;
	d = hps_policy_step(&p, &o);
	CHECK(d.action == HPS_ACT_NONE && !strcmp(d.reason, "a72-disabled"),
	      "disabled reason=%s", d.reason);

	c.a72_enabled = 1;
	c.enabled = 0;
	hps_policy_init(&p, &c);
	d = hps_policy_step(&p, &o);
	CHECK(d.action == HPS_ACT_NONE && !strcmp(d.reason, "disabled"),
	      "global disabled reason=%s", d.reason);
}

int main(void)
{
	test_cfg_defaults();
	test_balanced_promote();
	test_balanced_consecutive();
	test_balanced_demote();
	test_busy_a72_kept();
	test_performance();
	test_powersave();
	test_rate_limit();
	test_absent_and_disabled();

	if (failures) {
		printf("hps policy tests: %d failure(s)\n", failures);
		return 1;
	}
	printf("hps policy tests: all passed\n");
	return 0;
}
