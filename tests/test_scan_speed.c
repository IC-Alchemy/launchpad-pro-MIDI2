/* SPDX-License-Identifier: BSD-3-Clause */
/* SPDX-FileCopyrightText: 2026 IC Alchemy */
#include "test.h"
#include "pads/scan_speed.h"

static void test_stock_keeps_the_library_scan(void)
{
	CHECK_EQ(scan_sample_code(SCAN_STOCK), 7);
	CHECK_EQ(scan_continuous(SCAN_STOCK), 0);
	/* out of range falls back to stock */
	CHECK_EQ(scan_sample_code(SCAN_COUNT), 7);
	CHECK_EQ(scan_continuous(SCAN_COUNT), 0);
}

static void test_faster_speeds_shorten_the_sample_time(void)
{
	CHECK_EQ(scan_sample_code(SCAN_CONTINUOUS), 7);
	CHECK_EQ(scan_sample_code(SCAN_FAST), 5);
	CHECK_EQ(scan_sample_code(SCAN_FASTER), 4);
	CHECK_EQ(scan_sample_code(SCAN_FASTEST), 3);
	CHECK_EQ(scan_continuous(SCAN_CONTINUOUS), 1);
	CHECK_EQ(scan_continuous(SCAN_FASTEST), 1);
}

static void test_sample_registers_set_every_channel(void)
{
	/* the library's own setting: 239.5 cycles on channels 0..17 */
	CHECK_EQ(scan_smpr2(7), 0x3FFFFFFFu);
	CHECK_EQ(scan_smpr1(7), 0x00FFFFFFu);
	CHECK_EQ(scan_smpr2(5), 5u * 0x09249249u);
	CHECK_EQ(scan_smpr1(3), 3u * 0x00249249u);
	CHECK_EQ(scan_smpr2(0), 0u);
}

void test_scan_speed_all(void)
{
	RUN(test_stock_keeps_the_library_scan);
	RUN(test_faster_speeds_shorten_the_sample_time);
	RUN(test_sample_registers_set_every_channel);
}
