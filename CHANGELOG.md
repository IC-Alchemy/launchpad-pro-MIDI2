# Changelog

All notable changes to this firmware are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and version numbers
follow [Semantic Versioning](https://semver.org/). While the version starts
with 0, any release may change settings or MIDI behaviour.

## [Unreleased]

### Added
- Per-side play options in a split: each half has its own velocity mode and
  curve and its own pressure mode, threshold, smoothing and response. On the
  Options page, pads 78 (or 87 with a Y split) and 88 choose which half the
  rows edit. Over MIDI-CI, `X-PlayOptions` gains `upperVelocityMode`,
  `upperVelocityCurve`, `upperPressureMode`, `upperPressureThreshold`,
  `upperPressureSmoothing` and `upperPressureResponse`.
- A velocity calibration log: with the new `X-PlayOptions` member
  `velocityLog` on, every pad hit sends a 12-byte SysEx7 record (ID `7D 56`)
  alongside its Note On, with the pad, side, velocity mode and curve, the raw
  reading the velocity came from (peak, or the Two-stage rise time) and the
  16-bit velocity (`src/pads/hit_log.h`). A host that records its MIDI input,
  such as Alembic's Monitor page, can refit the velocity mapping from real
  playing; `tools/velocity_log.py` decodes the records from an Alembic
  log file. Off at every power-up and never saved.
- A pad scan speed test: the `X-PlayOptions` member `padScan` reads the pads
  faster than the vendor library does (about every 3 ms). `continuous` starts
  each pass over the 64 pads as soon as the last one ends; `fast`, `faster`
  and `fastest` also shorten the ADC sample time (55.5, 28.5 and 13.5 cycles
  instead of 239.5), for passes of roughly 0.9, 0.65 and 0.5 ms. While
  `velocityLog` is on, a 5-byte record (ID `7D 57`) reports the passes made
  each second, and `tools/velocity_log.py` shows them. Untested on hardware:
  short sample times may read low or let pads bleed into each other. Stock at
  every power-up and never saved.
- Lydian Dominant is back among the twelve-note scales, right after Melodic
  Minor (Scale page pad 38, `X-ScaleList` index 15), so Alembic presets in
  that scale set it on the Launchpad too.

### Changed
- The saved settings record is version 9 (32 bytes). A version 7 record loads
  with both halves using the settings the grid had. Records from versions 6
  to 8 keep their scale: indices from 15 on move up one to make room for
  Lydian Dominant. `X-ScaleSettings` and `X-ScaleList` indices from 15 on
  move up one the same way.
- Property Exchange Set bodies can be up to 448 bytes (was 256), so a full
  `X-PlayOptions` body fits.

## [0.10.0-alpha] - 2026-11-29

### Added
- MIDI-CI 1.2 responder and initiator on the Standalone Function Block, with
  Property Exchange: `DeviceInfo`, `ChannelList`, `X-ScaleSettings`,
  `X-PlayOptions`, `X-ScaleList` and `X-SurfaceSettings`, with Set and
  Subscribe where each resource supports them.
- Profile inquiry aligned with the Common Rules for MIDI-CI Profiles v1.1.
- Instant aftertouch: pressure from first contact.
- 29 tunings and 56 scales from Pico2Seq, an A4 reference from 415 to 466 Hz,
  and the MIDI 2.0 pitch attribute on every Note On.
- Eight colour palettes and a split surface, with buttons on the left column.
- Two-stage velocity with a log curve, and pressure smoothing.
- GitHub Actions CI and a tag-driven release workflow.

### Changed
- Development notes, plans and raw MIDI captures moved to `docs/dev/`.

### Removed
- Prebuilt test images from the source tree. Images are published on the
  Releases page.
- Travis CI, Vagrant and Eclipse setup inherited from the original firmware.

## [0.9.0-alpha] - 2026-11-24

First public test build.

### Added
- USB MIDI 2.0 (UMP) transport with Group Terminal Blocks, falling back to
  USB MIDI 1.0 on hosts without MIDI 2.0.
- Scale instrument: five layouts, root and octave buttons, Setup menu and
  saved settings.
- 16-bit velocity with three detection algorithms, and 32-bit pressure.
- DIN bridge on the MIDI Port.

[Unreleased]: https://github.com/IC-Alchemy/launchpad-pro-MIDI2/compare/v0.10.0-alpha...HEAD
[0.10.0-alpha]: https://github.com/IC-Alchemy/launchpad-pro-MIDI2/compare/v0.9.0-alpha...v0.10.0-alpha
[0.9.0-alpha]: https://github.com/IC-Alchemy/launchpad-pro-MIDI2/releases/tag/v0.9.0-alpha
