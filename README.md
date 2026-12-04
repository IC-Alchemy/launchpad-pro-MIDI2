# Launchpad Pro MIDI 2.0

[![CI](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/actions/workflows/ci.yml/badge.svg)](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/IC-Alchemy/launchpad-pro-MIDI2?include_prereleases)](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/releases)
[![License: BSD-3-Clause](https://img.shields.io/badge/license-BSD--3--Clause-blue)](LICENSE)

Firmware that turns the original 2015 Novation Launchpad Pro into a USB MIDI 2.0 scale instrument. The pads have 12-bit sensors, so velocity goes out as 16-bit and pressure as 32-bit instead of being squeezed into 7 bits.

It targets Windows MIDI Services. On hosts without MIDI 2.0 it shows up as a plain two-port USB MIDI 1.0 device. [Alembic](https://github.com/IC-Alchemy/Alembic_MIDI2_Synth) is a synth that exercises every feature.

| Stage | What | Status |
|---|---|---|
| 1 | USB MIDI 2.0 transport: new descriptors (alt 0 MIDI 1.0, alt 1 UMP), Group Terminal Blocks, UMP stream discovery, DIN bridge | **Done, tested on hardware.** Results in `docs/checkpoint-1-results.md`. Three checks (5b, 6a, 6c) were deferred to stage 4. |
| 2 | Scale instrument: scale engine, five layouts, 25 scales, velocity modes and curves, poly/channel pressure from the raw ADC, Setup menu, settings saved to flash | **Done and host-tested. Hardware checkpoint pending.** Procedure in `docs/checkpoint-2-instrument.md`. |
| 2b | Two-stage velocity (a fourth velocity mode) and a lower library press threshold | **Done and host-tested.** The thresholds are first guesses, to be tuned from the player's MIDI logs. |
| 2c | Intonation: Pico2Seq's 29 tunings (equal, just, historical temperaments, Indian, xenharmonic), 57 scales, Tuning page, A4 reference, MIDI 2.0 pitch attribute on notes | **Done and host-tested.** Hardware check pending (section 18 of `docs/checkpoint-2-instrument.md`). |
| 2d | Six colour palettes, three paired presets, and a split surface with a palette and MIDI channel for each half. Individual palettes and split settings are available through Property Exchange | **Done and host-tested.** Hardware check pending (section 19 of `docs/checkpoint-2-instrument.md`). |
| 3 | MIDI-CI with Property Exchange (DAW/editor discovery, edit settings from the PC) | **Discovery, Endpoint Inquiry and Property Exchange (Get, Set, Subscribe) implemented and host-tested.** Hardware check with MIDI2Sound pending. |
| 4 | Final hardware pass, including MIDI-CI and the deferred stage 1 checks | Not started. |

The app has 101 KB of flash and 20 KB of RAM. `make` prints the exact flash margin.

## What the firmware does now

- **Play page.** The 8×8 grid is a scale keyboard. Default: C major, octave 4,
  layout "In-key 4ths", bottom-left pad = note 60. Buttons 91/92 change the
  octave, 93/94 change the root.
- **Left round buttons.** From the top, 80 selects X, 70 selects Y, and 60
  turns the split off. Buttons 50, 40, 30, and 20 select Ocean (blue), Citrus
  (gold), Glacier (teal), and Contrast (vermilion) for the primary zone.
  The selected mode and palette are brighter. In either split mode, the
  bottom-left round button (10) cycles both halves through Ocean / Contrast
  (blue / vermilion), Glacier / Rose (teal / rose), and Citrus / Amethyst
  (gold / violet).
- **Palettes.** Ocean is the default. Each palette uses one hue family for all
  lit note roles, including out-of-scale notes. The fifth is brightest, then
  the root, third, other scale notes, and out-of-scale notes. A sounding pad
  is white. Palette tables are in flash and use no RAM.
- **Split.** X divides the grid between rows 4 and 5. Y divides it between
  columns 4 and 5. The primary palette and MIDI channel apply to the whole
  grid with Off selected, the lower half with X, or the left half with Y.
  The other half uses its own palette and channel (Contrast on channel 2 by
  default). Each pad keeps its pitch mapping. Changing the split releases
  held notes. A pitch sounding in two halves on different channels sends one
  note per channel. Channel pressure is sent per channel. Each half also has
  its own velocity mode and curve and its own pressure mode, threshold,
  smoothing and response, so one half can play two-stage velocity with
  firm aftertouch while the other plays instant aftertouch (see "Per-side
  play options" under Playing it).
- **Notes.** Pads send Note On/Off on the "Standalone Port" (UMP group 0) with
  16-bit velocity in the MIDI 2.0 Protocol and 7-bit velocity in the MIDI 1.0
  Protocol. Pads that share a pitch share one note.
- **Pressure.** Poly Pressure, Channel Pressure, or off, from the raw 12-bit
  pad ADC, with hysteresis and a rate cap so a steady hold does not flood the
  port. A response curve sets how hard you must press to reach full pressure
  (Options page row 6, pads 65–68): Linear (the original mapping, full at raw
  3076), Firm (x², full at 3584), Hard (x³, full at 3840; the default) or
  Heavy (x⁴, full at 4032). Firmer curves keep light contact low and leave
  the top of the range for a deliberate press.
- **Velocity modes.** Peak-window (default; highest raw reading in a 3 ms
  window), Zero-latency (the library's peak at the press event), Two-stage
  (time to rise between two thresholds; aimed at the softest playing) and
  Fixed. Each has a Soft, Linear or Hard curve.
- **Intonation.** 29 tunings from the Pico2Seq library: 12-EDO and 11 other
  equal divisions (24, 19, 31, 22, 17, 15, 10, 7, 5, 41, 53), 6 just tunings,
  4 historical temperaments, 3 Indian tunings, Bohlen-Pierce and the three
  Carlos scales, plus an A4 reference from 415.0 to 466.0 Hz. Each tuning
  offers its own scales: the twelve-note tunings offer the 31 classic scales,
  the others their own sets (for example 24-EDO offers Rast, Bayati, Hijaz,
  Saba and All Degrees). See "Notes in other tunings" below.
- **Setup menu.** Tap Setup to open or close, hold it to peek. Button 95 opens
  the Scale page (root, scale, octave, layout, absolute root), button 96 opens
  the Options page (velocity mode and curve, pressure mode, threshold and
  response, DIN
  mirror, MIDI channel; in a split, pads 78 and 88 choose which half it
  edits), button 97 opens the Tuning page (tuning and A4),
  button 98 opens the Surface page for setting and previewing each half's
  palette and selecting its channel. The first six pads of rows 8 and 1 let
  you choose any palette for the second and primary zones respectively. The
  left round buttons also work on that page. The uppermost right-side round
  button (89) opens the MIDI-CI page and scans for peers. Pad 11 rescans,
  and pads 21–28 show peer status.
  Settings are saved to flash 2 s after the last change, once no pad is
  being played.
- **DIN.** The "MIDI Port" (UMP group 1) is bridged to the DIN MIDI ports in
  both directions. With DIN mirror on, pad notes and pressure also go to DIN
  Out as MIDI 1.0.
- **Setup LED.** Green = MIDI 2.0 Protocol active. Amber = anything else
  (MIDI 1.0 Protocol, or USB alternate setting 0).
- **USB identity.** VID `0x1235`, PID `0x4051` + (bootloader device ID − 1),
  product "Launchpad Pro MIDI 2.0" (the bootloader may add a suffix such as
  " 16"). UMP endpoint name "Launchpad Pro MIDI 2.0" with two Function Blocks,
  "Standalone Port" and "MIDI Port".

### Notes in other tunings
Built on Novation's [open Launchpad Pro firmware](https://github.com/dvhdr/launchpad-pro) (BSD, see `LICENSE`). This is an independent project, not made or endorsed by Novation.

**Quick start:** download the latest `.syx` from [Releases](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/releases) and follow [Flash](#flash). You only need to [build](#build) if you want to change the code.

## Status

The USB MIDI 2.0 transport is tested on hardware ([results](docs/checkpoint-1-results.md)). Everything else passes host tests and still needs a hardware check:

| Stage | What | Hardware check |
|---|---|---|
| 2 | Scale engine, five layouts, velocity modes, pressure, Setup menu, saved settings | [checkpoint 2](docs/checkpoint-2-instrument.md) |
| 2b | Two-stage velocity (thresholds are first guesses) | same doc |
| 2c | 29 tunings, 57 scales, A4 reference, MIDI 2.0 pitch attribute | section 18 |
| 2d | Palettes and split surface | section 19 |
| 3 | MIDI-CI and Property Exchange | pending |
| 4 | Final hardware pass | not started |

| Resource | Get | Set | Subscribe | What it holds |
|---|---|---|---|---|
| `ResourceList` | yes | | | The resources below, with JSON schemas for the two settings resources |
| `DeviceInfo` | yes | | | Novation IDs, "Launchpad Pro MIDI 2.0", version 0.1.0.0, serial number = Product Instance ID |
| `ChannelList` | yes | | yes | One entry per active MIDI channel. With two distinct channels, X lists "Standalone Lower" and "Standalone Upper", and Y lists "Standalone Left" and "Standalone Right". |
| `X-ScaleSettings` | yes | full and partial | yes | `root` (0 to 11), `scale` (0 to 60), `octave` (0 to 7), `layout`, `absoluteRoot`, `tuning` (a tuning id), `a4Tenths` (A4 in tenths of a hertz, 4150 to 4660) |
| `X-PlayOptions` | yes | full and partial | yes | `velocityMode`, `velocityCurve`, `pressureMode`, `pressureThreshold` (`low`, `med`, `high`, `instant`), `pressureSmoothing`, `pressureResponse` (`linear`, `firm`, `hard`, `heavy`), `dinMirror`, `channel` (1 to 16), and the second half's `upperVelocityMode`, `upperVelocityCurve`, `upperPressureMode`, `upperPressureThreshold`, `upperPressureSmoothing`, `upperPressureResponse` (same values) |
| `X-ScaleList` | yes | | | 61 objects with a `name` field, in `scale` order |
| `X-TuningList` | yes | | | The 29 tunings: `id`, `name`, `degrees`, and `scales` (the scales it offers, in menu order; left out for twelve-note tunings, which offer scales 0 to 30) |
| `X-SurfaceSettings` | yes | full and partial | yes | `palette` and `upperPalette` (`ocean`, `citrus`, `glacier`, `contrast`, `rose`, `amethyst`), `splitMode` (`off`, `x`, `y`), `upperChannel` (1 to 16). The legacy `split` boolean is also accepted. The primary half's channel is `channel` in `X-PlayOptions` |
## Playing it

The grid is a scale keyboard. It starts in C major, "In-key 4ths" layout, with the bottom-left pad on note 60. Buttons 91 and 92 move the octave, 93 and 94 the root.

- **Velocity:** Peak-window (default, best reading in 3 ms), Zero-latency, Two-stage (for soft playing) or Fixed, each with a Soft, Linear or Hard curve.
- **Pressure:** poly, channel or off, rate-capped so a steady hold doesn't flood the port.
- **Tunings:** 29 from Pico2Seq, including equal divisions from 5 to 53, just, historical, Indian, Bohlen-Pierce and the Carlos scales. A4 runs from 415.0 to 466.0 Hz.
- **Other tunings over MIDI 2.0:** each Note On carries its exact pitch, so a MIDI 2.0 synth plays in tune with no setup. Over DIN and MIDI 1.0 you get note numbers only, so load the same tuning on the synth.
- **DIN:** the "MIDI Port" bridges to DIN both ways. DIN mirror also copies pad notes and pressure to DIN Out.
- **Setup LED:** green means MIDI 2.0 Protocol, amber means anything else.

**Setup menu.** Tap Setup to open or close it, hold to peek. 95 is the scale page, 96 velocity and pressure options, 97 tuning, 98 palettes and split, 89 MIDI-CI. Settings save 2 seconds after your last change.

**Palettes and split** (not checked on hardware yet). The left round buttons, top down: 80 splits X, 70 splits Y, 60 turns the split off. 50, 40, 30 and 20 pick Ocean, Citrus, Glacier or Contrast. Each half of a split gets its own palette and channel.

**Per-side play options** (not checked on hardware yet). In a split, the Options page (96) shows two selector pads in the top-right corner, lit in each half's palette: 78 for the lower half and 88 for the upper half with an X split, 87 for the left half and 88 for the right half with a Y split. Tap one, and the velocity, aftertouch and channel rows edit that half. DIN mirror stays shared. Each half runs its own velocity algorithm and pressure filter, so you can play a lead with Two-stage velocity on one side and a pad with instant aftertouch on the other. A firmware update from an older version gives both halves the settings the grid already had.

The full pad map is in [docs/checkpoint-2-instrument.md](docs/checkpoint-2-instrument.md). MIDI-CI, Property Exchange and USB identity are in [docs/midi-ci.md](docs/midi-ci.md).

## Build

You need an ARM GCC toolchain with C++17, a host `gcc`/`g++`, `make`, and the `tools/libintelhex` submodule.

```sh
git clone --recursive https://github.com/IC-Alchemy/launchpad-pro-MIDI2.git
cd launchpad-pro-MIDI2
sudo apt-get install build-essential gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi
make         # builds build/launchpad_pro.syx
make test    # host unit tests, should end with 0 failures
```

Checked on Ubuntu 24.04 with `arm-none-eabi-gcc` 13.2.1. The build fails if the image runs past `0x0801F800`. On macOS, `brew install --cask gcc-arm-embedded` and the same steps should work, but that's untested.

## Flash

The bootloader sits in protected flash, so a bad image can't brick the unit.

1. Unplug the Launchpad Pro and any DIN cables.
2. Hold Setup while you plug in USB, straight to the computer, not through a VM.
3. Send the `.syx` (from Releases, or `build/launchpad_pro.syx` if you built it) with a SysEx tool: MIDI-OX on Windows, SysEx Librarian on macOS, or `amidi -p hw:1,0,0 -s build/launchpad_pro.syx -i 2` on Linux.
4. The grid scrolls "upgrading...". Leave it until it reboots. If the upload fails, raise the delay between SysEx messages and try again.

Always use the hold-Setup method. Updater tools can't reach the bootloader while the device is in MIDI 2.0 mode. If MIDI-OX can't see the bootloader through Windows MIDI Services, switch the device to the in-box USB Audio driver in Device Manager.

To go back to the factory firmware, flash `resources/Launchpad Pro-1.0.154.syx` the same way.

## How it works

The USB stack and the low-level pad, LED, DIN and flash code live in Novation's closed `lib/launchpad_pro.a`. The Makefile strips its USB descriptor and endpoint objects and links ours instead, so `hal_send_midi` still works in both USB modes. The new API is in `include/midi2.h`.

| Path | What's in it |
|---|---|
| `src/usb/` | Descriptors, class requests, endpoints, Group Terminal Blocks |
| `src/ump/` | UMP codec, transmit queue, receive path, stream discovery |
| `src/midici/` | MIDI-CI responder, initiator, Property Exchange |
| `src/pads/` | Velocity, curves, pad engine |
| `src/scales/` | Scales, layouts, colours, tunings (generated from Pico2Seq) |
| `src/instrument/` | Settings, flash record, menu and play UI |
| `tests/`, `tools/` | Host tests, simulator, image size check |

Hardware: STM32F103RB (Cortex-M3, 72 MHz), 20 KiB RAM, 128 KiB flash. The app occupies `0x08006400` to `0x0801F7FF`, and the page at `0x0801F800` holds saved settings. There's no hardware debugger, because opening the unit risks the pad sensor sheet. Debugging is LEDs, MIDI output and host tests.

## Contributing

Bug reports from people who've flashed it help most. Use the [issue forms](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/issues/new/choose), and take questions to [Discussions](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/discussions). [CONTRIBUTING.md](CONTRIBUTING.md) covers building, testing and pull requests, and [CHANGELOG.md](CHANGELOG.md) lists what changed in each release. Security problems go through [SECURITY.md](SECURITY.md).

## License

BSD 3-Clause, see [LICENSE](LICENSE). Bundled third-party code and its licenses are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Novation and Launchpad are trademarks of Focusrite Audio Engineering Ltd.
