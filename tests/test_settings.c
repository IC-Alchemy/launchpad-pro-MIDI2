/* SPDX-License-Identifier: BSD-3-Clause */
/* SPDX-FileCopyrightText: 2026 IC Alchemy */
#include "test.h"
#include "pads/scan_speed.h"
#include "instrument/settings.h"
#include "instrument/palette.h"
#include "scales/scales.h"
#include "stubs/io_stub.h"

static int same(const struct settings *a, const struct settings *b)
{
	return memcmp(a, b, sizeof *a) == 0;
}

static void test_defaults_valid(void)
{
	struct settings s;
	settings_defaults(&s);
	CHECK(settings_valid(&s));
	CHECK_EQ(s.root, 0);
	CHECK_EQ(s.scale, 0);
	CHECK_EQ(s.octave, 4);
	CHECK_EQ(s.layout, 0);
	CHECK_EQ(s.absolute_root, 0);
	CHECK_EQ(s.velocity_mode, VEL_PEAK_WINDOW);
	CHECK_EQ(s.velocity_curve, CURVE_LINEAR);
	CHECK_EQ(s.pressure_mode, PRESS_POLY);
	CHECK_EQ(s.pressure_threshold, THRESH_MED);
	CHECK_EQ(s.din_mirror, 0);
	CHECK_EQ(s.channel, 0);
	CHECK_EQ(s.pressure_smoothing, SMOOTH_LIGHT);
	CHECK_EQ(s.tuning, 0);
	CHECK_EQ(s.a4_tenths, 4400);
	CHECK_EQ(s.pressure_response, PRESP_HARD);
}

static void test_record_round_trip(void)
{
	struct settings s, d, back;
	uint8_t rec[SETTINGS_RECORD_LEN];
	unsigned sum = 0;
	int i;

	settings_defaults(&s);
	s.root = 7; s.scale = 24; s.octave = 2; s.layout = 4; s.absolute_root = 1;
	s.velocity_mode = VEL_TWO_STAGE; s.velocity_curve = CURVE_HARD;
	s.pressure_mode = PRESS_OFF; s.pressure_threshold = THRESH_HIGH;
	s.din_mirror = 1; s.channel = 15; s.pressure_smoothing = SMOOTH_HEAVY;
	s.tuning = 96; s.scale = 23; s.a4_tenths = 4321;
	s.palette = PALETTE_CONTRAST; s.split_mode = SPLIT_Y; s.upper_palette = PALETTE_GLACIER; s.upper_channel = 9;
	s.pressure_response = PRESP_HEAVY;
	settings_encode(&s, rec);
	CHECK_EQ(SETTINGS_RECORD_LEN, 32);
	CHECK_MEM(rec, "LPM2\x09", 5);
	CHECK_EQ(rec[16], SMOOTH_HEAVY);
	CHECK_EQ(rec[17], 96);
	CHECK_EQ(rec[18], 4321 & 0xFF);
	CHECK_EQ(rec[19], 4321 >> 8);
	CHECK_EQ(rec[20], PALETTE_CONTRAST);
	CHECK_EQ(rec[21], SPLIT_Y);
	CHECK_EQ(rec[22], PALETTE_GLACIER);
	CHECK_EQ(rec[23], 9);
	CHECK_EQ(rec[24], PRESP_HEAVY);
	for (i = 0; i < SETTINGS_RECORD_LEN; i++) sum += rec[i];
	CHECK_EQ(sum & 0xFF, 0);
	settings_defaults(&d);
	back = d;
	CHECK_EQ(settings_decode(rec, &back), 1);
	CHECK(same(&back, &s));

	/* a failed decode leaves the target untouched */
	rec[5] = 12;
	rec[20] = (uint8_t)(rec[20] - 5);
	back = d;
	CHECK_EQ(settings_decode(rec, &back), 0);
	CHECK(same(&back, &d));
}

static void test_velocity_mode_range(void)
{
	struct settings s;

	settings_defaults(&s);
	s.velocity_mode = 3;
	CHECK_EQ(settings_valid(&s), 1);
	CHECK_EQ(VEL_TWO_STAGE, 3);
	s.velocity_mode = 4;
	CHECK_EQ(settings_valid(&s), 0);
}

static void test_smoothing_range(void)
{
	struct settings s;

	settings_defaults(&s);
	s.pressure_smoothing = 3;
	CHECK_EQ(settings_valid(&s), 1);
	CHECK_EQ(SMOOTH_HEAVY, 3);
	s.pressure_smoothing = 4;
	CHECK_EQ(settings_valid(&s), 0);
}

/* a version 1 record: 17 bytes, no smoothing, checksum at 16; the byte
 * after it is erased flash */
static void test_v1_record_loads_with_default_smoothing(void)
{
	struct settings s, d;
	uint8_t v1[17] = {'L', 'P', 'M', '2', 1, 7, 24, 2, 4, 1, 2, 1, 0, 1, 1, 9, 0};
	uint8_t sum = 0;
	int i;

	for (i = 0; i < 16; i++) sum = (uint8_t)(sum + v1[i]);
	v1[16] = (uint8_t)(0u - sum);
	io_stub_reset();
	memcpy(io_flash, v1, 17);
	memset(io_flash + 17, 0xFF, 8);
	memset(&s, 0x55, sizeof s);
	settings_load(&s);
	settings_defaults(&d);
	CHECK_EQ(s.root, 7);
	CHECK_EQ(s.scale, 0);
	CHECK_EQ(s.octave, 2);
	CHECK_EQ(s.channel, 9);
	CHECK_EQ(s.din_mirror, 1);
	CHECK_EQ(s.pressure_smoothing, SMOOTH_LIGHT);
	CHECK_EQ(io_flash_writes, 0);
	/* a bad v1 checksum is rejected */
	v1[16] ^= 1;
	memcpy(io_flash, v1, 17);
	settings_load(&s);
	CHECK(same(&s, &d));
}

static void test_v2_record_loads_twelve_edo(void)
{
	struct settings s;
	uint8_t v2[18] = {'L', 'P', 'M', '2', 2, 7, 24, 2, 4, 1, 2, 1, 0, 1, 1, 9, 3, 0};
	uint8_t sum = 0;
	int i;

	for (i = 0; i < 17; i++) sum = (uint8_t)(sum + v2[i]);
	v2[17] = (uint8_t)(0u - sum);
	io_stub_reset();
	memset(io_flash, 0xFF, sizeof io_flash);
	memcpy(io_flash, v2, 18);
	settings_load(&s);
	CHECK_EQ(s.root, 7);
	CHECK_EQ(s.scale, 0);
	CHECK_EQ(s.pressure_smoothing, 3);
	CHECK_EQ(s.tuning, 0);
	CHECK_EQ(s.a4_tenths, 4400);
}

/* a record from before the surface fields: its settings, Ocean, no split */
static void test_v3_record_loads_without_split(void)
{
	struct settings s;
	uint8_t v3[21] = {'L', 'P', 'M', '2', 3, 7, 27, 2, 4, 1, 2, 1, 0, 1, 1, 9, 3, 96,
	                  4321 & 0xFF, 4321 >> 8, 0};
	uint8_t sum = 0;
	int i;

	for (i = 0; i < 20; i++) sum = (uint8_t)(sum + v3[i]);
	v3[20] = (uint8_t)(0u - sum);
	io_stub_reset();
	memset(io_flash, 0xFF, sizeof io_flash);
	memcpy(io_flash, v3, 21);
	settings_load(&s);
	CHECK_EQ(s.root, 7);
	CHECK_EQ(s.scale, 23);  /* Marwa Thaat */
	CHECK_EQ(s.channel, 9);
	CHECK_EQ(s.tuning, 96);
	CHECK_EQ(s.a4_tenths, 4321);
	CHECK_EQ(s.palette, PALETTE_OCEAN);
	CHECK_EQ(s.split_mode, 0);
	CHECK_EQ(s.upper_palette, PALETTE_CONTRAST);
	CHECK_EQ(s.upper_channel, 1);
}

static void test_v4_record_migrates_surface(void)
{
	static const uint8_t primary[] = {
		PALETTE_OCEAN, PALETTE_OCEAN, PALETTE_OCEAN, PALETTE_OCEAN,
		PALETTE_CITRUS, PALETTE_GLACIER, PALETTE_OCEAN, PALETTE_CONTRAST,
	};
	static const uint8_t second[] = {
		PALETTE_OCEAN, PALETTE_CONTRAST, PALETTE_CONTRAST, PALETTE_CONTRAST,
		PALETTE_CITRUS, PALETTE_GLACIER, PALETTE_CONTRAST, PALETTE_CONTRAST,
	};
	struct settings s;
	uint8_t rec[SETTINGS_RECORD_LEN];

	settings_defaults(&s);
	s.root = 5;
	s.upper_channel = 9;
	settings_encode(&s, rec);
	rec[4] = 4;
	for (uint8_t p = 0; p < sizeof primary; p++) {
		uint8_t sum = 0;

		rec[20] = p;
		rec[21] = p % 2;
		rec[22] = p;
		for (uint8_t i = 0; i < SETTINGS_RECORD_V6_LEN - 1; i++)
			sum = (uint8_t)(sum + rec[i]);
		rec[SETTINGS_RECORD_V6_LEN - 1] = (uint8_t)(0u - sum);
		CHECK(settings_decode(rec, &s));
		CHECK_EQ(s.palette, primary[p]);
		CHECK_EQ(s.upper_palette, second[p]);
		CHECK_EQ(s.split_mode, p % 2 ? SPLIT_X : SPLIT_OFF);
		CHECK_EQ(s.upper_channel, 9);
		CHECK_EQ(s.root, 5);
	}
}

static void load_bad(const uint8_t *rec);

/* a version 6 record (25 bytes, no pressure response) keeps its settings
 * and takes the Hard response; the byte after its checksum is ignored */
static void test_v6_record_loads_hard_response(void)
{
	struct settings s, back;
	uint8_t rec[SETTINGS_RECORD_LEN];
	uint8_t sum = 0;
	int i;

	settings_defaults(&s);
	s.root = 4;
	s.channel = 6;
	s.pressure_response = PRESP_LINEAR;
	settings_encode(&s, rec);
	rec[4] = 6;
	for (i = 0; i < SETTINGS_RECORD_V6_LEN - 1; i++) sum = (uint8_t)(sum + rec[i]);
	rec[SETTINGS_RECORD_V6_LEN - 1] = (uint8_t)(0u - sum);
	rec[SETTINGS_RECORD_LEN - 1] = 0xA5;
	settings_defaults(&back);
	CHECK_EQ(settings_decode(rec, &back), 1);
	CHECK_EQ(back.root, 4);
	CHECK_EQ(back.channel, 6);
	CHECK_EQ(back.pressure_response, PRESP_HARD);
}

static void test_pressure_response_validated(void)
{
	struct settings s;
	uint8_t rec[SETTINGS_RECORD_LEN];

	settings_defaults(&s);
	s.pressure_response = PRESP_HEAVY;
	CHECK(settings_valid(&s));
	CHECK_EQ(PRESP_COUNT, 4);
	s.pressure_response = PRESP_COUNT;
	CHECK(!settings_valid(&s));

	/* an out-of-range response in a record is rejected */
	settings_defaults(&s);
	settings_encode(&s, rec);
	rec[24] = (uint8_t)(rec[24] + 2);    /* Hard + 2: out of range */
	rec[SETTINGS_RECORD_LEN - 1] = (uint8_t)(rec[SETTINGS_RECORD_LEN - 1] - 2);  /* checksum still sums to 0 */
	load_bad(rec);

	/* so is one on the second side */
	settings_defaults(&s);
	settings_encode(&s, rec);
	rec[30] = (uint8_t)(rec[30] + 2);
	rec[SETTINGS_RECORD_LEN - 1] = (uint8_t)(rec[SETTINGS_RECORD_LEN - 1] - 2);
	load_bad(rec);
}

/* v8 adds the second side's velocity and pressure settings at 25..30 */
static void test_upper_play_round_trip(void)
{
	struct settings s, back;
	uint8_t rec[SETTINGS_RECORD_LEN];

	settings_defaults(&s);
	/* defaults: both sides alike */
	CHECK_EQ(s.upper_velocity_mode, s.velocity_mode);
	CHECK_EQ(s.upper_velocity_curve, s.velocity_curve);
	CHECK_EQ(s.upper_pressure_mode, s.pressure_mode);
	CHECK_EQ(s.upper_pressure_threshold, s.pressure_threshold);
	CHECK_EQ(s.upper_pressure_smoothing, s.pressure_smoothing);
	CHECK_EQ(s.upper_pressure_response, s.pressure_response);
	s.upper_velocity_mode = VEL_TWO_STAGE;
	s.upper_velocity_curve = CURVE_HARD;
	s.upper_pressure_mode = PRESS_CHANNEL;
	s.upper_pressure_threshold = THRESH_INSTANT;
	s.upper_pressure_smoothing = SMOOTH_NONE;
	s.upper_pressure_response = PRESP_HEAVY;
	CHECK(settings_valid(&s));
	settings_encode(&s, rec);
	CHECK_EQ(rec[25], VEL_TWO_STAGE);
	CHECK_EQ(rec[26], CURVE_HARD);
	CHECK_EQ(rec[27], PRESS_CHANNEL);
	CHECK_EQ(rec[28], THRESH_INSTANT);
	CHECK_EQ(rec[29], SMOOTH_NONE);
	CHECK_EQ(rec[30], PRESP_HEAVY);
	settings_defaults(&back);
	CHECK_EQ(settings_decode(rec, &back), 1);
	CHECK(same(&back, &s));
	s.upper_pressure_threshold = THRESH_COUNT;
	CHECK(!settings_valid(&s));
}

/* a v7 record (26 bytes) loads with the second side copying the first */
static void test_v7_record_copies_play_to_upper(void)
{
	struct settings s, back;
	uint8_t rec[SETTINGS_RECORD_LEN];
	uint8_t sum = 0;
	int i;

	settings_defaults(&s);
	s.velocity_mode = VEL_ZERO_LATENCY;
	s.velocity_curve = CURVE_SOFT;
	s.pressure_mode = PRESS_CHANNEL;
	s.pressure_threshold = THRESH_HIGH;
	s.pressure_smoothing = SMOOTH_HEAVY;
	s.pressure_response = PRESP_FIRM;
	s.split_mode = SPLIT_X;
	settings_encode(&s, rec);
	rec[4] = 7;
	for (i = 0; i < SETTINGS_RECORD_V7_LEN - 1; i++) sum = (uint8_t)(sum + rec[i]);
	rec[SETTINGS_RECORD_V7_LEN - 1] = (uint8_t)(0u - sum);
	settings_defaults(&back);
	back.upper_velocity_mode = VEL_FIXED;
	CHECK_EQ(settings_decode(rec, &back), 1);
	CHECK_EQ(back.split_mode, SPLIT_X);
	CHECK_EQ(back.upper_velocity_mode, VEL_ZERO_LATENCY);
	CHECK_EQ(back.upper_velocity_curve, CURVE_SOFT);
	CHECK_EQ(back.upper_pressure_mode, PRESS_CHANNEL);
	CHECK_EQ(back.upper_pressure_threshold, THRESH_HIGH);
	CHECK_EQ(back.upper_pressure_smoothing, SMOOTH_HEAVY);
	CHECK_EQ(back.upper_pressure_response, PRESP_FIRM);
}

/* a v8 record from before Lydian Dominant: scales from its place on move up one */
static void test_v8_record_makes_room_for_lydian_dominant(void)
{
	static const struct { uint8_t tuning, old, now; } CASES[] = {
		{0, 14, 14},                      /* Melodic Minor stays */
		{0, 15, SCALE_HARMONIC_MINOR},
		{0, 25, SCALE_CHROMATIC},
		{1, 27, SCALE_MAQAM_RAST},        /* 24-EDO */
		{3, 34, 35},                      /* 31-EDO Major */
		{96, 19, SCALE_PHRYGIAN_DOMINANT},
	};
	struct settings s, back;
	uint8_t rec[SETTINGS_RECORD_LEN];
	uint8_t sum;
	unsigned k;
	int i;

	for (k = 0; k < sizeof CASES / sizeof CASES[0]; k++) {
		settings_defaults(&s);
		s.tuning = CASES[k].tuning;
		s.scale = CASES[k].now;
		CHECK(settings_valid(&s));
		settings_encode(&s, rec);
		rec[4] = 8;
		rec[6] = CASES[k].old;
		sum = 0;
		for (i = 0; i < SETTINGS_RECORD_LEN - 1; i++) sum = (uint8_t)(sum + rec[i]);
		rec[SETTINGS_RECORD_LEN - 1] = (uint8_t)(0u - sum);
		settings_defaults(&back);
		CHECK_EQ(settings_decode(rec, &back), 1);
		CHECK_EQ(back.scale, CASES[k].now);
		CHECK(same(&back, &s));
	}
	/* 56 was never a scale */
	rec[6] = 56;
	sum = 0;
	for (i = 0; i < SETTINGS_RECORD_LEN - 1; i++) sum = (uint8_t)(sum + rec[i]);
	rec[SETTINGS_RECORD_LEN - 1] = (uint8_t)(0u - sum);
	CHECK_EQ(settings_decode(rec, &back), 0);
}

/* the first scale table's Lydian Dominant (26) comes back as itself */
static void test_v3_record_keeps_lydian_dominant(void)
{
	struct settings s;
	uint8_t v3[21] = {'L', 'P', 'M', '2', 3, 2, 26, 2, 4, 1, 2, 1, 0, 1, 1, 9, 3, 0,
	                  4400 & 0xFF, 4400 >> 8, 0};
	uint8_t sum = 0;
	int i;

	for (i = 0; i < 20; i++) sum = (uint8_t)(sum + v3[i]);
	v3[20] = (uint8_t)(0u - sum);
	io_stub_reset();
	memset(io_flash, 0xFF, sizeof io_flash);
	memcpy(io_flash, v3, 21);
	settings_load(&s);
	CHECK_EQ(s.root, 2);
	CHECK_EQ(s.scale, SCALE_LYDIAN_DOMINANT);
}

static void test_surface_fields_validated(void)
{
	struct settings s;

	settings_defaults(&s);
	CHECK_EQ(s.palette, PALETTE_OCEAN);
	CHECK_EQ(s.split_mode, 0);
	CHECK(s.upper_channel != s.channel);  /* split on: two channels at once */
	s.palette = PALETTE_COUNT - 1;
	s.upper_palette = PALETTE_COUNT - 1;
	s.upper_channel = 15;
	s.split_mode = SPLIT_X;
	CHECK(settings_valid(&s));
	s.palette = PALETTE_COUNT;
	CHECK(!settings_valid(&s));
	s.palette = 0;
	s.upper_palette = PALETTE_COUNT;
	CHECK(!settings_valid(&s));
	s.upper_palette = 0;
	s.upper_channel = 16;
	CHECK(!settings_valid(&s));
	s.upper_channel = 0;
	s.split_mode = SPLIT_COUNT;
	CHECK(!settings_valid(&s));
}

static void test_tuning_fields_validated(void)
{
	struct settings s;

	settings_defaults(&s);
	s.tuning = 12; /* no such id */
	CHECK(!settings_valid(&s));
	s.tuning = 1;  /* 24-EDO doesn't offer Major */
	CHECK(!settings_valid(&s));
	s.scale = SCALE_MAQAM_RAST;  /* Maqam Rast */
	CHECK(settings_valid(&s));
	s.a4_tenths = 4149;
	CHECK(!settings_valid(&s));
	s.a4_tenths = 4660;
	CHECK(settings_valid(&s));
	s.a4_tenths = 4661;
	CHECK(!settings_valid(&s));
	/* the scale a tuning change keeps */
	CHECK_EQ(settings_scale_for(0, 5), 5);
	CHECK_EQ(settings_scale_for(1, 5), SCALE_MAQAM_RAST);
	CHECK_EQ(settings_scale_for(96, 1), 1);
	CHECK_EQ(settings_scale_for(96, 7), SCALE_PHRYGIAN_DOMINANT);
	CHECK_EQ(settings_scale_for(97, SCALE_ALL_DEGREES), SCALE_PHRYGIAN_DOMINANT);
	CHECK_EQ(settings_scale_for(129, 0), SCALE_ALL_DEGREES);
}

static void test_blank_flash_loads_defaults(void)
{
	struct settings s, d;
	io_stub_reset();
	settings_defaults(&d);
	memset(&s, 0x55, sizeof s);
	settings_load(&s);
	CHECK(same(&s, &d));
	CHECK_EQ(io_flash_writes, 0);
}

static void load_bad(const uint8_t *rec)
{
	struct settings s, d;
	io_stub_reset();
	memcpy(io_flash, rec, SETTINGS_RECORD_LEN);
	settings_defaults(&d);
	memset(&s, 0x55, sizeof s);
	settings_load(&s);
	CHECK(same(&s, &d));
	CHECK_EQ(io_flash_writes, 0);
}

static void test_corrupt_record_loads_defaults(void)
{
	struct settings s;
	uint8_t rec[SETTINGS_RECORD_LEN];

	settings_defaults(&s);
	s.root = 3;
	settings_encode(&s, rec);
	rec[17] ^= 0xFF;
	load_bad(rec);

	settings_encode(&s, rec);
	rec[4] = 3;
	rec[17] = (uint8_t)(rec[17] - 1);
	load_bad(rec);

	settings_encode(&s, rec);
	rec[6] = 25;
	rec[17] = (uint8_t)(rec[17] - 25);
	load_bad(rec);

	/* smoothing out of range */
	settings_encode(&s, rec);
	rec[16] = 4;
	rec[17] = (uint8_t)(rec[17] - 4);
	load_bad(rec);
}

static void test_save_waits_for_quiet_and_no_notes(void)
{
	struct settings s, r;
	io_stub_reset();
	settings_load(&s);
	s.root = 5;
	settings_touch(100);
	settings_poll(&s, 2099, 0);
	CHECK_EQ(io_flash_writes, 0);
	settings_poll(&s, 2100, 1);
	CHECK_EQ(io_flash_writes, 0);
	settings_poll(&s, 2100, 0);
	CHECK_EQ(io_flash_writes, 1);
	settings_poll(&s, 5000, 0);
	CHECK_EQ(io_flash_writes, 1);
	settings_load(&r);
	CHECK_EQ(r.root, 5);
}

static void test_unchanged_or_reverted_skips_write(void)
{
	struct settings s;
	io_stub_reset();
	settings_load(&s);
	s.scale = 3;
	settings_touch(100);
	settings_poll(&s, 1000, 0);
	CHECK_EQ(io_flash_writes, 0);
	s.scale = 0;
	settings_touch(1200);
	settings_poll(&s, 10000, 0);
	CHECK_EQ(io_flash_writes, 0);
}

static void test_save_quiet_across_wrap(void)
{
	struct settings s;
	io_stub_reset();
	settings_load(&s);
	s.octave = 6;
	settings_touch(0xFFFFFF00u);
	settings_poll(&s, 0x000006CFu, 0);
	CHECK_EQ(io_flash_writes, 0);
	settings_poll(&s, 0x000006D0u, 0);
	CHECK_EQ(io_flash_writes, 1);
}

static void test_velocity_log_is_never_saved(void)
{
	struct settings s, t;
	uint8_t rec[SETTINGS_RECORD_LEN];

	settings_defaults(&s);
	CHECK_EQ(s.velocity_log, 0);
	s.velocity_log = 1;
	CHECK(settings_valid(&s));
	settings_encode(&s, rec);
	CHECK_EQ(settings_decode(rec, &t), 1);
	CHECK_EQ(t.velocity_log, 0);
	s.velocity_log = 2;
	CHECK(!settings_valid(&s));
}

static void test_scan_speed_is_never_saved(void)
{
	struct settings s, t;
	uint8_t rec[SETTINGS_RECORD_LEN];

	settings_defaults(&s);
	CHECK_EQ(s.scan_speed, SCAN_STOCK);
	s.scan_speed = SCAN_FASTEST;
	CHECK(settings_valid(&s));
	settings_encode(&s, rec);
	CHECK_EQ(settings_decode(rec, &t), 1);
	CHECK_EQ(t.scan_speed, SCAN_STOCK);
	s.scan_speed = SCAN_COUNT;
	CHECK(!settings_valid(&s));
}

void test_settings_all(void)
{
	RUN(test_velocity_log_is_never_saved);
	RUN(test_scan_speed_is_never_saved);
	RUN(test_defaults_valid);
	RUN(test_record_round_trip);
	RUN(test_velocity_mode_range);
	RUN(test_smoothing_range);
	RUN(test_v1_record_loads_with_default_smoothing);
	RUN(test_v2_record_loads_twelve_edo);
	RUN(test_v3_record_loads_without_split);
	RUN(test_v4_record_migrates_surface);
	RUN(test_v6_record_loads_hard_response);
	RUN(test_pressure_response_validated);
	RUN(test_upper_play_round_trip);
	RUN(test_v7_record_copies_play_to_upper);
	RUN(test_v8_record_makes_room_for_lydian_dominant);
	RUN(test_v3_record_keeps_lydian_dominant);
	RUN(test_surface_fields_validated);
	RUN(test_tuning_fields_validated);
	RUN(test_blank_flash_loads_defaults);
	RUN(test_corrupt_record_loads_defaults);
	RUN(test_save_waits_for_quiet_and_no_notes);
	RUN(test_unchanged_or_reverted_skips_write);
	RUN(test_save_quiet_across_wrap);
}
