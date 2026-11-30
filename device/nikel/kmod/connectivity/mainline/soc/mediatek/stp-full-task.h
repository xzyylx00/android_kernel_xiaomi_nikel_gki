/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MT6797_STP_FULL_TASK_H
#define MT6797_STP_FULL_TASK_H
#include "stp-full-link.h"

#define STP_FULL_MAX_CLIENTS 6U

/*
 * Immutable bindings during one serialized receive call. Context and callback
 * must outlive that call; IRQ callers permit neither sleep nor owner reentry.
 * Callback returns zero only after consuming/copying the whole packet, or an
 * explicit discard decision. A refusal
 * must publish no packet, because link credit will remain unchanged.
 */
struct stp_full_client {
	unsigned int task;
	int (*receive)(void *context, const unsigned char *payload, unsigned int length);
	void *context;
};

/* Validate the complete binding set before calling a unique ordinary task. */
static inline int stp_full_task_deliver(const struct stp_full_frame *frame,
					const struct stp_full_client *clients,
					unsigned int count)
{
	const struct stp_full_client *selected = 0;
	unsigned int i, j;

	if (!frame || !frame->payload || !frame->length ||
	    frame->length > STP_FULL_MAX_PAYLOAD || !stp_full_task(frame->task) ||
	    !clients || !count || count > STP_FULL_MAX_CLIENTS)
		return -1;
	for (i = 0; i < count; i++) {
		if (!stp_full_task(clients[i].task) || !clients[i].receive)
			return -1;
		for (j = 0; j < i; j++)
			if (clients[j].task == clients[i].task)
				return -1;
		if (clients[i].task == frame->task)
			selected = &clients[i];
	}
	if (!selected || selected->receive(selected->context, frame->payload, frame->length))
		return -1;
	return 0;
}

/*
 * Same result kinds as link receive. Only new data reaches the task callback.
 * Unknown/new task or queue refusal grants no TX or RX credit. Duplicate data
 * is not redelivered even after its task unbinds; ACK traffic needs no client.
 * Caller owns binding lifetime, serialization and explicit inactive-task policy.
 */
static inline int stp_full_task_receive(struct stp_full_link *link,
					const unsigned char *wire, unsigned int bytes,
					const struct stp_full_client *clients,
					unsigned int count, struct stp_full_frame *result)
{
	struct stp_full_link next;
	struct stp_full_frame decoded;
	int kind;

	if (!link || !result)
		return -1;
	next = *link;
	kind = stp_full_link_receive(&next, wire, bytes, &decoded);
	if (kind < 0 || (kind == 1 && stp_full_task_deliver(&decoded, clients, count)))
		return -1;
	*link = next;
	*result = decoded;
	return kind;
}
#endif
