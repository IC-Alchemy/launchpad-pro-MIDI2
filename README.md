# Launchpad Pro MIDI 2.0

[![CI](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/actions/workflows/ci.yml/badge.svg)](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/IC-Alchemy/launchpad-pro-MIDI2?include_prereleases)](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/releases)
[![License: BSD-3-Clause](https://img.shields.io/badge/license-BSD--3--Clause-blue)](LICENSE)

Custom firmware for the original Novation Launchpad Pro that turns it into a MIDI 2.0 scale keyboard with 16-bit velocity and 32-bit pressure.

Built for Windows MIDI Services, with a fallback to standard two-port MIDI 1.0 on older hosts. For a synth that supports all the features, check out [Alembic](https://github.com/IC-Alchemy/Alembic_MIDI2_Synth).

**just want to play?** Grab the latest `.syx` from [Releases](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/releases) and skip to [Flash](#flash).

## Features

- **Velocity** — Peak-window, zero-latency, two-stage and fixed modes, each with soft, linear and hard curves.
- **Aftertouch** — Polyphonic, channel or off, with four response curves.
- **29 tunings** — Microtonal, historical, just intonation, Bohlen-Pierce, Carlos scales and more. A4 is adjustable from 415–466 Hz.
- **Scale keyboard** — 5 layouts and dozens of scales, including tuning-specific scales.
- **Split grid** — Horizontal or vertical splits with independent channels, colors, velocity and pressure settings.
- **6 color palettes** with 3 paired presets.
- **DIN support** — Two-way USB/DIN bridge and optional pad output mirroring.
- **MIDI-CI** — Discovery and settings editing from compatible software.

MIDI 2.0 sends each note’s exact pitch, so compatible synths can play microtonal tunings without extra setup. For MIDI 1.0 or DIN, load the same tuning on your synth.

## Getting around

Starts in C major, octave 4, in-key 4ths. Bottom-left pad is middle C.

| Button | What it does |
|---|---|
| `91` / `92` | Octave down/up |
| `93` / `94` | Change root |
| `80` / `70` / `60` | Horizontal split / vertical split / off |
| `50` / `40` / `30` / `20` | Change palette |
| `10` | Cycle paired palettes |

Tap **Setup** to open or close the menu, or hold it to peek.

| Button | Menu |
|---|---|
| `95` | Scale, root, octave and layout |
| `96` | Velocity, pressure, DIN mirror and MIDI channel |
| `97` | Tuning and A4 reference |
| `98` | Palettes and split channels |
| `89` | MIDI-CI device discovery |

everything saves automatically 2 seconds after your last change, once no pads are held.

The Setup LED is **green for MIDI 2.0** and **amber for MIDI 1.0**.

[Full pad map](docs/checkpoint-2-instrument.md) · [MIDI-CI documentation](docs/midi-ci.md)

## Flash

1. Unplug USB and DIN cables.
2. Hold **Setup** while plugging USB directly into your computer.
3. Send the `.syx` using MIDI-OX (Windows), SysEx Librarian (macOS) or `amidi` (Linux).
4. Wait for `upgrading...` to finish and the Launchpad to reboot.

On Linux:

```sh
amidi -p hw:1,0,0 -s build/launchpad_pro.syx -i 2
