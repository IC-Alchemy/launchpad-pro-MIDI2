/* SPDX-License-Identifier: BSD-3-Clause */
/* SPDX-FileCopyrightText: 2026 IC Alchemy */
#ifndef HIT_LOG_H
#define HIT_LOG_H

#include <stdint.h>

/* Velocity calibration log: one short SysEx7 message per pad hit, sent to
 * the host only while the X-PlayOptions member velocityLog is on (it is off
 * at every power-up and never saved). A host that records its incoming MIDI
 * (Alembic's Monitor page) then holds, for each hit, the raw reading the
 * velocity came from and the settings that turned it into the velocity, so
 * the velocity mapping can be refitted from real playing, including hits
 * that fall outside the current range and all read 1 or the maximum.
 *
 * The message, without F0/F7, is HIT_LOG_LEN bytes:
 *   0  0x7D  non-commercial ID
 *   1  0x56  'V': this record
 *   2  seq   0..127, +1 per message, so a lost message shows as a gap
 *   3  pad   grid pad 11..88 (row * 10 + column, row 1 at the bottom)
 *   4  flags bits 0-1 velocity mode (VEL_*), bits 2-3 curve (CURVE_*),
 *            bit 4 zone (1 = second side of a split)
 *   5  raw   2 bytes, 14 bits, high 7 first: the reading the mode used.
 *            Peak window: raw 12-bit peak (0..4095) over the window.
 *            Zero latency, fixed: the vendor library's 10-bit peak (0..1023)
 *            at the press.
 *            Two stage: raw 12-bit sample at the Note On.
 *   7  dt    2 bytes, 14 bits: Two stage only, time from the low to the high
 *            threshold in 1/256 ms (16383 = 64 ms or more); 0 otherwise
 *   9  vel   3 bytes, 16 bits (2 + 7 + 7, high first): the Note On velocity
 *
 * 12 bytes, two UMP SysEx7 packets: shorter than a MIDI-CI header (13), so a
 * MIDI-CI parser on the host drops it at its length check. */

#define HIT_LOG_LEN 12
#define HIT_LOG_ID 0x7D
#define HIT_LOG_TAG 0x56
#define HIT_LOG_DT_MAX 16383u

struct hit_record {
	uint8_t pad;            /* 11..88 */
	uint8_t zone;           /* 0, or 1 for a split's second side */
	uint8_t velocity_mode;  /* VEL_* */
	uint8_t curve;          /* CURVE_* */
	uint16_t raw;           /* see above; clamped to 14 bits */
	uint32_t dt_q8;         /* Two stage only; clamped to HIT_LOG_DT_MAX */
	uint16_t velocity;      /* 16-bit Note On velocity */
};

/* Fills out with the message for r and sequence number seq (low 7 bits);
 * every byte is 0..127. Returns HIT_LOG_LEN. */
uint8_t hit_log_encode(const struct hit_record *r, uint8_t seq, uint8_t out[HIT_LOG_LEN]);

/* Reverse of hit_log_encode, for tests and host tools: 1 and *r, *seq filled
 * if in is a hit record (ID and tag match, len == HIT_LOG_LEN), else 0. */
uint8_t hit_log_decode(const uint8_t *in, uint16_t len, struct hit_record *r, uint8_t *seq);

/* Pad scan rate record, sent about once a second while velocityLog is on, so
 * the log shows how often the pads were really read at each padScan setting
 * (pads/scan_speed.h). Without F0/F7, SCAN_LOG_LEN bytes:
 *   0  0x7D
 *   1  0x57  'W': this record
 *   2  speed the padScan setting in use (SCAN_*)
 *   3  rate  2 bytes, 14 bits, high 7 first: complete passes over the 64
 *            pads in the last second (16383 or more reads 16383) */
#define SCAN_LOG_LEN 5
#define SCAN_LOG_TAG 0x57

uint8_t scan_log_encode(uint8_t speed, uint32_t passes_per_s, uint8_t out[SCAN_LOG_LEN]);

/* 1 and *speed, *passes_per_s filled if in is a scan record, else 0 */
uint8_t scan_log_decode(const uint8_t *in, uint16_t len, uint8_t *speed, uint16_t *passes_per_s);

#endif
