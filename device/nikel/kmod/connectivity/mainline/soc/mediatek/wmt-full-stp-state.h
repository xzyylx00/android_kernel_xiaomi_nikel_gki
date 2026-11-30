/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GEMINI_WMT_FULL_STP_STATE_H
#define GEMINI_WMT_FULL_STP_STATE_H
#include "wmt-full-stp.h"
#include "stp-full-task.h"

/*
 * Single command client over one shared link: one outstanding command on one
 * ordinary task at a time. No queue, retransmission or long-lived client.
 */
struct wmt_full_state {
	struct stp_full_link transport;
	unsigned int active, sent_sequence, acknowledged, event_seen;
};

static inline void wmt_full_state_init(struct wmt_full_state *state)
{
	struct wmt_full_state initial = { 0 };

	stp_full_link_init(&initial.transport);
	*state = initial;
}

/* Call only after all encoded command bytes were transmitted successfully. */
static inline int wmt_full_sent(struct wmt_full_state *state, unsigned int sequence)
{
	if (!state || state->active ||
	    stp_full_link_sent(&state->transport, sequence, state->transport.local_ack))
		return -1;
	state->active = 1;
	state->sent_sequence = sequence;
	state->acknowledged = 0;
	state->event_seen = 0;
	return 0;
}

/*
 * Immutable expected reply, valid throughout the serialized IRQ exchange.
 * The first prefix bytes must match exactly; the rest are captured as sent.
 */
struct wmt_full_expect {
	const struct wmt_full_state *state;
	const unsigned char *payload;
	unsigned int prefix, length;
};

static inline int wmt_full_event(void *context, const unsigned char *payload,
				 unsigned int length)
{
	const struct wmt_full_expect *expected = context;
	unsigned int i;

	if (!expected->payload || expected->state->event_seen ||
	    length > WMT_FULL_MAX_PAYLOAD || expected->prefix > length)
		return -1;
	/* Length 0: a WMT event of any size whose own length field is exact. */
	if (expected->length ? length != expected->length :
	    length < 4 || (unsigned int)(payload[2] | payload[3] << 8) != length - 4)
		return -1;
	for (i = 0; i < expected->prefix; i++)
		if (payload[i] != expected->payload[i])
			return -1;
	return 0;
}

/*
 * One reply on one ordinary task, routed before committing shared link credit.
 * WMT keeps its exact whole-event match through wmt_full_receive().
 */
static inline int wmt_full_receive_task(struct wmt_full_state *state,
					const unsigned char *frame, unsigned int bytes,
					unsigned int task, const unsigned char *expected,
					unsigned int prefix, unsigned int expected_length)
{
	struct wmt_full_expect event = { state, expected, prefix, expected_length };
	struct stp_full_client client = {
		.task = task, .receive = wmt_full_event, .context = &event,
	};
	struct stp_full_link next;
	struct stp_full_frame received;
	int kind;

	if (!state || !state->active)
		return -1;
	next = state->transport;
	kind = stp_full_task_receive(&next, frame, bytes, &client, 1, &received);
	if (kind < 0 || kind == 2)
		return -1;
	if (received.acknowledgement != state->transport.peer_ack &&
	    received.acknowledgement != state->sent_sequence)
		return -1;
	state->transport = next;
	if (state->transport.peer_ack == state->sent_sequence)
		state->acknowledged = 1;
	if (kind)
		state->event_seen = 1;
	return kind;
}

static inline int wmt_full_receive(struct wmt_full_state *state,
				   const unsigned char *frame, unsigned int bytes,
				   const unsigned char *expected,
				   unsigned int expected_length)
{
	return wmt_full_receive_task(state, frame, bytes, STP_FULL_TASK_WMT,
				     expected, expected_length, expected_length);
}

/* Call only after the four-byte host ACK was transmitted completely. */
static inline int wmt_full_ack_sent(struct wmt_full_state *state, unsigned int ack)
{
	if (!state || !state->active || ack != state->transport.local_ack)
		return -1;
	return stp_full_link_ack_sent(&state->transport, ack);
}

static inline int wmt_full_finish(struct wmt_full_state *state)
{
	if (!state || !state->active || !state->acknowledged ||
	    !state->event_seen || state->transport.ack_owed)
		return -1;
	state->active = 0;
	return 0;
}
#endif
