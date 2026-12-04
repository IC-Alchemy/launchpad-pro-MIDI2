/* SPDX-License-Identifier: BSD-3-Clause */
/* SPDX-FileCopyrightText: 2026 IC Alchemy */
#ifndef PAD_SCAN_H
#define PAD_SCAN_H

#include <stdint.h>

/* Applies a pads/scan_speed.h speed (sample time and whether passes run back
 * to back); does nothing when it is already the one in use. Main loop only. */
void pad_scan_set_speed(uint8_t speed);

/* Complete passes over the 64 pads since power-up (wraps). */
uint32_t pad_scan_frames(void);

#endif
