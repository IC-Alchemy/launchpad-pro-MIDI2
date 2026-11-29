# Launchpad Pro MIDI 2.0

[![CI](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/actions/workflows/ci.yml/badge.svg)](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/IC-Alchemy/launchpad-pro-MIDI2?include_prereleases)](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/releases)
[![License: BSD-3-Clause](https://img.shields.io/badge/license-BSD--3--Clause-blue)](LICENSE)

Firmware that turns the original 2015 Novation Launchpad Pro into a USB MIDI 2.0 scale instrument. The pads have 12-bit sensors, so velocity goes out as 16-bit and pressure as 32-bit instead of being squeezed into 7 bits.

It targets Windows MIDI Services. On hosts without MIDI 2.0 it shows up as a plain two-port USB MIDI 1.0 device. [Alembic](https://github.com/IC-Alchemy/Alembic_MIDI2_Synth) is a synth that exercises every feature.

Built on Novation's [open Launchpad Pro firmware](https://github.com/dvhdr/launchpad-pro) (BSD, see `LICENSE`). This is an independent project, not made or endorsed by Novation.

**Quick start:** download the latest `.syx` from [Releases](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/releases) and follow [Flash](#flash). You only need to [build](#build) if you want to change the code.

## Status

The USB MIDI 2.0 transport is tested on hardware ([results](docs/checkpoint-1-results.md)). Everything else passes host tests and still needs a hardware check:

| Stage | What | Hardware check |
|---|---|---|
| 2 | Scale engine, five layouts, velocity modes, pressure, Setup menu, saved settings | [checkpoint 2](docs/checkpoint-2-instrument.md) |
| 2b | Two-stage velocity (thresholds are first guesses) | same doc |
| 2c | 29 tunings, 56 scales, A4 reference, MIDI 2.0 pitch attribute | section 18 |
| 2d | Palettes and split surface | section 19 |
| 3 | MIDI-CI and Property Exchange | pending |
| 4 | Final hardware pass | not started |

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
