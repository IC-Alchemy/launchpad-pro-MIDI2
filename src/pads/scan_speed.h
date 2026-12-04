/* SPDX-License-Identifier: BSD-3-Clause */
/* SPDX-FileCopyrightText: 2026 IC Alchemy */
#ifndef SCAN_SPEED_H
#define SCAN_SPEED_H

#include <stdint.h>

/* Pad scan speed (X-PlayOptions padScan, RAM only, stock at power-up).
 *
 * The vendor library reads the 64 pads with ADC1 in 4 banks of 16 channels,
 * every channel sampled for 239.5 ADC cycles at a 6 MHz ADC clock (42 us), so
 * one pass over the grid takes about 2.9 ms. After a pass it stops until the
 * main loop's next 1 kHz tick, so each pad is read about every 3 ms.
 *
 *   SCAN_STOCK       the library as it is
 *   SCAN_CONTINUOUS  next pass starts as soon as one ends, same sample time
 *   SCAN_FAST        continuous, 55.5-cycle samples  (pass ~0.9 ms)
 *   SCAN_FASTER      continuous, 28.5-cycle samples  (pass ~0.65 ms)
 *   SCAN_FASTEST     continuous, 13.5-cycle samples  (pass ~0.5 ms)
 *
 * Pass times are worked out from the library code, not measured; the pad
 * sensors may need the long sample time, so shorter ones are a test. */
enum { SCAN_STOCK, SCAN_CONTINUOUS, SCAN_FAST, SCAN_FASTER, SCAN_FASTEST, SCAN_COUNT };

/* STM32F10x ADC_SampleTime code (0..7) for a scan speed */
uint8_t scan_sample_code(uint8_t speed);

/* 1 if a pass starts as soon as the previous one ends */
uint8_t scan_continuous(uint8_t speed);

/* ADC_SMPR1 (channels 10..17) and ADC_SMPR2 (channels 0..9) with every
 * channel set to the sample-time code */
uint32_t scan_smpr1(uint8_t code);
uint32_t scan_smpr2(uint8_t code);

#endif
