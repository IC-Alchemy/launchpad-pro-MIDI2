# Changelog

All notable changes to this firmware are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and version numbers
follow [Semantic Versioning](https://semver.org/). While the version starts
with 0, any release may change settings or MIDI behaviour.

## [Unreleased]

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
