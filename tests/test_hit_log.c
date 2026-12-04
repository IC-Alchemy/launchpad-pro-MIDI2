/* SPDX-License-Identifier: BSD-3-Clause */
/* SPDX-FileCopyrightText: 2026 IC Alchemy */
#include "test.h"
#include "pads/hit_log.h"
#include "instrument/settings.h"

static void test_hit_log_round_trip(void)
{
	struct hit_record r = {45, 1, VEL_TWO_STAGE, CURVE_HARD, 4095, 1234, 0xBEEF};
	struct hit_record d;
	uint8_t msg[HIT_LOG_LEN];
	uint8_t seq = 0;
	int i;

	CHECK_EQ(hit_log_encode(&r, 0x85, msg), HIT_LOG_LEN);
	CHECK_EQ(msg[0], 0x7D);
	CHECK_EQ(msg[1], 0x56);
	CHECK_EQ(msg[2], 0x05); /* seq keeps its low 7 bits */
	for (i = 0; i < HIT_LOG_LEN; i++)
		CHECK(msg[i] < 0x80);
	CHECK_EQ(hit_log_decode(msg, HIT_LOG_LEN, &d, &seq), 1);
	CHECK_EQ(seq, 0x05);
	CHECK_EQ(d.pad, 45);
	CHECK_EQ(d.zone, 1);
	CHECK_EQ(d.velocity_mode, VEL_TWO_STAGE);
	CHECK_EQ(d.curve, CURVE_HARD);
	CHECK_EQ(d.raw, 4095);
	CHECK_EQ(d.dt_q8, 1234);
	CHECK_EQ(d.velocity, 0xBEEF);
}

static void test_hit_log_clamps_and_extremes(void)
{
	struct hit_record r = {88, 0, VEL_PEAK_WINDOW, CURVE_LINEAR, 0xFFFF, 0xFFFFFFFFu, 0xFFFF};
	struct hit_record d;
	uint8_t msg[HIT_LOG_LEN];
	uint8_t seq;

	hit_log_encode(&r, 127, msg);
	CHECK_EQ(hit_log_decode(msg, HIT_LOG_LEN, &d, &seq), 1);
	CHECK_EQ(d.raw, 0x3FFF);
	CHECK_EQ(d.dt_q8, HIT_LOG_DT_MAX);
	CHECK_EQ(d.velocity, 0xFFFF);
	r.velocity = 1;
	r.raw = 0;
	r.dt_q8 = 0;
	hit_log_encode(&r, 0, msg);
	hit_log_decode(msg, HIT_LOG_LEN, &d, &seq);
	CHECK_EQ(d.velocity, 1);
	CHECK_EQ(d.raw, 0);
	CHECK_EQ(d.dt_q8, 0);
}

static void test_hit_log_rejects_other_sysex(void)
{
	uint8_t msg[HIT_LOG_LEN] = {0x7E, 0x7F, 0x0D};
	struct hit_record d;
	uint8_t seq;

	CHECK_EQ(hit_log_decode(msg, HIT_LOG_LEN, &d, &seq), 0);
	msg[0] = 0x7D;
	msg[1] = 0x56;
	CHECK_EQ(hit_log_decode(msg, HIT_LOG_LEN - 1, &d, &seq), 0);
	/* shorter than a MIDI-CI common header, so CI parsers drop it */
	CHECK(HIT_LOG_LEN < 13);
}

static void test_scan_log_round_trip(void)
{
	uint8_t msg[SCAN_LOG_LEN];
	uint8_t speed = 0;
	uint16_t rate = 0;
	struct hit_record r;
	uint8_t seq;
	int i;

	CHECK_EQ(scan_log_encode(4, 2093, msg), SCAN_LOG_LEN);
	CHECK_EQ(msg[0], 0x7D);
	CHECK_EQ(msg[1], 0x57);
	for (i = 0; i < SCAN_LOG_LEN; i++)
		CHECK(msg[i] < 0x80);
	CHECK_EQ(scan_log_decode(msg, SCAN_LOG_LEN, &speed, &rate), 1);
	CHECK_EQ(speed, 4);
	CHECK_EQ(rate, 2093);
	/* clamps, and is never mistaken for a hit record */
	scan_log_encode(0, 100000, msg);
	CHECK_EQ(scan_log_decode(msg, SCAN_LOG_LEN, &speed, &rate), 1);
	CHECK_EQ(rate, 16383);
	CHECK_EQ(hit_log_decode(msg, SCAN_LOG_LEN, &r, &seq), 0);
	CHECK_EQ(scan_log_decode(msg, SCAN_LOG_LEN - 1, &speed, &rate), 0);
}

void test_hit_log_all(void)
{
	RUN(test_hit_log_round_trip);
	RUN(test_hit_log_clamps_and_extremes);
	RUN(test_hit_log_rejects_other_sysex);
	RUN(test_scan_log_round_trip);
}
