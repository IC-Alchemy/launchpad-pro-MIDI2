/* SPDX-License-Identifier: BSD-3-Clause */
/* SPDX-FileCopyrightText: 2026 IC Alchemy */
#include "pads/hit_log.h"

uint8_t hit_log_encode(const struct hit_record *r, uint8_t seq, uint8_t out[HIT_LOG_LEN])
{
	uint16_t raw = r->raw > 0x3FFF ? 0x3FFF : r->raw;
	uint32_t dt = r->dt_q8 > HIT_LOG_DT_MAX ? HIT_LOG_DT_MAX : r->dt_q8;

	out[0] = HIT_LOG_ID;
	out[1] = HIT_LOG_TAG;
	out[2] = (uint8_t)(seq & 0x7F);
	out[3] = (uint8_t)(r->pad & 0x7F);
	out[4] = (uint8_t)((r->velocity_mode & 3) | ((r->curve & 3) << 2) | ((r->zone & 1) << 4));
	out[5] = (uint8_t)(raw >> 7);
	out[6] = (uint8_t)(raw & 0x7F);
	out[7] = (uint8_t)(dt >> 7);
	out[8] = (uint8_t)(dt & 0x7F);
	out[9] = (uint8_t)(r->velocity >> 14);
	out[10] = (uint8_t)((r->velocity >> 7) & 0x7F);
	out[11] = (uint8_t)(r->velocity & 0x7F);
	return HIT_LOG_LEN;
}

uint8_t hit_log_decode(const uint8_t *in, uint16_t len, struct hit_record *r, uint8_t *seq)
{
	if (len != HIT_LOG_LEN || in[0] != HIT_LOG_ID || in[1] != HIT_LOG_TAG)
		return 0;
	*seq = in[2];
	r->pad = in[3];
	r->velocity_mode = (uint8_t)(in[4] & 3);
	r->curve = (uint8_t)((in[4] >> 2) & 3);
	r->zone = (uint8_t)((in[4] >> 4) & 1);
	r->raw = (uint16_t)((in[5] << 7) | in[6]);
	r->dt_q8 = (uint32_t)((in[7] << 7) | in[8]);
	r->velocity = (uint16_t)(((uint16_t)(in[9] & 3) << 14) | (in[10] << 7) | in[11]);
	return 1;
}

uint8_t scan_log_encode(uint8_t speed, uint32_t passes_per_s, uint8_t out[SCAN_LOG_LEN])
{
	uint16_t r = passes_per_s > 0x3FFF ? 0x3FFF : (uint16_t)passes_per_s;

	out[0] = HIT_LOG_ID;
	out[1] = SCAN_LOG_TAG;
	out[2] = (uint8_t)(speed & 0x7F);
	out[3] = (uint8_t)(r >> 7);
	out[4] = (uint8_t)(r & 0x7F);
	return SCAN_LOG_LEN;
}

uint8_t scan_log_decode(const uint8_t *in, uint16_t len, uint8_t *speed, uint16_t *passes_per_s)
{
	if (len != SCAN_LOG_LEN || in[0] != HIT_LOG_ID || in[1] != SCAN_LOG_TAG)
		return 0;
	*speed = in[2];
	*passes_per_s = (uint16_t)((in[3] << 7) | in[4]);
	return 1;
}
