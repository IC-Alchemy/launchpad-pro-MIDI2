/* SPDX-License-Identifier: BSD-3-Clause */
/* SPDX-FileCopyrightText: 2026 IC Alchemy */
#include "platform/pad_scan.h"
#include "pads/scan_speed.h"

/* The vendor library's pad scan (lib/launchpad_pro.a, from disassembly):
 *  - DMA1_Channel1_IRQHandler (c_init.o) copies one 16-channel bank into
 *    ADC_Direct, moves ADCMode to the next bank (0..3), switches the GPIOC
 *    mux, sets SettlingTimeout = 3 and ends with DMA_ClearFlag(DMA1_FLAG_TC1).
 *    When ADCMode wraps to 0 the pass is complete and it sets ADCDataReady.
 *  - TIM2_IRQHandler (50 kHz) starts the next bank once SettlingTimeout has
 *    counted down, but only while ADCDataReady is 0.
 *  - surface_1khz (c_surface.o, main loop) clears ADCDataReady and runs
 *    adc_runMaxSimple (the library's per-pad peak, ADC_Max).
 * Continuous scanning clears ADCDataReady at the end of each pass so the next
 * one starts at once, and sets it again just before surface_1khz so the
 * library still updates ADC_Max every millisecond. Both hooks are linker
 * wraps (Makefile LDFLAGS). */

extern volatile uint8_t ADCDataReady;
extern volatile uint8_t ADCMode;

void __real_DMA_ClearFlag(uint32_t flag);
void __real_surface_1khz(void);
void __wrap_DMA_ClearFlag(uint32_t flag);
void __wrap_surface_1khz(void);

#define DMA1_FLAG_TC1 0x00000002u
#define ADC1_SMPR1 (*(volatile uint32_t *)0x4001240Cu)
#define ADC1_SMPR2 (*(volatile uint32_t *)0x40012410u)

static volatile uint32_t g_frames;
static volatile uint8_t g_continuous;
static volatile uint8_t g_fresh;
static uint8_t g_speed = 0xFF;

void __wrap_DMA_ClearFlag(uint32_t flag)
{
	__real_DMA_ClearFlag(flag);
	if (flag != DMA1_FLAG_TC1 || ADCMode != 0 || !ADCDataReady)
		return;
	g_frames++;
	if (g_continuous)
	{
		g_fresh = 1;
		ADCDataReady = 0;
	}
}

void __wrap_surface_1khz(void)
{
	if (g_fresh)
	{
		g_fresh = 0;
		ADCDataReady = 1;
	}
	__real_surface_1khz();
}

void pad_scan_set_speed(uint8_t speed)
{
	uint8_t code;

	if (speed >= SCAN_COUNT)
		speed = SCAN_STOCK;
	if (speed == g_speed)
		return;
	g_speed = speed;
	code = scan_sample_code(speed);
	ADC1_SMPR1 = scan_smpr1(code);
	ADC1_SMPR2 = scan_smpr2(code);
	g_continuous = scan_continuous(speed);
}

uint32_t pad_scan_frames(void)
{
	return g_frames;
}
