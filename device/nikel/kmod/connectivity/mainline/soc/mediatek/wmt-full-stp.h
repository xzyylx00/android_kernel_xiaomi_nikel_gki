/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GEMINI_WMT_FULL_STP_H
#define GEMINI_WMT_FULL_STP_H
#include "stp-full.h"

/* Selected WMT command limit: five-byte patch header plus 1000-byte body. */
#define WMT_FULL_MAX_PAYLOAD 1005U
#define WMT_FULL_MAX_FRAME (WMT_FULL_MAX_PAYLOAD + 6U)

struct wmt_full_frame {
	unsigned int sequence;
	unsigned int acknowledgement;
	unsigned int length;
	const unsigned char *payload;
};

/* Preserve the WMT-only view and command limit over the shared wire codec. */
static inline unsigned int wmt_full_crc(const unsigned char *data,
					unsigned int length)
{
	return stp_full_crc(data, length);
}

static inline int wmt_full_encode(unsigned char *out, unsigned int capacity,
				  const unsigned char *payload, unsigned int length,
				  unsigned int sequence, unsigned int acknowledgement)
{
	if (length > WMT_FULL_MAX_PAYLOAD)
		return -1;
	return stp_full_encode(out, capacity, payload, length, STP_FULL_TASK_WMT,
			       sequence, acknowledgement);
}

static inline int wmt_full_ack(unsigned char *out, unsigned int capacity,
			       unsigned int acknowledgement)
{
	return stp_full_ack(out, capacity, acknowledgement);
}

/* Keep refusing non-WMT data without modifying the caller's result. */
static inline int wmt_full_decode(const unsigned char *frame, unsigned int bytes,
				  struct wmt_full_frame *result)
{
	struct stp_full_frame decoded;
	int kind;

	if (!result)
		return -1;
	kind = stp_full_decode(frame, bytes, &decoded);
	if (kind < 0 || decoded.length > WMT_FULL_MAX_PAYLOAD ||
	    (kind && decoded.task != STP_FULL_TASK_WMT))
		return -1;
	result->sequence = decoded.sequence;
	result->acknowledgement = decoded.acknowledgement;
	result->length = decoded.length;
	result->payload = decoded.payload;
	return kind;
}
#endif
