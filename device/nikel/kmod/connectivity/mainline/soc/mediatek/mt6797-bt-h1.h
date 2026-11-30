/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MT6797_BT_H1_H
#define MT6797_BT_H1_H

#include <linux/regulator/consumer.h>
#include "mt6797-wmt-negotiate.h"

#define BT_H1_BUDGET_MS 12000U
/* Vendor WMT_LIB_RX_TIMEOUT; BT function-on alone can take ~830 ms. */
#define BT_H1_EXCHANGE_MS 2000U
#define BT_H1_STEPS 5U

/*
 * One bounded Bluetooth positive control on the negotiated full-mode session:
 * BT function on (WMT task 4), HCI Reset, Read Local Version and Read BD_ADDR
 * (task 0), then BT function off. The first failure stops the sequence and
 * retains every resource for reviewed recovery. VCN33-BT is switched off only
 * after a successful BT-off. No patch, calibration, sleep, wake or radio
 * setting command is sent.
 */
struct bt_h1_step {
	const char *name;
	unsigned int task;
	const unsigned char *command, *expected;
	unsigned int length, prefix, expected_length;
};

static const unsigned char bt_h1_on[] = { 0x01, 0x06, 0x02, 0x00, 0x00, 0x01 };
static const unsigned char bt_h1_off[] = { 0x01, 0x06, 0x02, 0x00, 0x00, 0x00 };
static const unsigned char bt_h1_func_event[] = { 0x02, 0x06, 0x01, 0x00, 0x00 };
static const unsigned char bt_h1_reset[] = { 0x01, 0x03, 0x0c, 0x00 };
static const unsigned char bt_h1_reset_event[] = {
	0x04, 0x0e, 0x04, 0x01, 0x03, 0x0c, 0x00,
};

static const unsigned char bt_h1_version[] = { 0x01, 0x01, 0x10, 0x00 };
static const unsigned char bt_h1_version_event[] = {
	0x04, 0x0e, 0x0c, 0x01, 0x01, 0x10, 0x00,
};

static const unsigned char bt_h1_bdaddr[] = { 0x01, 0x09, 0x10, 0x00 };
static const unsigned char bt_h1_bdaddr_event[] = {
	0x04, 0x0e, 0x0a, 0x01, 0x09, 0x10, 0x00,
};

static const struct bt_h1_step bt_h1_steps[BT_H1_STEPS] = {
	{ "bt-on", STP_FULL_TASK_WMT, bt_h1_on, bt_h1_func_event,
	  sizeof(bt_h1_on), sizeof(bt_h1_func_event), sizeof(bt_h1_func_event) },
	{ "hci-reset", STP_FULL_TASK_BT, bt_h1_reset, bt_h1_reset_event,
	  sizeof(bt_h1_reset), sizeof(bt_h1_reset_event), sizeof(bt_h1_reset_event) },
	/* Status zero, then HCI/LMP versions and manufacturer: 15 bytes. */
	{ "read-version", STP_FULL_TASK_BT, bt_h1_version, bt_h1_version_event,
	  sizeof(bt_h1_version), sizeof(bt_h1_version_event), 15 },
	/* Status zero, then the six-byte address: 13 bytes. */
	{ "read-bdaddr", STP_FULL_TASK_BT, bt_h1_bdaddr, bt_h1_bdaddr_event,
	  sizeof(bt_h1_bdaddr), sizeof(bt_h1_bdaddr_event), 13 },
	{ "bt-off", STP_FULL_TASK_WMT, bt_h1_off, bt_h1_func_event,
	  sizeof(bt_h1_off), sizeof(bt_h1_func_event), sizeof(bt_h1_func_event) },
};

/* Zeroed persistent CONSYS-owned storage; records survive for the log. */
struct mt6797_bt_h1 {
	struct mt6797_wmt_full_io io[BT_H1_STEPS];
	unsigned int completed;
	int attempted, regulator_on, result;
};

static unsigned long bt_h1_deadline(unsigned long budget)
{
	unsigned long end = jiffies + msecs_to_jiffies(BT_H1_EXCHANGE_MS);

	return time_before(budget, end) ? budget : end;
}

/* Caller holds the CONSYS lock and passes a negotiation that reached DONE. */
static int mt6797_bt_h1_once(struct mt6797_bt_h1 *bt,
			     struct mt6797_wmt_negotiate *n,
			     struct regulator *vcn33_bt)
{
	unsigned long budget;
	unsigned int i;
	int ret;

	if (!bt || !n || !vcn33_bt)
		return -EINVAL;
	if (bt->attempted)
		return -EALREADY;
	bt->attempted = 1;
	if (n->phase != WMT_PHASE_DONE || n->result || n->link.active) {
		ret = -EPROTO;
		goto out;
	}
	budget = jiffies + msecs_to_jiffies(BT_H1_BUDGET_MS);
	ret = regulator_is_enabled(vcn33_bt);
	if (ret < 0)
		goto out;
	/* nikel: VCN33 is a fixed always-on rail; balance the reference. */
	ret = regulator_set_voltage(vcn33_bt, 3300000, 3300000);
	if (ret)
		goto out;
	ret = regulator_enable(vcn33_bt);
	if (ret)
		goto out;
	bt->regulator_on = 1;
	for (i = 0; i < BT_H1_STEPS; i++) {
		const struct bt_h1_step *step = &bt_h1_steps[i];

		if (time_after_eq(jiffies, budget)) {
			ret = -ETIMEDOUT;
			goto out;
		}
		ret = mt6797_stp_task_prepare(&bt->io[i], n->first.btif,
					      n->first.irq, &n->link, step->task,
					      step->command, step->length,
					      step->expected, step->prefix,
					      step->expected_length,
					      bt_h1_deadline(budget));
		if (!ret)
			ret = mt6797_wmt_full_exchange(&bt->io[i]);
		if (ret)
			goto out;
		bt->completed = i + 1;
	}
	ret = regulator_disable(vcn33_bt);
	if (!ret)
		bt->regulator_on = 0;
out:
	bt->result = ret;
	return ret;
}

#endif
