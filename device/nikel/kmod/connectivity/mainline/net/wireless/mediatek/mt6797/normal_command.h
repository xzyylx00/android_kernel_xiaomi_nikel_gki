/* SPDX-License-Identifier: GPL-2.0-only */
/* Original bounded normal-command helpers; see NORMAL_COMMAND.md. */
#ifndef GEMINI_NORMAL_COMMAND_H
#define GEMINI_NORMAL_COMMAND_H
#include "hif_command.h"

#define MT6797_NORMAL_CAP_BYTES 124U
#define MT6797_NORMAL_NVRAM_BYTES 520U

enum mt6797_normal_kind { MT6797_NORMAL_CAPABILITY, MT6797_NORMAL_NVRAM };
/* Selected configuration sets and the bounded passive-scan command owner. */
enum mt6797_normal_config_kind {
	MT6797_NORMAL_SCAN_V2 = 0x03,
	MT6797_NORMAL_SCAN_BROADCAST = 0x0a,
	MT6797_NORMAL_BSS_ACTIVE = 0x11,
	MT6797_NORMAL_SCAN_CANCEL = 0x1b,
	MT6797_NORMAL_DOMAIN = 0x0f,
	MT6797_NORMAL_TX_PWR = 0x24,
	MT6797_NORMAL_EDGE_2G = 0x36,
	MT6797_NORMAL_TX_CTRL = 0x38,
	MT6797_NORMAL_EDGE_5G = 0x40,
	MT6797_NORMAL_CHANNEL_OFFSET = 0x41,
	MT6797_NORMAL_AC_PWR = 0x42,
	MT6797_NORMAL_RSSI = 0x43,
	MT6797_NORMAL_NVRAM_SETTINGS = 0x48,
	MT6797_NORMAL_COUNTRY_POWER = 0x49,
};
enum mt6797_normal_phase {
	MT6797_NORMAL_COLD, MT6797_NORMAL_IDLE, MT6797_NORMAL_CAP_TX,
	MT6797_NORMAL_CAP_WAIT, MT6797_NORMAL_CAP_RECEIVED,
	MT6797_NORMAL_CONFIG_TX,
	MT6797_NORMAL_NVRAM_TX, MT6797_NORMAL_NVRAM_SUBMITTED,
	MT6797_NORMAL_FAILED,
};

struct mt6797_normal_transaction {
	enum mt6797_normal_phase phase, config_return_phase;
	unsigned int tc4_limit, tc4_free, expected_sequence;
	unsigned int tc4_pending_cpu, tc4_pending_ffa;
	/* Shared adapter-session history, including INIT. Never cleared here. */
	unsigned char *used_sequences;
};

struct mt6797_normal_release {
	unsigned int released_pages, tc4_free, pending_cpu, pending_ffa;
};

/* No MAC, date string or raw event is copied into this result. */
struct mt6797_normal_capability {
	unsigned int product, firmware_own, firmware_peer;
	unsigned int hw_5g_disabled, eeprom_used, rf_cal_fail, bb_cal_fail;
};

static inline unsigned int mt6797_normal_le16(const unsigned char *p)
{
	return (unsigned int)p[0] | ((unsigned int)p[1] << 8);
}

static inline int mt6797_normal_abort(struct mt6797_normal_transaction *t)
{
	if (!t)
		return -EINVAL;
	t->phase = MT6797_NORMAL_FAILED;
	return -EIO;
}

/* Only the actual post-START resource owner may supply these normal-TC4 facts.
 * No default quota, hardware reset or INIT-credit reuse is provided.
 * history must cover 32 bytes and outlive this serialized bounded transaction.
 */
static inline int
mt6797_normal_admit(struct mt6797_normal_transaction *t, unsigned int limit,
		    unsigned int available, unsigned char *history)
{
	if (!t)
		return -EINVAL;
	if (t->phase != MT6797_NORMAL_COLD)
		return mt6797_normal_abort(t);
	if (!history || !limit || limit > 0xffffU || available > limit)
		return -EINVAL;
	t->tc4_limit = limit;
	t->tc4_free = available;
	t->tc4_pending_cpu = 0;
	t->tc4_pending_ffa = 0;
	t->used_sequences = history;
	t->phase = MT6797_NORMAL_IDLE;
	return 0;
}

/* Caller supplies one fresh, complete consumable WTQCR0..7 snapshot under
 * the same exclusive owner as command submission. Only CPU/TC4 and FFA are
 * attributable here. Source nicTxCalculateResource retains both independently;
 * release their minimum, without speculative extra-TX completion or reset.
 * No pages beyond the current debit may enter either pending counter.
 */
static inline int
mt6797_normal_reconcile(struct mt6797_normal_transaction *t,
			const unsigned int *words,
			struct mt6797_normal_release *result)
{
	unsigned int i, debt, cpu, ffa, released;

	if (result)
		*result = (struct mt6797_normal_release){0};
	if (!t || !words || !result)
		return -EINVAL;
	if ((t->phase != MT6797_NORMAL_CAP_RECEIVED &&
	     t->phase != MT6797_NORMAL_NVRAM_SUBMITTED) ||
	    !t->used_sequences || !t->tc4_limit || t->tc4_limit > 0xffffU ||
	    t->tc4_free > t->tc4_limit)
		return mt6797_normal_abort(t);
	debt = t->tc4_limit - t->tc4_free;
	if (t->tc4_pending_cpu > debt || t->tc4_pending_ffa > debt)
		return mt6797_normal_abort(t);
	for (i = 0; i < 7; i++)
		if (words[i])
			return mt6797_normal_abort(t);
	cpu = words[7] >> 16;
	ffa = words[7] & 0xffffU;
	if (cpu > debt - t->tc4_pending_cpu ||
	    ffa > debt - t->tc4_pending_ffa)
		return mt6797_normal_abort(t);
	cpu += t->tc4_pending_cpu;
	ffa += t->tc4_pending_ffa;
	released = cpu < ffa ? cpu : ffa;
	t->tc4_free += released;
	t->tc4_pending_cpu = cpu - released;
	t->tc4_pending_ffa = ffa - released;
	result->released_pages = released;
	result->tc4_free = t->tc4_free;
	result->pending_cpu = t->tc4_pending_cpu;
	result->pending_ffa = t->tc4_pending_ffa;
	return 0;
}

/* Shared normal-TC4 framing and debit. Callers validate phase and payload
 * contract first. A transport failure never refunds this debit.
 */
static inline int
mt6797_normal_encode(struct mt6797_normal_transaction *t,
		     unsigned int cid, unsigned int is_set,
		     unsigned int sequence, const unsigned char *payload,
		     size_t payload_bytes, size_t bytes,
		     enum mt6797_normal_phase tx_phase,
		     unsigned char *output, size_t capacity,
		     struct mt6797_hif_command *command)
{
	struct mt6797_hif_command encoded;
	size_t i;
	unsigned int pages;
	int error;

	if (command)
		*command = (struct mt6797_hif_command){0};
	if (!t || !output || !command)
		return -EINVAL;
	if (!t->used_sequences || !t->tc4_limit || t->tc4_limit > 0xffffU ||
	    t->tc4_free > t->tc4_limit)
		return mt6797_normal_abort(t);
	if (bytes < 8 || payload_bytes > bytes - 8 ||
	    (payload_bytes && !payload) || cid > 255 || is_set > 1)
		return -EINVAL;
	if (sequence > 255)
		return -EINVAL;
	if (t->used_sequences[sequence / 8] & (1U << (sequence % 8)))
		return mt6797_normal_abort(t);
	error = mt6797_hif_encode_command(0x34, MT6797_HIF_WRITE,
					  MT6797_HIF_PIO_ONLY, bytes, capacity,
					  &encoded);
	if (error)
		return error;
	/* No separate TX descriptor or HIF padding charge. */
	pages = (unsigned int)((bytes + 127) / 128);
	if (t->tc4_free < pages)
		return -ENOSPC;
	for (i = 0; i < encoded.transfer_bytes; i++)
		output[i] = 0;
	output[0] = (unsigned char)bytes;
	output[1] = (unsigned char)(bytes >> 8);
	output[3] = 0x80;
	output[4] = (unsigned char)cid;
	output[5] = 0xa0;
	output[6] = (unsigned char)is_set;
	output[7] = (unsigned char)sequence;
	for (i = 0; i < payload_bytes; i++)
		output[8 + i] = payload[i];
	t->tc4_free -= pages;
	t->used_sequences[sequence / 8] |= (unsigned char)(1U << (sequence % 8));
	t->expected_sequence = sequence;
	t->phase = tx_phase;
	*command = encoded;
	return 0;
}

/* Distinct immutable payload, output and state storage. No output bytes are
 * changed on refusal. CAP's unused request tail and HIF padding are zero.
 */
static inline int
mt6797_normal_prepare(struct mt6797_normal_transaction *t,
		      enum mt6797_normal_kind kind, unsigned int sequence,
		      const unsigned char *payload, size_t payload_bytes,
		      unsigned char *output, size_t capacity,
		      struct mt6797_hif_command *command)
{
	if (command)
		*command = (struct mt6797_hif_command){0};
	if (!t || !output || !command)
		return -EINVAL;
	if (kind == MT6797_NORMAL_CAPABILITY) {
		if (t->phase != MT6797_NORMAL_IDLE)
			return mt6797_normal_abort(t);
		if (payload || payload_bytes)
			return -EINVAL;
		return mt6797_normal_encode(t, 0x80, 0, sequence,
			NULL, 0, MT6797_NORMAL_CAP_BYTES, MT6797_NORMAL_CAP_TX,
			output, capacity, command);
	}
	if (kind == MT6797_NORMAL_NVRAM) {
		if (t->phase != MT6797_NORMAL_CAP_RECEIVED)
			return mt6797_normal_abort(t);
		if (!payload || payload_bytes != 512)
			return -EINVAL;
		return mt6797_normal_encode(t, 0x48, 1, sequence,
			payload, payload_bytes, MT6797_NORMAL_NVRAM_BYTES,
			MT6797_NORMAL_NVRAM_TX, output, capacity, command);
	}
	return -EINVAL;
}

/* Read-only scan diagnostic: exactly two ordinary firmware RAM words.
 * Role 0 is the completed tuning band cache; role 1 contains requested channel
 * metadata. No hardware, special command prefix or arbitrary address is admitted.
 */
static inline unsigned int mt6797_scan_tuning_address(unsigned int role)
{
	return role == 0 ? 0xf006c040U : role == 1 ? 0xf006bf7cU : 0;
}

static inline int
mt6797_normal_prepare_scan_tuning(struct mt6797_normal_transaction *t,
				  unsigned int role, unsigned int sequence,
				  unsigned char *output, size_t capacity,
				  struct mt6797_hif_command *command)
{
	unsigned int address = mt6797_scan_tuning_address(role);
	unsigned char payload[8] = {0};
	int error;

	if (!t || !command || !output)
		return -EINVAL;
	*command = (struct mt6797_hif_command){0};
	if (!address)
		return -EINVAL;
	if (t->phase != MT6797_NORMAL_NVRAM_SUBMITTED)
		return mt6797_normal_abort(t);
	payload[0] = (unsigned char)address;
	payload[1] = (unsigned char)(address >> 8);
	payload[2] = (unsigned char)(address >> 16);
	payload[3] = (unsigned char)(address >> 24);
	error = mt6797_normal_encode(t, 0xc0, 0, sequence, payload, 8, 16,
				     MT6797_NORMAL_CONFIG_TX, output, capacity, command);
	if (!error)
		t->config_return_phase = MT6797_NORMAL_NVRAM_SUBMITTED;
	return error;
}

/* Caller owns the single outstanding query and retires it on any error.
 * Matching a reply does not refund TC4 credit or authorize another lifetime.
 */
static inline int
mt6797_scan_tuning_reply(const unsigned char *packet, size_t bytes,
			 unsigned int role, unsigned int sequence,
			 unsigned int *value)
{
	unsigned int address = mt6797_scan_tuning_address(role);
	unsigned int reflected;

	if (!packet || !value || !address || sequence > 255)
		return -EINVAL;
	*value = 0;
	if (bytes != 16 || mt6797_normal_le16(packet) != 16 ||
	    mt6797_normal_le16(packet + 2) != 0xe000 || packet[4] != 5 ||
	    packet[5] != sequence)
		return -EPROTO;
	reflected = (unsigned int)packet[8] | ((unsigned int)packet[9] << 8) |
		((unsigned int)packet[10] << 16) | ((unsigned int)packet[11] << 24);
	if (reflected != address)
		return -EPROTO;
	*value = (unsigned int)packet[12] | ((unsigned int)packet[13] << 8) |
		((unsigned int)packet[14] << 16) | ((unsigned int)packet[15] << 24);
	return 0;
}

/* Selected no-reply configuration commands. The caller owns their order,
 * payload content, regulatory policy and calibration provenance.
 */
static inline int
mt6797_normal_prepare_config(struct mt6797_normal_transaction *t,
			     enum mt6797_normal_config_kind kind,
			     unsigned int sequence,
			     const unsigned char *payload,
			     size_t payload_bytes, unsigned char *output,
			     size_t capacity,
			     struct mt6797_hif_command *command)
{
	enum mt6797_normal_phase previous, tx_phase;
	size_t required;
	int error;

	if (command)
		*command = (struct mt6797_hif_command){0};
	if (!t || !output || !command)
		return -EINVAL;
	previous = t->phase;
	if (previous != MT6797_NORMAL_CAP_RECEIVED &&
	    previous != MT6797_NORMAL_NVRAM_SUBMITTED)
		return mt6797_normal_abort(t);
	/* After the immutable record, admit regulatory updates and the
	 * bounded scan owner only. Never replay manufacture data.
	 */
	if (previous == MT6797_NORMAL_NVRAM_SUBMITTED &&
	    kind != MT6797_NORMAL_DOMAIN && kind != MT6797_NORMAL_TX_CTRL &&
	    kind != MT6797_NORMAL_SCAN_V2 && kind != MT6797_NORMAL_BSS_ACTIVE &&
	    kind != MT6797_NORMAL_SCAN_CANCEL &&
	    kind != MT6797_NORMAL_SCAN_BROADCAST)
		return mt6797_normal_abort(t);
	if (!payload)
		return -EINVAL;
	if ((kind == MT6797_NORMAL_SCAN_V2 || kind == MT6797_NORMAL_BSS_ACTIVE ||
	     kind == MT6797_NORMAL_SCAN_CANCEL ||
	     kind == MT6797_NORMAL_SCAN_BROADCAST) &&
	    previous != MT6797_NORMAL_NVRAM_SUBMITTED)
		return mt6797_normal_abort(t);
	switch (kind) {
	case MT6797_NORMAL_SCAN_BROADCAST:
		/* Only the source-defined broadcast request for this scan owner. */
		if (payload_bytes != 4 || payload[0] != 8 || payload[1] ||
		    payload[2] || payload[3])
			return -EINVAL;
		required = 4;
		break;
	case MT6797_NORMAL_SCAN_V2:
		required = 226;
		break;
	case MT6797_NORMAL_BSS_ACTIVE:
		required = 12;
		break;
	case MT6797_NORMAL_SCAN_CANCEL:
		required = 4;
		break;
	case MT6797_NORMAL_DOMAIN:
		required = 56;
		break;
	case MT6797_NORMAL_TX_PWR:
		required = 40;
		break;
	case MT6797_NORMAL_EDGE_2G:
	case MT6797_NORMAL_EDGE_5G:
		required = 4;
		break;
	case MT6797_NORMAL_CHANNEL_OFFSET:
	case MT6797_NORMAL_AC_PWR:
		required = 12;
		break;
	case MT6797_NORMAL_TX_CTRL:
		required = 32;
		break;
	case MT6797_NORMAL_NVRAM_SETTINGS:
		required = 512;
		break;
	case MT6797_NORMAL_RSSI:
		required = 2;
		break;
	case MT6797_NORMAL_COUNTRY_POWER:
		if (payload_bytes < 16 || payload_bytes > 528 ||
		    (payload_bytes - 16) % 8)
			return -EINVAL;
		required = payload_bytes;
		break;
	default:
		return -EINVAL;
	}
	if (payload_bytes != required)
		return -EINVAL;
	tx_phase = kind == MT6797_NORMAL_NVRAM_SETTINGS ?
		MT6797_NORMAL_NVRAM_TX : MT6797_NORMAL_CONFIG_TX;
	error = mt6797_normal_encode(t, kind, 1, sequence, payload,
				     payload_bytes, 8 + payload_bytes, tx_phase,
		output, capacity, command);
	if (!error)
		t->config_return_phase = previous;
	return error;
}

/* Feedback from the actual ordered transport. Failure may have side effects. */
static inline int
mt6797_normal_submitted(struct mt6797_normal_transaction *t, int transport_error)
{
	if (!t)
		return -EINVAL;
	if (transport_error)
		return mt6797_normal_abort(t);
	if (t->phase == MT6797_NORMAL_CAP_TX)
		t->phase = MT6797_NORMAL_CAP_WAIT;
	else if (t->phase == MT6797_NORMAL_CONFIG_TX) {
		if (t->config_return_phase != MT6797_NORMAL_CAP_RECEIVED &&
		    t->config_return_phase != MT6797_NORMAL_NVRAM_SUBMITTED)
			return mt6797_normal_abort(t);
		t->phase = t->config_return_phase;
	} else if (t->phase == MT6797_NORMAL_NVRAM_TX)
		t->phase = MT6797_NORMAL_NVRAM_SUBMITTED;
	else
		return mt6797_normal_abort(t);
	return 0;
}

/* Caller supplies the logical port-1 length obtained via proper WRPLR access.
 * Extra four RX bytes are staging only. Zero means pending, never a reply.
 */
static inline int
mt6797_normal_reply_span(struct mt6797_normal_transaction *t,
			 unsigned int reported_length, size_t capacity,
			 struct mt6797_hif_command *span)
{
	int error;

	if (span)
		*span = (struct mt6797_hif_command){0};
	if (!t)
		return -EINVAL;
	if (t->phase != MT6797_NORMAL_CAP_WAIT || !span)
		return mt6797_normal_abort(t);
	if (!reported_length)
		return -EAGAIN;
	if (reported_length != MT6797_NORMAL_CAP_BYTES)
		return mt6797_normal_abort(t);
	error = mt6797_hif_encode_command(0x54, MT6797_HIF_READ,
					  MT6797_HIF_PIO_ONLY,
					  MT6797_NORMAL_CAP_BYTES + 4,
					  capacity, span);
	if (error)
		mt6797_normal_abort(t);
	return error;
}

/* Exact logical event only; no response-status byte is defined for capability.
 * RF/BB failure flags are observations, not packet-validation failures or proof
 * of calibration. Reserved bytes/MAC/date remain unexported and uninterpreted.
 */
static inline int
mt6797_normal_accept_capability(struct mt6797_normal_transaction *t,
				const unsigned char *packet, size_t bytes,
				struct mt6797_normal_capability *result)
{
	if (result)
		*result = (struct mt6797_normal_capability){0};
	if (!t)
		return -EINVAL;
	if (t->phase != MT6797_NORMAL_CAP_WAIT || !packet || !result ||
	    bytes != MT6797_NORMAL_CAP_BYTES ||
	    mt6797_normal_le16(packet) != MT6797_NORMAL_CAP_BYTES ||
	    mt6797_normal_le16(packet + 2) != 0xe000 || packet[4] != 1 ||
	    t->expected_sequence > 255 || packet[5] != t->expected_sequence)
		return mt6797_normal_abort(t);
	result->product = mt6797_normal_le16(packet + 8);
	result->firmware_own = mt6797_normal_le16(packet + 10);
	result->firmware_peer = mt6797_normal_le16(packet + 12);
	result->hw_5g_disabled = packet[14];
	result->eeprom_used = packet[15];
	result->rf_cal_fail = packet[26];
	result->bb_cal_fail = packet[27];
	t->phase = MT6797_NORMAL_CAP_RECEIVED;
	return 0;
}
#endif
