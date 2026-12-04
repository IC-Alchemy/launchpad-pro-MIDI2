/* SPDX-License-Identifier: BSD-3-Clause */
/* SPDX-FileCopyrightText: 2026 IC Alchemy */
#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdint.h>

enum { VEL_PEAK_WINDOW, VEL_ZERO_LATENCY, VEL_FIXED, VEL_TWO_STAGE };
enum { CURVE_SOFT, CURVE_LINEAR, CURVE_HARD };
enum { PRESS_POLY, PRESS_CHANNEL, PRESS_OFF };
/* THRESH_INSTANT: aftertouch from first contact (the level where velocity
 * sensing starts), with no dead zone before it */
enum { THRESH_LOW, THRESH_MED, THRESH_HIGH, THRESH_INSTANT };
#define THRESH_COUNT 4
/* aftertouch low-pass: one pole per held pad at 1 kHz, coefficient 1/2^k with
 * k = 1, 3, 5, 6 (settle to ~2% in about 6, 30, 125, 250 ms) */
enum { SMOOTH_NONE, SMOOTH_LIGHT, SMOOTH_MEDIUM, SMOOTH_HEAVY };
/* aftertouch response: how much force reaches full pressure. Linear is the
 * original mapping (full at raw 3076, a straight line); the others move full
 * scale up the sensor's range and bend the curve so light contact stays low:
 * Firm x^2 to 3584, Hard x^3 to 3840, Heavy x^4 to 4032 (pad_velocity.h) */
enum { PRESP_LINEAR, PRESP_FIRM, PRESP_HARD, PRESP_HEAVY };
#define PRESP_COUNT 4

/* The X seam runs horizontally and the Y seam vertically. */
enum { SPLIT_OFF, SPLIT_X, SPLIT_Y, SPLIT_COUNT };

struct settings {
	uint8_t root, scale, octave, layout, absolute_root,
	        velocity_mode, velocity_curve, pressure_mode,
	        pressure_threshold, din_mirror, channel, pressure_smoothing;
	uint8_t tuning;      /* tuning id (scales/tuning.h); offers scale */
	uint16_t a4_tenths;  /* reference pitch in 0.1 Hz, A4_TENTHS_MIN..MAX */
	/* With a split, the top (X) or right (Y) half uses upper_palette
	 * and upper_channel. The rest uses palette and channel. */
	uint8_t palette, split_mode, upper_palette, upper_channel;
	uint8_t pressure_response; /* PRESP_* */
	/* The second zone's own velocity and aftertouch (same meanings as the
	 * fields above). They apply to the top (X) or right (Y) half while the
	 * surface is split; with no split the whole grid uses the fields above. */
	uint8_t upper_velocity_mode, upper_velocity_curve, upper_pressure_mode,
	        upper_pressure_threshold, upper_pressure_smoothing, upper_pressure_response;
	/* Velocity calibration log (pads/hit_log.h), 0 or 1. Not in the record:
	 * off at every power-up and never saved. */
	uint8_t velocity_log;
	/* Pad scan speed (pads/scan_speed.h SCAN_*), a test setting. Not in the
	 * record either: stock at every power-up and never saved. */
	uint8_t scan_speed;
};

/* Record: 'LPM2', version, 12 one-byte fields, tuning, A4 (low byte first),
 * palette, split mode, upper palette, upper channel, pressure response, the
 * six upper velocity and aftertouch fields (in struct order), checksum.
 * Version 8 (32 bytes) predates Lydian Dominant: its scale indices from 15
 * on sit one lower, as in versions 6 and 7. Version 7 (26 bytes) had no
 * upper velocity or aftertouch: they decode as copies of the lower ones, as
 * from every older version. Versions 5 and 6
 * (25 bytes) had no pressure response; version 4
 * also had a boolean split and eight palette IDs. Version 3 (21
 * bytes) had no surface fields, version 2 (18 bytes) no tuning or A4 either,
 * version 1 (17 bytes) no smoothing either; settings_load accepts them all. */
#define SETTINGS_RECORD_LEN 32
#define SETTINGS_RECORD_V7_LEN 26
#define SETTINGS_RECORD_V6_LEN 25
#define SETTINGS_RECORD_V3_LEN 21
#define SETTINGS_RECORD_V2_LEN 18
#define SETTINGS_RECORD_V1_LEN 17
#define SETTINGS_SAVE_QUIET_MS 2000

void settings_defaults(struct settings *s);
/* The six velocity and aftertouch fields of one zone: 0 the whole grid, or
 * the lower (X) or left (Y) half of a split; 1 the upper or right half. */
struct zone_play {
	uint8_t *velocity_mode, *velocity_curve, *pressure_mode,
	        *pressure_threshold, *pressure_smoothing, *pressure_response;
};
void settings_zone(struct settings *s, uint8_t zone, struct zone_play *z);
/* The scale a change to this tuning keeps: the current one if the tuning
 * offers it, else the tuning's default. */
uint8_t settings_scale_for(uint8_t tuning, uint8_t scale);
uint8_t settings_valid(const struct settings *s);
void settings_encode(const struct settings *s, uint8_t out[SETTINGS_RECORD_LEN]);
/* 1 ok; 0 leaves *s untouched. Older records decode with the defaults for
 * the fields they lack (12-EDO at 440 Hz, light smoothing, Ocean, no split,
 * Hard pressure response, upper velocity and aftertouch equal to the lower);
 * the bytes past their length are ignored. */
uint8_t settings_decode(const uint8_t in[SETTINGS_RECORD_LEN], struct settings *s);
/* flash offset 0; defaults on failure; remembers the result as "saved" */
void settings_load(struct settings *s);
/* Caller contract: every change to a settings field must be followed by
 * settings_touch(now). settings_poll debounces from the last touch, which
 * starts at 0 after settings_load, so an untouched change could be written
 * as soon as now >= SETTINGS_SAVE_QUIET_MS.
 * Known limit: io_flash_write returns no status, so a write is assumed to
 * succeed and the saved copy is updated; there is no retry. */
/* a change happened now */
void settings_touch(uint32_t now);
void settings_poll(const struct settings *cur, uint32_t now, uint8_t notes_active);

#endif
