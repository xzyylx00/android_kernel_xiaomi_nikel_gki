/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MT6797_STP_FULL_H
#define MT6797_STP_FULL_H

/* Selected Gemian full-mode parser ceiling, despite the 12-bit wire length. */
#define STP_FULL_MAX_PAYLOAD 2048U
#define STP_FULL_MAX_FRAME (STP_FULL_MAX_PAYLOAD + 6U)
#define STP_FULL_TASK_BT 0U
#define STP_FULL_TASK_GPS 2U
#define STP_FULL_TASK_WMT 4U
#define STP_FULL_TASK_NONE 8U

struct stp_full_frame {
	unsigned int sequence, acknowledgement, task, length;
	const unsigned char *payload;
};

/* Tasks 5/6 are firmware messages with a separate vendor framing path. */
static inline int stp_full_task(unsigned int task)
{
	return task <= 4 || task == 7;
}

static inline unsigned int stp_full_crc(const unsigned char *data,
					unsigned int length)
{
	unsigned int crc = 0;
	unsigned int i, bit;

	for (i = 0; i < length; i++) {
		crc ^= data[i];
		for (bit = 0; bit < 8; bit++)
			crc = (crc >> 1) ^ ((crc & 1) ? 0xa001U : 0);
	}
	return crc;
}

/* Disjoint caller buffers. No output mutation on invalid arguments. */
static inline int stp_full_encode(unsigned char *out, unsigned int capacity,
				  const unsigned char *payload, unsigned int length,
				  unsigned int task, unsigned int sequence,
				  unsigned int acknowledgement)
{
	unsigned int crc, i;

	if (!out || !payload || !length || length > STP_FULL_MAX_PAYLOAD ||
	    !stp_full_task(task) || sequence > 7 || acknowledgement > 7 ||
	    capacity < length + 6)
		return -1;
	crc = stp_full_crc(payload, length);
	out[0] = 0x80 | (sequence << 3) | acknowledgement;
	out[1] = (task << 4) | (length >> 8);
	out[2] = length & 0xff;
	out[3] = (out[0] + out[1] + out[2]) & 0xff;
	for (i = 0; i < length; i++)
		out[i + 4] = payload[i];
	out[length + 4] = crc & 0xff;
	out[length + 5] = crc >> 8;
	return length + 6;
}

static inline int stp_full_ack(unsigned char *out, unsigned int capacity,
			       unsigned int acknowledgement)
{
	if (!out || capacity < 4 || acknowledgement > 7)
		return -1;
	out[0] = 0x80 | acknowledgement;
	out[1] = 0;
	out[2] = 0;
	out[3] = out[0];
	return 4;
}

/*
 * Checks ordinary full-mode headers only. NAK/resync/firmware-message traffic
 * needs a separately reviewed path. Length changes only after acceptance.
 */
static inline int stp_full_header(const unsigned char *frame, unsigned int bytes,
				  unsigned int *length)
{
	unsigned int n;

	if (!frame || !length || bytes < 4 || (frame[0] & 0xc0) != 0x80 ||
	    (frame[1] & 0x80) ||
	    ((frame[0] + frame[1] + frame[2]) & 0xff) != frame[3])
		return -1;
	n = ((frame[1] & 15) << 8) | frame[2];
	if ((!n && frame[1]) || n > STP_FULL_MAX_PAYLOAD ||
	    (n && !stp_full_task((frame[1] >> 4) & 7)))
		return -1;
	*length = n;
	return 0;
}

/*
 * ACK=0, data=1, refusal=-1 with result unchanged. No link state mutation;
 * payload aliases input. Owner validates shared sequence/ACK and task lifetime.
 */
static inline int stp_full_decode(const unsigned char *frame, unsigned int bytes,
				  struct stp_full_frame *result)
{
	unsigned int length, crc;

	if (!result || stp_full_header(frame, bytes, &length))
		return -1;
	if (bytes != (length ? length + 6 : 4))
		return -1;
	if (length) {
		crc = frame[length + 4] | (frame[length + 5] << 8);
		if (crc != stp_full_crc(frame + 4, length))
			return -1;
	}
	result->sequence = (frame[0] >> 3) & 7;
	result->acknowledgement = frame[0] & 7;
	result->task = length ? (frame[1] >> 4) & 7 : STP_FULL_TASK_NONE;
	result->length = length;
	result->payload = length ? frame + 4 : 0;
	return length ? 1 : 0;
}
#endif
