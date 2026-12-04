/* SPDX-License-Identifier: BSD-3-Clause */
/* SPDX-FileCopyrightText: 2026 IC Alchemy */
#include "pads/scan_speed.h"

uint8_t scan_sample_code(uint8_t speed)
{
	static const uint8_t CODE[SCAN_COUNT] = {
		7, /* 239.5 cycles: the library's own */
		7,
		5, /* 55.5 */
		4, /* 28.5 */
		3, /* 13.5 */
	};

	return speed < SCAN_COUNT ? CODE[speed] : 7;
}

uint8_t scan_continuous(uint8_t speed)
{
	return speed != SCAN_STOCK && speed < SCAN_COUNT;
}

static uint32_t repeat3(uint8_t code, uint8_t channels)
{
	uint32_t v = 0;
	uint8_t i;

	for (i = 0; i < channels; i++)
		v |= (uint32_t)(code & 7) << (3 * i);
	return v;
}

uint32_t scan_smpr1(uint8_t code)
{
	return repeat3(code, 8);
}

uint32_t scan_smpr2(uint8_t code)
{
	return repeat3(code, 10);
}
