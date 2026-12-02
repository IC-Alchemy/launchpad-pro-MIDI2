/* SPDX-License-Identifier: BSD-3-Clause */
/* SPDX-FileCopyrightText: 2026 IC Alchemy */
#include "pads/pad_engine.h"
#include "pads/pad_velocity.h"
#include "pads/hit_log.h"
#include "pads/twostage.h"
#include "platform/pads.h"
#include "instrument/io.h"
#include "instrument/settings.h"
#include "app_defs.h"

#include <stddef.h>
#include <string.h>

/* fractional bits of the pressure filter state */
#define PE_FILT_FRAC 8

enum { PE_IDLE, PE_CAPTURING, PE_HELD };

/* pressure destinations: index into the per-destination send times */
enum { PE_DEST_USB, PE_DEST_DIN, PE_DESTS };

/* note value that makes pressure_send() send channel pressure */
#define PE_CHANNEL 0xFF

/* One per grid pad, indexed by ADC_Max slot (pad_to_adcmax_slot). Pitch,
 * channel and the DIN flag are latched at press so the Note Off always
 * matches the Note On, whatever the layout or settings do meanwhile.
 *
 * A note is a pitch on a channel: HELD pads with the same pitch and channel
 * share one note (one Note On, one Note Off), found by scanning the 64 pads
 * rather than keeping per-note counts. With the split surface the same pitch
 * can sound on two channels at once, as two notes.
 *
 * Poly pressure state (last values sent and when) belongs to a note, not a
 * pad. Every HELD pad keeps a copy of its note's state: a pad joining a
 * sounding note copies it from a pad that already holds the note, and each
 * send updates every holder. So any holder can leave and the others carry
 * on with the right state. */
struct pe_pad
{
    union
    {
        uint32_t press;             /* PE_CAPTURING: ms counter at press */
        uint16_t sent[PE_DESTS];    /* PE_HELD: low 16 bits of the ms counter
                                     * at the pitch's last pressure send */
    } t;
    union
    {
        uint16_t peak;  /* PE_CAPTURING: velocity peak, raised while
                         * capturing. Peak-window: raw 12-bit (seeded
                         * ADC_Max * 4); Zero-latency: the library's 10-bit
                         * ADC_Max */
        uint32_t filt;  /* PE_HELD: filtered raw 12-bit ADC value x 256 (the
                         * peak is spent by then, so they share the word) */
    } v;
    uint16_t sent12;    /* PE_HELD: pitch's last 12-bit pressure on Standalone */
    uint8_t state;      /* PE_IDLE / PE_CAPTURING / PE_HELD */
    uint8_t pitch;      /* latched 0..127 */
    uint8_t ch;         /* latched 0..15 */
    uint8_t din;        /* latched DIN mirror flag */
    uint8_t sent7;      /* PE_HELD: pitch's last 7-bit pressure on DIN */
    uint8_t prof;       /* profile latched when the pad started (0..1) */
};

/* compile-time check of the per-pad RAM budget */
typedef char pe_pad_size_check[(sizeof(struct pe_pad) <= 16) ? 1 : -1];

static struct pe_pad g_pad[64];

/* Channel pressure state per MIDI channel, same meaning as the pad fields,
 * and the HELD pads on that channel. The DIN flag changes only in the menu
 * (or when settings are applied), and both call pe_release_all() first, so
 * the pads on one channel share one destination set. */
struct pe_chan
{
    uint16_t sent[PE_DESTS];
    uint16_t sent12;
    uint8_t sent7;
    uint8_t nheld;
};

/* compile-time check of the channel table's RAM budget (it replaced a
 * 128-byte per-pitch count) */
typedef char pe_chan_size_check[(sizeof(struct pe_chan) <= 8) ? 1 : -1];

static struct pe_chan g_chan[16];

/* the ms counter of the last pressure pass: one pass per new value */
static uint32_t g_tick;
static uint8_t g_ticked;

static const uint16_t *g_adc;
static pe_sounding_fn g_on_sounding;
/* filter coefficient 1/2^k per SMOOTH_* level */
static const uint8_t SMOOTH_K[4] = {1, 3, 5, 6};

/* per zone: velocity mode and curve, pressure mode, threshold, filter
 * coefficient (k of 1/2^k) and response */
struct pe_prof
{
    uint8_t vel_mode;
    uint8_t curve;
    uint8_t press_mode;
    uint8_t threshold;
    uint8_t smooth_k;
    uint8_t response;
};

static struct pe_prof g_prof[PE_PROFILES];
static pe_zone_fn g_zone;

/* Two-stage: the engine, the main loop's current ms (for its callback) and
 * the provider of pitch/channel/DIN at its Note On */
static ts_engine g_ts;
static uint32_t g_now;
static pe_target_fn g_target;
static pe_pitch_fn g_pitch;
static pe_hit_fn g_hit;

static uint8_t slot_to_pad(uint8_t slot)
{
    return (uint8_t)((8 - slot / 8) * 10 + 1 + slot % 8);
}

/* the calibration hook, if any: one record per hit */
static void report_hit(const struct pe_pad *p, uint8_t pad, uint16_t reading, uint32_t dt_q8, uint16_t vel)
{
    struct hit_record r;

    if (g_hit == NULL)
    {
        return;
    }
    r.pad = pad;
    r.zone = p->prof;
    r.velocity_mode = g_prof[p->prof].vel_mode;
    r.curve = g_prof[p->prof].curve;
    r.raw = reading;
    r.dt_q8 = dt_q8;
    r.velocity = vel;
    g_hit(&r);
}

/* the profile a grid pad plays by now */
static uint8_t zone_of(uint8_t pad)
{
    return g_zone != NULL && g_zone(pad) ? 1 : 0;
}

static uint8_t any_two_stage(void)
{
    uint8_t k;

    for (k = 0; k < PE_PROFILES; k++)
    {
        if (g_prof[k].vel_mode == VEL_TWO_STAGE)
        {
            return 1;
        }
    }
    return 0;
}

/* wide: peak is a raw 12-bit peak-window value, else a 10-bit ADC_Max */
static uint16_t velocity(const struct pe_pad *p, uint8_t wide)
{
    const struct pe_prof *f = &g_prof[p->prof];
    uint16_t v;

    if (f->vel_mode == VEL_FIXED)
    {
        return 0xFFFF;
    }
    v = wide ? pad_velocity16_raw12(p->v.peak, PadCalibration[0], PadCalibration[1])
             : pad_velocity16(p->v.peak, PadCalibration[0], PadCalibration[1]);
    return pad_curve(v, f->curve);
}

/* current raw 12-bit ADC sample of a slot's pad */
static uint16_t raw(uint8_t slot)
{
    uint16_t v;

    if (g_adc == NULL)
    {
        return 0;
    }
    v = g_adc[pad_raw_index(slot_to_pad(slot))];
    return v > 4095 ? 4095 : v;
}

/* raise a capturing pad's 12-bit peak with the current raw sample */
static void sample(struct pe_pad *p, uint8_t slot)
{
    uint16_t v = raw(slot);

    if (v > p->v.peak)
    {
        p->v.peak = v;
    }
}

/* the pressure state a fresh pitch (or channel) starts from: 0 sent, and
 * the first send may go at once (16-bit ms, wrap-safe) */
static void pressure_start(uint16_t sent[PE_DESTS], uint16_t now16)
{
    sent[PE_DEST_USB] = (uint16_t)(now16 - PRESSURE_MIN_INTERVAL_MS);
    sent[PE_DEST_DIN] = (uint16_t)(now16 - PRESSURE_MIN_INTERVAL_MS);
}

static void pressure_copy(struct pe_pad *dst, const struct pe_pad *src)
{
    dst->t.sent[PE_DEST_USB] = src->t.sent[PE_DEST_USB];
    dst->t.sent[PE_DEST_DIN] = src->t.sent[PE_DEST_DIN];
    dst->sent12 = src->sent12;
    dst->sent7 = src->sent7;
}

/* same note: pitch and channel */
static uint8_t same_note(const struct pe_pad *a, const struct pe_pad *b)
{
    return a->pitch == b->pitch && a->ch == b->ch;
}

/* another HELD pad sounding p's note, or NULL */
static struct pe_pad *other_holder(const struct pe_pad *p)
{
    uint8_t s;

    for (s = 0; s < 64; s++)
    {
        if (&g_pad[s] != p && g_pad[s].state == PE_HELD && same_note(&g_pad[s], p))
        {
            return &g_pad[s];
        }
    }
    return NULL;
}

/* capture (or zero-latency press) finished: the pad now sounds its pitch.
 * The press time is no longer needed: t now holds pressure send times. */
static void sound_v(struct pe_pad *p, uint16_t vel, uint32_t now)
{
    uint8_t slot = (uint8_t)(p - g_pad);
    struct pe_pad *h = other_holder(p);

    p->state = PE_HELD;
    p->v.filt = (uint32_t)raw(slot) << PE_FILT_FRAC;
    if (g_chan[p->ch].nheld++ == 0)
    {
        /* channel pressure is at 0 here: the last release sent it */
        pressure_start(g_chan[p->ch].sent, (uint16_t)now);
    }
    if (h != NULL)
    {
        /* join the note: take over its pressure state from a holder */
        pressure_copy(p, h);
        return;
    }
    pressure_start(p->t.sent, (uint16_t)now);
    p->sent12 = 0;
    p->sent7 = 0;
    {
        uint16_t pitch79;

        if (g_pitch != NULL && g_pitch(p->pitch, &pitch79))
        {
            io_note_on_pitch(USBSTANDALONE, p->ch, p->pitch, vel, pitch79);
        }
        else
        {
            io_note_on(USBSTANDALONE, p->ch, p->pitch, vel);
        }
    }
    if (p->din)
    {
        io_note_on(DINMIDI, p->ch, p->pitch, vel);
    }
    if (g_on_sounding != NULL)
    {
        g_on_sounding(p->pitch, p->ch, 1);
    }
}

/* capture (or zero-latency press) finished: velocity from the peak */
static void sound(struct pe_pad *p, uint32_t now, uint8_t wide)
{
    uint16_t vel = velocity(p, wide);

    report_hit(p, slot_to_pad((uint8_t)(p - g_pad)), p->v.peak, 0, vel);
    sound_v(p, vel, now);
}

/* a held pad stops sounding its note */
static void silence(struct pe_pad *p)
{
    p->state = PE_IDLE;
    if (g_chan[p->ch].nheld != 0)
    {
        g_chan[p->ch].nheld--;
    }
    if (other_holder(p) != NULL)
    {
        return;
    }
    io_note_off(USBSTANDALONE, p->ch, p->pitch);
    if (p->din)
    {
        io_note_off(DINMIDI, p->ch, p->pitch);
    }
    if (g_on_sounding != NULL)
    {
        g_on_sounding(p->pitch, p->ch, 0);
    }
}

/* Standalone's last value counts as sent-nonzero (for the channel 0) */
static uint8_t usb_nonzero(uint16_t sent12)
{
    return io_port_is_midi2(USBSTANDALONE) ? sent12 != 0 : (sent12 >> 5) != 0;
}

/* a channel's pressure back to 0 on every destination that last got more */
static void channel_zero(uint8_t ch)
{
    struct pe_chan *c = &g_chan[ch];

    if (usb_nonzero(c->sent12))
    {
        io_channel_pressure(USBSTANDALONE, ch, 0);
    }
    if (c->sent7 != 0)
    {
        io_channel_pressure(DINMIDI, ch, 0);
    }
    c->sent12 = 0;
    c->sent7 = 0;
}

/* a HELD pad lets go: its note ends with the last holder, and its channel's
 * pressure goes to 0 at once when it was the channel's last held pad */
static void release_held(struct pe_pad *p)
{
    silence(p);
    if (g_chan[p->ch].nheld == 0)
    {
        channel_zero(p->ch);
    }
}

/* Two-stage engine callback: adc_ch is a raw buffer index (ADC_MAP order) */
static void ts_note(void *ctx, u8 adc_ch, u8 on, u16 vel)
{
    uint8_t pad;
    uint8_t slot;
    struct pe_pad *p;

    (void)ctx;
    if (adc_ch >= PAD_COUNT)
    {
        return;
    }
    pad = ADC_MAP[adc_ch];
    slot = pad_to_adcmax_slot(pad);
    if (slot == PAD_NO_SLOT)
    {
        return;
    }
    p = &g_pad[slot];
    if (!on)
    {
        /* only a pad this engine started is HELD under a Two-stage
         * profile: no orphan Off, and no Off for a pad pe_press started */
        if (p->state == PE_HELD && g_prof[p->prof].vel_mode == VEL_TWO_STAGE)
        {
            release_held(p);
        }
        return;
    }
    if (p->state != PE_IDLE || g_target == NULL)
    {
        return;
    }
    {
        uint8_t ch = 0;
        uint8_t din = 0;
        uint8_t prof = zone_of(pad);
        int16_t pitch;

        /* the other zone's pads belong to pe_press */
        if (g_prof[prof].vel_mode != VEL_TWO_STAGE)
        {
            return;
        }
        pitch = g_target(pad, &ch, &din);

        if (pitch < 0 || pitch > 127)
        {
            return;
        }
        p->pitch = (uint8_t)pitch;
        p->ch = ch & 0x0F;
        p->din = din ? 1 : 0;
        p->prof = prof;
        p->v.peak = 0;
        vel = pad_curve(vel, g_prof[prof].curve);
        report_hit(p, pad, raw(slot), g_ts.last_dt_q8, vel);
        sound_v(p, vel, g_now);
    }
}

static uint8_t interval_passed(uint16_t sent, uint16_t now16)
{
    /* wrap-safe; a value left unsent for exactly n x 65536 ms can be held
     * back by up to PRESSURE_MIN_INTERVAL_MS, which is harmless */
    return (uint16_t)(now16 - sent) >= PRESSURE_MIN_INTERVAL_MS;
}

/* the MIDI 2.0 rule: moved by PRESSURE_HYST, or just reached an end */
static uint8_t changed12(uint16_t p12, uint16_t last)
{
    uint16_t d = (uint16_t)(p12 > last ? p12 - last : last - p12);

    return d >= PRESSURE_HYST || ((p12 == 0 || p12 == 4095) && p12 != last);
}

/* The 7-bit rule: hysteresis around the last value's step. The value moves
 * only when p12 leaves [last7 x 32 - PRESSURE_HYST7, last7 x 32 + 31 +
 * PRESSURE_HYST7], so a pad resting on a step boundary doesn't toggle;
 * 0 and 4095 always reach 0 and 127. */
static uint8_t changed7(uint16_t p12, uint8_t last7)
{
    uint16_t base = (uint16_t)(last7 << 5);

    if (p12 == 0 || p12 == 4095)
    {
        return (uint8_t)(p12 >> 5) != last7;
    }
    return p12 + PRESSURE_HYST7 < base || p12 > base + 31 + PRESSURE_HYST7;
}

static void pressure_out(uint8_t port, uint8_t ch, uint8_t note, uint16_t p12)
{
    if (note == PE_CHANNEL)
    {
        io_channel_pressure(port, ch, pad_pressure32(p12));
    }
    else
    {
        io_poly_pressure(port, ch, note, pad_pressure32(p12));
    }
}

/* Offer the value p12 for a pitch (or PE_CHANNEL) to each destination;
 * sent/sent12/sent7 are that pitch's (or the channel's) state. Standalone
 * follows the MIDI 2.0 or the 7-bit rule by io_port_is_midi2; DIN is always
 * 7-bit. Returns nonzero if the state changed. */
static uint8_t pressure_send(uint16_t sent[PE_DESTS], uint16_t *sent12, uint8_t *sent7,
                             uint8_t ch, uint8_t note, uint8_t din, uint16_t p12, uint16_t now16)
{
    uint8_t changed = 0;

    if (interval_passed(sent[PE_DEST_USB], now16) &&
        (io_port_is_midi2(USBSTANDALONE) ? changed12(p12, *sent12)
                                         : changed7(p12, (uint8_t)(*sent12 >> 5))))
    {
        pressure_out(USBSTANDALONE, ch, note, p12);
        *sent12 = p12;
        sent[PE_DEST_USB] = now16;
        changed = 1;
    }
    if (din && interval_passed(sent[PE_DEST_DIN], now16) && changed7(p12, *sent7))
    {
        pressure_out(DINMIDI, ch, note, p12);
        *sent7 = (uint8_t)(p12 >> 5);
        sent[PE_DEST_DIN] = now16;
        changed = 1;
    }
    return changed;
}

/* a pad's pressure mode, by its latched profile */
static uint8_t press_mode(const struct pe_pad *p)
{
    return g_prof[p->prof].press_mode;
}

/* two HELD pads that share one poly pressure stream */
static uint8_t poly_pair(const struct pe_pad *a, const struct pe_pad *b)
{
    return same_note(a, b) && press_mode(b) == PRESS_POLY;
}

/* Once per new ms value: filter every HELD pad's raw sample by its
 * profile, then send poly pressure (max over the poly pads sharing a note)
 * and channel pressure (max over the channel-mode pads on each channel).
 * CAPTURING pads and pads whose profile has pressure off take no part. */
static void pressure_pass(uint32_t now)
{
    uint8_t list[64];   /* HELD slots, ascending */
    uint16_t val[64];   /* their 12-bit pressure */
    uint8_t n = 0;
    uint8_t slot;
    uint8_t k;
    uint8_t j;
    uint16_t now16 = (uint16_t)now;
    uint16_t start[PE_PROFILES];

    /* read each pass: the trigger calibration is the vendor library's */
    for (k = 0; k < PE_PROFILES; k++)
    {
        start[k] = pad_pressure_start(g_prof[k].threshold, PadCalibration[0]);
    }
    for (slot = 0; slot < 64; slot++)
    {
        struct pe_pad *p = &g_pad[slot];
        const struct pe_prof *f;
        int32_t d;

        if (p->state != PE_HELD)
        {
            continue;
        }
        f = &g_prof[p->prof];
        /* rounded one-pole step: converges to the exact target (the
         * rounding half cancels the shift's floor), no stall short of it */
        d = ((int32_t)raw(slot) << PE_FILT_FRAC) - (int32_t)p->v.filt;
        p->v.filt = (uint32_t)((int32_t)p->v.filt +
                               ((d + (1 << (f->smooth_k - 1))) >> f->smooth_k));
        if (f->press_mode == PRESS_OFF)
        {
            continue;
        }
        list[n] = slot;
        val[n] = pad_pressure_response(
            (uint16_t)((p->v.filt + (1u << (PE_FILT_FRAC - 1))) >> PE_FILT_FRAC), start[p->prof],
            f->response);
        n++;
    }

    for (k = 0; k < n; k++)
    {
        struct pe_pad *r = &g_pad[list[k]];
        uint16_t max = val[k];
        uint8_t shared = 0;

        if (press_mode(r) == PRESS_CHANNEL)
        {
            /* the first channel-mode pad of each channel in slot order
             * speaks for it */
            struct pe_chan *c = &g_chan[r->ch];

            for (j = 0; j < k && !(g_pad[list[j]].ch == r->ch && press_mode(&g_pad[list[j]]) == PRESS_CHANNEL);
                 j++)
            {
            }
            if (j < k)
            {
                continue; /* done with its channel */
            }
            for (j = (uint8_t)(k + 1); j < n; j++)
            {
                if (g_pad[list[j]].ch == r->ch && press_mode(&g_pad[list[j]]) == PRESS_CHANNEL &&
                    val[j] > max)
                {
                    max = val[j];
                }
            }
            (void)pressure_send(c->sent, &c->sent12, &c->sent7, r->ch, PE_CHANNEL, r->din, max, now16);
            continue;
        }

        /* poly: the first poly holder of each note in slot order speaks
         * for it */
        for (j = 0; j < k && !poly_pair(r, &g_pad[list[j]]); j++)
        {
        }
        if (j < k)
        {
            continue; /* done with its group */
        }
        for (j = (uint8_t)(k + 1); j < n; j++)
        {
            if (poly_pair(r, &g_pad[list[j]]))
            {
                shared = 1;
                if (val[j] > max)
                {
                    max = val[j];
                }
            }
        }
        if (pressure_send(r->t.sent, &r->sent12, &r->sent7, r->ch, r->pitch, r->din, max, now16) &&
            shared)
        {
            for (j = (uint8_t)(k + 1); j < n; j++)
            {
                if (poly_pair(r, &g_pad[list[j]]))
                {
                    pressure_copy(&g_pad[list[j]], r);
                }
            }
        }
    }
}

void pe_init(const uint16_t *adc_buffer, pe_sounding_fn on_sounding)
{
    memset(g_pad, 0, sizeof g_pad);
    memset(g_chan, 0, sizeof g_chan);
    g_ticked = 0;
    g_target = NULL;
    g_pitch = NULL;
    g_zone = NULL;
    g_hit = NULL;
    memset(g_prof, 0, sizeof g_prof);
    ts_init(&g_ts);
    g_adc = adc_buffer;
    g_on_sounding = on_sounding;
    pe_configure(VEL_PEAK_WINDOW, CURVE_LINEAR, PRESS_POLY, THRESH_MED);
    pe_set_smoothing(SMOOTH_LIGHT);
    pe_set_response(PRESP_HARD);
}

/* one profile's velocity and pressure modes; entering Two-stage restarts
 * the engine (sends nothing) */
static void configure_one(struct pe_prof *f, uint8_t velocity_mode, uint8_t curve, uint8_t pressure_mode,
                          uint8_t threshold)
{
    if (velocity_mode == VEL_TWO_STAGE && f->vel_mode != VEL_TWO_STAGE)
    {
        ts_init(&g_ts);
    }
    f->vel_mode = velocity_mode;
    f->curve = curve;
    f->press_mode = pressure_mode;
    f->threshold = threshold;
}

static uint8_t smooth_k(uint8_t smoothing)
{
    return SMOOTH_K[smoothing < 4 ? smoothing : SMOOTH_LIGHT];
}

static uint8_t response_of(uint8_t response)
{
    return response < PRESP_COUNT ? response : PRESP_HARD;
}

void pe_configure(uint8_t velocity_mode, uint8_t curve, uint8_t pressure_mode, uint8_t threshold)
{
    uint8_t k;

    for (k = 0; k < PE_PROFILES; k++)
    {
        configure_one(&g_prof[k], velocity_mode, curve, pressure_mode, threshold);
    }
}

void pe_set_smoothing(uint8_t smoothing)
{
    uint8_t k;

    for (k = 0; k < PE_PROFILES; k++)
    {
        g_prof[k].smooth_k = smooth_k(smoothing);
    }
}

void pe_set_response(uint8_t response)
{
    uint8_t k;

    for (k = 0; k < PE_PROFILES; k++)
    {
        g_prof[k].response = response_of(response);
    }
}

void pe_set_profile(uint8_t profile, const struct pe_profile *p)
{
    struct pe_prof *f;

    if (profile >= PE_PROFILES || p == NULL)
    {
        return;
    }
    f = &g_prof[profile];
    configure_one(f, p->velocity_mode, p->curve, p->pressure_mode, p->threshold);
    f->smooth_k = smooth_k(p->smoothing);
    f->response = response_of(p->response);
}

void pe_set_hit(pe_hit_fn fn)
{
    g_hit = fn;
}

void pe_set_zone(pe_zone_fn fn)
{
    g_zone = fn;
}

void pe_set_target(pe_target_fn fn)
{
    g_target = fn;
}

void pe_set_pitch(pe_pitch_fn fn)
{
    g_pitch = fn;
}

void pe_press(uint8_t pad, int16_t pitch, uint8_t ch, uint8_t din_mirror, uint32_t now)
{
    uint8_t slot = pad_to_adcmax_slot(pad);
    uint8_t prof = zone_of(pad);
    struct pe_pad *p;

    if (g_prof[prof].vel_mode == VEL_TWO_STAGE || slot == PAD_NO_SLOT || pitch < 0 || pitch > 127)
    {
        return;
    }
    p = &g_pad[slot];
    if (p->state != PE_IDLE)
    {
        /* a press without a release: end the old note first */
        pe_release(pad, now);
    }
    p->pitch = (uint8_t)pitch;
    p->ch = ch & 0x0F;
    p->din = din_mirror ? 1 : 0;
    p->prof = prof;
    p->t.press = now;
    /* ADC_Max holds this hit's peak until the press callback returns */
    p->v.peak = ADC_Max[slot];
    if (g_prof[prof].vel_mode == VEL_PEAK_WINDOW)
    {
        /* the window keeps a raw 12-bit peak: seed with the 10-bit one x4 */
        p->v.peak = p->v.peak > 1023 ? 4095 : (uint16_t)(p->v.peak * 4);
        p->state = PE_CAPTURING;
    }
    else
    {
        sound(p, now, 0);
    }
}

void pe_release(uint8_t pad, uint32_t now)
{
    uint8_t slot = pad_to_adcmax_slot(pad);
    struct pe_pad *p;

    if (slot == PAD_NO_SLOT)
    {
        return;
    }
    p = &g_pad[slot];
    /* a pad the Two-stage engine started ends when that engine says */
    if (p->state == PE_IDLE || g_prof[p->prof].vel_mode == VEL_TWO_STAGE)
    {
        return;
    }
    if (p->state == PE_CAPTURING)
    {
        /* released inside the window: finish the capture now */
        sample(p, slot);
        sound(p, now, 1);
    }
    if (p->state == PE_HELD)
    {
        release_held(p);
    }
}

void pe_poll(uint32_t now)
{
    uint8_t slot;

    /* peak windows */
    for (slot = 0; slot < 64; slot++)
    {
        struct pe_pad *p = &g_pad[slot];

        if (p->state != PE_CAPTURING)
        {
            continue;
        }
        sample(p, slot);
        if ((uint32_t)(now - p->t.press) >= PEAK_WINDOW_MS)
        {
            sound(p, now, 1);
        }
    }

    /* pressure: once per millisecond (the first poll with a new now) */
    if (g_ticked && now == g_tick)
    {
        return;
    }
    g_ticked = 1;
    g_tick = now;
    if (any_two_stage() && g_adc != NULL)
    {
        g_now = now;
        ts_tick(&g_ts, g_adc, now, ts_note, NULL);
    }
    pressure_pass(now);
}

void pe_release_all(void)
{
    uint8_t slot;
    uint8_t ch;

    for (slot = 0; slot < 64; slot++)
    {
        struct pe_pad *p = &g_pad[slot];

        if (p->state == PE_HELD)
        {
            silence(p);
        }
        /* a pending capture is dropped: no Note On, so no Note Off */
        p->state = PE_IDLE;
    }
    for (ch = 0; ch < 16; ch++)
    {
        g_chan[ch].nheld = 0;
        channel_zero(ch);
    }
    ts_init(&g_ts);
}

void pe_forget_all(void)
{
    uint8_t slot;

    uint8_t ch;

    for (slot = 0; slot < 64; slot++)
    {
        struct pe_pad *p = &g_pad[slot];

        if (p->state != PE_HELD)
        {
            p->state = PE_IDLE;
            continue;
        }
        /* DIN: the last holder of a note ends it, as silence() would */
        p->state = PE_IDLE;
        if (p->din && other_holder(p) == NULL)
        {
            io_note_off(DINMIDI, p->ch, p->pitch);
        }
    }
    for (ch = 0; ch < 16; ch++)
    {
        struct pe_chan *c = &g_chan[ch];

        if (c->sent7 != 0)
        {
            io_channel_pressure(DINMIDI, ch, 0);
        }
        c->sent12 = 0;
        c->sent7 = 0;
        c->nheld = 0;
    }
    ts_init(&g_ts);
}

uint8_t pe_notes_active(void)
{
    uint8_t slot;

    for (slot = 0; slot < 64; slot++)
    {
        if (g_pad[slot].state != PE_IDLE)
        {
            return 1;
        }
    }
    return 0;
}
