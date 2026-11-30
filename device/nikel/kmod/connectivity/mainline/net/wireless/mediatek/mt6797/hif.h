/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MT6797_PRIVATE_HIF_H
#define MT6797_PRIVATE_HIF_H

#ifdef MT6797_HIF_HOST_TEST
#include "test-compat.h"
#else
#include <linux/io.h>
#include <linux/types.h>
#endif
#include "hif_ordinary_section.h"
#include "normal_command.h"

struct mt6797_hif;

struct mt6797_hif_section_request {
	enum mt6797_section_kind kind;
	const u8 *config;
	size_t config_bytes;
	unsigned int sequence;
	const u8 *data;
	size_t length;
};

struct mt6797_hif_section_result {
	size_t submitted;
	unsigned int firmware_status;
};

enum mt6797_capability_stage {
	MT6797_CAP_ENTER, MT6797_CAP_ADMIT, MT6797_CAP_PRE_WRPLR,
	MT6797_CAP_PREPARE, MT6797_CAP_TX, MT6797_CAP_SUBMIT,
	MT6797_CAP_POST_WRPLR, MT6797_CAP_REPLY_SPAN, MT6797_CAP_RX,
	MT6797_CAP_RX_GUARD, MT6797_CAP_PARSE, MT6797_CAP_DONE,
};

/* Header fields only: no MAC, date, reserved bytes or payload. Values are
 * meaningful only when the corresponding read/transfer completed.
 */
struct mt6797_capability_trace {
	enum mt6797_capability_stage stage;
	u32 pre_wrplr, post_wrplr;
	size_t tx_bytes, rx_bytes;
	unsigned int event_length, packet_type;
	u8 event_id, event_sequence;
	bool pre_valid, post_valid, tx_setup, tx_complete;
	bool rx_setup, rx_complete;
};

enum mt6797_port0_kind {
	MT6797_PORT0_UNKNOWN, MT6797_PORT0_EVENT,
	MT6797_PORT0_MANAGEMENT, MT6797_PORT0_DATA,
};

/* Only header metadata crosses this interface. Event fields are valid solely
 * for an event packet after a complete read.
 */
struct mt6797_port0_observation {
	u32 pre_wrplr, post_wrplr;
	size_t rx_bytes;
	unsigned int length, packet_type;
	enum mt6797_port0_kind kind;
	u8 event_id, event_sequence;
	bool pre_valid, post_valid, rx_setup, rx_complete, header_valid;
};

/* Pinned CFG_RX_MAX_PKT_SIZE = 28 + 2312 + 12. The extra four-byte read
 * and block rounding fit the retained 2560-byte HIF scratch buffer.
 */
#define MT6797_HIF_RX_MAX_PACKET 2352U

struct mt6797_hif_rx_result {
	u32 pre_wrplr, post_wrplr;
	size_t staging_bytes, logical_bytes;
	unsigned int packet_type;
	bool pre_valid, rx_setup, rx_complete, post_valid;
};

/* One interrupt/control and eight returned-page register reads. WHISR and
 * returned counts may be read-consuming; this is not a passive MMIO dump.
 * Each valid bit names a completed word (WHCR, WHISR, then WTQCR0..7).
 * Counts are observations only: no credit is replenished by this interface.
 */
struct mt6797_hif_tx_status {
	u32 whcr, whisr, wtqcr[8];
	unsigned int valid_words;
};

/* Allocation owns memory only. Caller retains the real powered mapping,
 * transaction, exclusive driver ownership, IRQ quiescence and reset exclusion
 * through all calls. No ownership acquisition, INIT seeding or reset occurs.
 * The mutex serializes this context only, not another driver or firmware.
 */
struct mt6797_hif *
mt6797_hif_alloc(void __iomem *base, size_t span,
		 struct mt6797_init_transaction *transaction);
/* Caller has stopped/joined every user; this frees no provider resources. */
void mt6797_hif_free(struct mt6797_hif *hif);

/* Absolute monotonic nanoseconds; positive remaining budget <= one second.
 * WCIR (0), WHLPCR (4), WRPLR (0x90) only. No register writes are exposed.
 */
int mt6797_hif_read32(struct mt6797_hif *hif, unsigned int reg, u64 deadline_ns,
		      u32 *value);
/* One ordinary section only, <=1 MiB. Caller supplies immutable, validated,
 * distinct metadata/data and retains them until return. Successful submission
 * is neither whole-image completion nor permission to issue START.
 */
int
mt6797_hif_download_section(struct mt6797_hif *hif,
			    const struct mt6797_hif_section_request *request,
			    u64 deadline_ns, struct mt6797_hif_section_result *result);

/* Caller proves complete image/EMI sealing and retains all owner resources
 * before calling: an uncertain write can already have started firmware.
 * Same mapping, IRQ/reset exclusion and immutable storage contract as download.
 * One attempt per context. Zero means START TX submitted, never readiness.
 * No ACK read, image completeness check, ownership acquisition or retry occurs.
 */
int mt6797_hif_start_submit(struct mt6797_hif *hif, const u8 *command,
			    size_t bytes, unsigned int sequence, u64 deadline_ns);
/* One actual WCIR read under the unchanged START absolute deadline. Zero means
 * the ready level was observed, -EAGAIN means pending; neither proves causality.
 * Pending observations may repeat only before that deadline. Other failures
 * poison the retained transaction. No internal polling or renewed budget.
 */
int mt6797_hif_start_observe_ready(struct mt6797_hif *hif, u32 *wcir);

/* At most one pre-normal snapshot and two post-record snapshots per boot.
 * Requires ready firmware, the retained exclusive HIF owner, disabled IRQs
 * and no competing counter reader. The post-record pair holds one HIF lock.
 * count=1 before normal commands, count=2 after record; status has count
 * elements. Partial acquisition poisons the session.
 */
int mt6797_hif_observe_tx_status(struct mt6797_hif *hif, u64 deadline_ns,
				 unsigned int count,
				 struct mt6797_hif_tx_status *status);

/* Same acquisition budgets and exclusive owner as observation, but require
 * zero returned-page baseline before normal commands. Account both complete
 * post-record snapshots atomically against the retained TC4 ledger. Non-CPU
 * counts, over-release or any partial acquisition poison without refund.
 * account has count elements; no added I/O, IRQ, radio or sequence mutation.
 */
int mt6797_hif_account_tx_status(struct mt6797_hif *hif, u64 deadline_ns,
				 unsigned int count,
				 struct mt6797_hif_tx_status *status,
				 struct mt6797_normal_release *account);

/* One fresh runtime snapshot on the mature exclusive TC4 owner. Requires
 * the accounting baseline and complete post-configuration pair. No diagnostic
 * budget is reset. Caller bounds its runtime work and retains IRQ exclusion;
 * other traffic classes are still forbidden. A partial/invalid snapshot poisons
 * without committing credit, and separate pending CPU/FFA counts are retained.
 */
int mt6797_hif_reconcile_runtime(struct mt6797_hif *hif, u64 deadline_ns,
				 struct mt6797_hif_tx_status *status,
				 struct mt6797_normal_release *account);

/* Exactly one post-START capability query on this exclusive PIO owner.
 * The selected gen3 default normal TC4 allocation is 26 pages; this driver
 * has no Tc4Page override or competing normal command user. One page is
 * debited without replenishment. A timeout or unexpected event poisons the
 * session; no radio command, calibration payload or packet DMA is issued.
 */
int mt6797_hif_query_capability(struct mt6797_hif *hif, unsigned int sequence,
				u64 deadline_ns,
				struct mt6797_normal_capability *capability,
				struct mt6797_capability_trace *trace);

/* One read after a successful capability query on this same owner. Refuse
 * changed/other queue lengths and report no payload bytes.
 */
int mt6797_hif_observe_port0(struct mt6797_hif *hif, u64 deadline_ns,
			     struct mt6797_port0_observation *observation);

/* Send one selected no-reply configuration or bounded scan command on the
 * retained normal owner. The caller owns payload provenance, ordering and regulatory policy.
 * A successful return proves only PIO submission, not firmware application.
 */
#if IS_ENABLED(CONFIG_MT6797_SCAN_TUNING_SAMPLE)
int mt6797_hif_send_scan_tuning(struct mt6797_hif *hif, unsigned int role,
				unsigned int sequence, u64 deadline_ns);
#endif

int mt6797_hif_send_config(struct mt6797_hif *hif,
			   enum mt6797_normal_config_kind kind,
			   unsigned int sequence, const u8 *payload,
			   size_t payload_bytes, u64 deadline_ns);

/* Read one complete queued port-0 or port-1 packet through the exclusive
 * PIO owner. A zero WRPLR length returns -EAGAIN without consumption. Output
 * bytes are unchanged unless the full packet and post-read WRPLR succeed.
 * A partial bus read or malformed packet poisons this firmware session.
 * The caller owns event/data decoding and never treats this as radio approval.
 */
int mt6797_hif_receive_packet(struct mt6797_hif *hif, unsigned int port,
			      u64 deadline_ns, u8 *buffer, size_t capacity,
			      struct mt6797_hif_rx_result *result);

#endif
