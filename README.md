# Launchpad Pro MIDI 2.0

[![CI](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/actions/workflows/ci.yml/badge.svg)](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/IC-Alchemy/launchpad-pro-MIDI2?include_prereleases)](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/releases)
[![License: BSD-3-Clause](https://img.shields.io/badge/license-BSD--3--Clause-blue)](LICENSE)


Turns the original Novation Launchpad Pro into a USB MIDI 2.0 scale instrument—sending 16-bit velocity and 32-bit pressure instead of squashing everything down to 7 bits. It targets Windows MIDI Services, and falls back to a standard two-port USB MIDI 1.0 device on hosts without MIDI 2.0. If you want a synth that exercises every feature, check out [Alembic](https://github.com/IC-Alchemy/Alembic_MIDI2_Synth).

Built on Novation's [open Launchpad Pro firmware](https://github.com/dvhdr/launchpad-pro) (BSD). Independent project—not made or endorsed by Novation.

**Quick start:** grab the latest `.syx` from [Releases](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/releases) and jump to [Flash](#flash). You only need to [build](#build) if you want to hack on the code.

## What it does

The 8×8 grid boots as a scale keyboard in C major, octave 4, "In-key 4ths" layout (bottom-left pad = note 60). Buttons `91`/`92` shift the octave; `93`/`94` shift the root.

- **High-res notes** — Pads send Note On/Off on "Standalone Port" (UMP Group 0) with 16-bit velocity in MIDI 2.0 (7-bit in MIDI 1.0). Pads mapped to the same pitch share one note.
- **Four velocity modes** — Peak-window (default, grabs the highest raw reading in a 3 ms window), Zero-latency (the library's peak at press), Two-stage (timed rise between two thresholds, built for soft playing), and Fixed. Every mode has Soft, Linear, and Hard curves.
- **Tunable aftertouch** — Poly pressure, Channel pressure, or off, straight from the raw 12-bit pad ADCs with hysteresis and rate-capping so holding a pad doesn't flood MIDI. Four response curves (Options row 6, pads `65–68`): Linear (full at raw 3076), Firm (x², 3584), Hard (x³, 3840 — default), and Heavy (x⁴, 4032). Firmer curves keep light touch quiet and save the top range for a real press.
- **29 tunings & microtonal pitch** — Ported from Pico2Seq: 12-EDO plus 11 other equal divisions (5 to 53), 6 just tunings, 4 historical temperaments, 3 Indian tunings, Bohlen-Pierce, and the 3 Carlos scales, with A4 tunable from 415.0 to 466.0 Hz. Twelve-note tunings offer 31 classic scales; other tunings bring their own (e.g., 24-EDO has Rast, Bayati, Hijaz, Saba, and All Degrees). Over MIDI 2.0, every Note On carries its exact pitch attribute so MIDI 2.0 synths play in tune with no setup. Over MIDI 1.0 or DIN it sends note numbers only, so load the same tuning on your synth.
- **Split grid & palettes** — Split the grid horizontally (`X`, rows 4/5) or vertically (`Y`, cols 4/5). Each half gets its own color palette, MIDI channel (secondary defaults to Contrast on ch 2), velocity mode/curve, and pressure settings—so you can play a two-stage lead on one side and instant-aftertouch pads on the other. Each palette uses one hue family (brightest on the 5th, then root, 3rd, scale notes, dimmest out-of-scale; sounding pads turn white). Changing split mode releases held notes cleanly.
- **DIN bridge & mirror** — "MIDI Port" (UMP Group 1) bridges to the hardware DIN jacks both ways. Turn on DIN mirror to also copy pad notes and pressure to DIN Out as MIDI 1.0.
- **Setup LED** — Green = MIDI 2.0 active. Amber = MIDI 1.0 (or USB alt setting 0).

### Quick controls

- **Left round buttons (top down):** `80` = X split, `70` = Y split, `60` = split off. `50`/`40`/`30`/`20` pick Ocean (blue, default), Citrus (gold), Glacier (teal), or Contrast (vermilion) for the primary half. `10` cycles paired split palettes: Ocean/Contrast, Glacier/Rose, Citrus/Amethyst.
- **Setup menu:** Tap **Setup** to open or close, hold to peek. Settings auto-save to flash 2 seconds after your last change (once no pads are held).
  - `95` **Scale** — root, scale, octave, layout, absolute root
  - `96` **Options** — velocity, pressure, DIN mirror, MIDI channel. In a split, two corner pads light up in each half's palette (`78`/`88` for X, `87`/`88` for Y) to choose which half you're editing (DIN mirror stays shared)
  - `97` **Tuning** — tuning and A4 reference
  - `98` **Surface** — pick and preview any of the 6 palettes (first six pads of rows 1 and 8) and channel for each half
  - `89` (top-right round button) **MIDI-CI** — scan for peers (`11` rescans, `21–28` show peer status)

Full pad map: [docs/checkpoint-2-instrument.md](docs/checkpoint-2-instrument.md).

## MIDI-CI & Property Exchange

The firmware supports MIDI-CI Discovery, Endpoint Inquiry, and Property Exchange (Get, Set, Subscribe) so DAWs and editors can discover the Launchpad and edit settings from the PC.

| Resource | Operations | What it holds |
|---|---|---|
| `ResourceList` | Get | Available resources plus JSON schemas for the settings endpoints |
| `DeviceInfo` | Get | Novation IDs, "Launchpad Pro MIDI 2.0", v0.1.0.0, serial = Product Instance ID |
| `ChannelList` | Get, Sub | Active MIDI channels (lists Lower/Upper on X split or Left/Right on Y split when channels differ) |
| `X-ScaleSettings` | Get, Set, Sub | `root` (0–11), `scale` (0–60), `octave` (0–7), `layout`, `absoluteRoot`, `tuning`, `a4Tenths` (4150–4660) |
| `X-PlayOptions` | Get, Set, Sub | `velocityMode`, `velocityCurve`, `pressureMode`, `pressureThreshold` (`low`/`med`/`high`/`instant`), `pressureSmoothing`, `pressureResponse` (`linear`/`firm`/`hard`/`heavy`), `dinMirror`, `channel` (1–16), plus `upper*` equivalents for the second half |
| `X-ScaleList` | Get | 61 scale objects with `name`, in `scale` order |
| `X-TuningList` | Get | 29 tunings: `id`, `name`, `degrees`, and `scales` (omitted for 12-note tunings, which use scales 0–30) |
| `X-SurfaceSettings` | Get, Set, Sub | `palette`, `upperPalette` (`ocean`/`citrus`/`glacier`/`contrast`/`rose`/`amethyst`), `splitMode` (`off`/`x`/`y`; legacy `split` bool accepted), `upperChannel` (1–16) |

**USB identity:** VID `0x1235`, PID `0x4051` + (bootloader device ID − 1), product & UMP endpoint name "Launchpad Pro MIDI 2.0" (the bootloader may append a suffix like " 16") with two Function Blocks: "Standalone Port" and "MIDI Port". Full spec in [docs/midi-ci.md](docs/midi-ci.md).

## Status

| Stage | Scope | Status |
|---|---|---|
| 1 | USB MIDI 2.0 transport (alt 0 MIDI 1.0 / alt 1 UMP), GTBs, stream discovery, DIN bridge | Tested on hardware ([results](docs/checkpoint-1-results.md)) |
| 2 | Scale engine, 5 layouts, velocity modes & curves, raw ADC pressure, Setup menu, flash save | Tested on hardware ([checklist](docs/checkpoint-2-instrument.md)) |
| 2b | Two-stage velocity mode, lower press threshold | Tested on hardware |
| 2c | 29 Pico2Seq tunings, 57 scales, A4 reference, MIDI 2.0 pitch attribute | Tested on hardware |
| 2d | 6 color palettes, 3 paired presets, split surface with per-half settings & PE support | Tested on hardware |
| 3 | MIDI-CI Discovery, Endpoint Inquiry, Property Exchange (Get/Set/Subscribe) | Host-tested & tested on hardware |
| 4 | Final hardware pass | Not started |

## Flash

The bootloader lives in protected flash, so a bad image can't brick the unit.

1. Unplug USB and any DIN cables.
2. Hold **Setup** while plugging USB straight into your computer (skip VMs).
3. Send the `.syx` (from [Releases](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/releases) or `build/launchpad_pro.syx`) using a SysEx tool: MIDI-OX on Windows, SysEx Librarian on macOS, or on Linux:
   ```sh
   amidi -p hw:1,0,0 -s build/launchpad_pro.syx -i 2
   ```
4. Wait while the grid scrolls `"upgrading..."` until it reboots. If it fails, bump up the delay between SysEx messages and try again.

Always use the hold-Setup method—updater tools can't reach the bootloader while the unit is in MIDI 2.0 mode. If MIDI-OX can't see the bootloader under Windows MIDI Services, switch the device to the in-box USB Audio driver in Device Manager.

To go back to stock firmware, flash `resources/Launchpad Pro-1.0.154.syx` the same way.

## Build

Requires an ARM GCC toolchain (C++17), host `gcc`/`g++`, `make`, and the `tools/libintelhex` submodule.

```sh
git clone --recursive [https://github.com/IC-Alchemy/launchpad-pro-MIDI2.git](https://github.com/IC-Alchemy/launchpad-pro-MIDI2.git)
cd launchpad-pro-MIDI2
sudo apt-get install build-essential gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi
make         # builds build/launchpad_pro.syx and prints exact flash margin
make test    # host unit tests (should finish with 0 failures)
```

Tested on Ubuntu 24.04 with `arm-none-eabi-gcc` 13.2.1. The build errors out if the image crosses `0x0801F800`. On macOS, `brew install --cask gcc-arm-embedded` should work, though it's untested.

## Under the hood

Novation's closed `lib/launchpad_pro.a` handles the low-level pad scanning, LEDs, DIN, flash, and USB stack. Our Makefile strips out its USB descriptor and endpoint objects and links ours in their place so `hal_send_midi` still works in both USB modes. The new API lives in `include/midi2.h`.

| Path | What's in it |
|---|---|
| `src/usb/` | Descriptors, class requests, endpoints, Group Terminal Blocks |
| `src/ump/` | UMP codec, TX queue, RX path, stream discovery |
| `src/midici/` | MIDI-CI responder, initiator, Property Exchange |
| `src/pads/` | Velocity modes, curves, pad engine |
| `src/scales/` | Scales, layouts, palettes, tunings (generated from Pico2Seq) |
| `src/instrument/` | Settings, flash record, Setup menu, play UI |
| `tests/`, `tools/` | Host tests, simulator, image size check |

**Hardware:** STM32F103RB (Cortex-M3, 72 MHz), 20 KB RAM, 128 KB flash. The app gets 101 KB (`0x08006400–0x0801F7FF`), with the page at `0x0801F800` holding saved settings. No hardware debugger—cracking the case risks the pad sensor sheet—so debugging is LEDs, MIDI output, and host tests.

## Contributing

Bug reports from people actually flashing and playing it help the most. File bugs via the [issue forms](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/issues/new/choose) and bring questions to [Discussions](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/discussions). See [CONTRIBUTING.md](CONTRIBUTING.md) for dev workflow, [CHANGELOG.md](CHANGELOG.md) for release history, and [SECURITY.md](SECURITY.md) for security reports.

## License

BSD 3-Clause — see [LICENSE](LICENSE). Bundled third-party code and licenses are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Novation and Launchpad are trademarks of Focusrite Audio Engineering Ltd.
