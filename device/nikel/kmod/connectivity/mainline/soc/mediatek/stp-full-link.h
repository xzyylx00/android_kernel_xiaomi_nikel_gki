/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MT6797_STP_FULL_LINK_H
#define MT6797_STP_FULL_LINK_H
#include "stp-full.h"

#define STP_FULL_WINDOW 7U

/*
 * One serialized owner for every task. Initialize only at an admitted full-mode
 * boundary after retiring the old transport; ordinary WMT reset is not one.
 * TX bytes, retransmission storage/timers, client queues and IRQ lifetime are
 * owned by the transport, not this pure sequence/credit helper.
 */
struct stp_full_link {
	unsigned int tx_next, rx_next, peer_ack, local_ack;
	unsigned int tx_pending, rx_pending, host_ack, rx_history, ack_owed;
};

static inline void stp_full_link_init(struct stp_full_link *link)
{
	struct stp_full_link initial = {
		.peer_ack = 7, .local_ack = 7, .host_ack = 7,
	};

	*link = initial;
}

/*
 * Completion of an actual wire ACK, including a piggyback ACK. An older ACK
 * snapshot may complete while newer RX data is already accepted. It returns
 * only its own credit; the latest ACK remains owed until transmitted.
 */
static inline int stp_full_link_ack_complete(struct stp_full_link *link,
					     unsigned int ack)
{
	unsigned int credit;

	if (ack > 7)
		return -1;
	credit = (ack - link->host_ack) & 7;
	if (credit > link->rx_pending)
		return -1;
	link->rx_pending -= credit;
	link->host_ack = ack;
	if (ack == link->local_ack)
		link->ack_owed = 0;
	return 0;
}

/* Call only after a new complete data frame, never a retransmitted copy. */
static inline int stp_full_link_sent(struct stp_full_link *link,
				     unsigned int sequence, unsigned int ack)
{
	struct stp_full_link next;

	if (!link || sequence != link->tx_next || link->tx_pending == STP_FULL_WINDOW)
		return -1;
	next = *link;
	if (stp_full_link_ack_complete(&next, ack))
		return -1;
	next.tx_next = (sequence + 1) & 7;
	next.tx_pending++;
	*link = next;
	return 0;
}

/*
 * ACK=0, new data=1, duplicate data=2, refusal=-1. A duplicate requests another
 * cumulative ACK but never redelivers payload or grants piggyback TX credit.
 * Caller reserves delivery storage before this transition, or explicitly drops
 * an inactive task. Results alias input; consume them before buffer reuse.
 * ACKs outside the transmitted window grant no credit, including stale ACKs
 * on retried data. Every refusal leaves link/result unchanged; no implicit reset.
 */
static inline int stp_full_link_receive(struct stp_full_link *link,
					const unsigned char *frame, unsigned int bytes,
					struct stp_full_frame *result)
{
	struct stp_full_frame decoded;
	struct stp_full_link next;
	unsigned int credit, age;
	int kind;

	if (!link || !result)
		return -1;
	kind = stp_full_decode(frame, bytes, &decoded);
	if (kind < 0)
		return -1;
	next = *link;
	if (kind && decoded.sequence != link->rx_next) {
		age = (link->rx_next - decoded.sequence) & 7;
		if (!age || age > link->rx_history)
			return -1;
		next.ack_owed = 1;
		*link = next;
		*result = decoded;
		return 2;
	}
	credit = (decoded.acknowledgement - link->peer_ack) & 7;
	if (kind && link->rx_pending == STP_FULL_WINDOW)
		return -1;
	if (credit <= link->tx_pending) {
		next.peer_ack = decoded.acknowledgement;
		next.tx_pending -= credit;
	}
	if (kind) {
		next.local_ack = decoded.sequence;
		next.rx_next = (decoded.sequence + 1) & 7;
		next.rx_pending++;
		if (next.rx_history < STP_FULL_WINDOW)
			next.rx_history++;
		next.ack_owed = 1;
	}
	*link = next;
	*result = decoded;
	return kind;
}

/* Standalone ACK completes only after all four bytes reach the transport. */
static inline int stp_full_link_ack_sent(struct stp_full_link *link,
					 unsigned int ack)
{
	if (!link || !link->ack_owed)
		return -1;
	return stp_full_link_ack_complete(link, ack);
}
#endif
