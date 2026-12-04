# MIDI-CI, Property Exchange and USB identity

## USB identity

VID `0x1235`, PID `0x4051` + (bootloader device ID − 1), product "Launchpad Pro MIDI 2.0" (the bootloader may add a suffix such as " 16"). The UMP endpoint is "Launchpad Pro MIDI 2.0" with two Function Blocks:

- **Standalone Port** (UMP group 0): pad notes. 16-bit velocity in the MIDI 2.0 Protocol, 7-bit in MIDI 1.0. Pads that share a pitch share one note.
- **MIDI Port** (UMP group 1): bridges to DIN both ways.

On Windows, `midi endpoint list` should show "Launchpad Pro MIDI 2.0", native protocol MIDI 2.0, two Function Blocks. `midi endpoint monitor` shows the 16-bit velocity and 32-bit pressure as you play.

## MIDI-CI

The Standalone Function Block speaks MIDI-CI 1.2 with Property Exchange (PE 1.2, ASCII JSON). Windows calls UMP group 0 **Group 1**. It can ask a peer about Profiles, per section 2.4 of the [Common Rules for MIDI-CI Profiles v1.1](https://midi.org/common-rules-for-midi-ci-profiles), but has none of its own.

Property Exchange handles one request at a time, with messages up to 320 bytes:

| Resource | Get | Set | Subscribe | What it holds |
|---|---|---|---|---|
| `ResourceList` | yes | | | The resources below, with JSON schemas for the settings resources |
| `DeviceInfo` | yes | | | Novation IDs, "Launchpad Pro MIDI 2.0", version 0.1.0.0, serial number = Product Instance ID |
| `ChannelList` | yes | | yes | One entry per active MIDI channel. With two distinct channels, X lists "Standalone Lower" and "Standalone Upper", Y lists "Standalone Left" and "Standalone Right" |
| `X-ScaleSettings` | yes | full and partial | yes | `root` (0 to 11), `scale` (0 to 55), `octave` (0 to 7), `layout`, `absoluteRoot`, `tuning`, `a4Tenths` (4150 to 4660) |
| `X-PlayOptions` | yes | full and partial | yes | `velocityMode`, `velocityCurve`, `pressureMode`, `pressureThreshold` (`low`, `med`, `high`, `instant`), `pressureSmoothing`, `pressureResponse` (`linear`, `firm`, `hard`, `heavy`), `dinMirror`, `channel` (1 to 16). In a split, the second half (upper with X, right with Y) has its own `upperVelocityMode`, `upperVelocityCurve`, `upperPressureMode`, `upperPressureThreshold`, `upperPressureSmoothing` and `upperPressureResponse`, with the same values. `velocityLog` (boolean, off at power-up, never saved) sends a SysEx7 calibration record per pad hit, and once a second the pad scan rate (`src/pads/hit_log.h`). `padScan` (`stock`, `continuous`, `fast`, `faster`, `fastest`; stock at power-up, never saved) is a test of faster pad reading (`src/pads/scan_speed.h`) |
| `X-ScaleList` | yes | | | 56 objects with a `name` field, in `scale` order |
| `X-TuningList` | yes | | | The 29 tunings: `id`, `name`, `degrees`, and `scales` (left out for twelve-note tunings, which offer scales 0 to 25) |
| `X-SurfaceSettings` | yes | full and partial | yes | `palette` and `upperPalette` (`ocean`, `citrus`, `glacier`, `contrast`, `rose`, `amethyst`), `splitMode` (`off`, `x`, `y`), `upperChannel` (1 to 16). The legacy `split` boolean is also accepted |

Partial Sets use `"setPartial":true` and JSON Pointer keys like `"/root"`. One bad field rejects the whole Set with 400. Set bodies can be up to 448 bytes; a longer one gets 413. Each settings resource takes one subscriber. Network MIDI 2.0 over UDP needs a host bridge.

## Trying it with MIDI2Sound

Open **MIDI-CI** in MIDI2Sound on the Launchpad endpoint and click **DISCOVER**. You should get one reply on Group 1 with ResourceList and DeviceInfo at status 200. From the CLI: `midi_monitor_cli --ci-discover --endpoint Launchpad --all-groups`. MIDI2Sound only reads Property Exchange, so use something like the MIDI 2.0 Workbench for Set and Subscribe.

The firmware uses the same [MIT-licensed Microsoft MIDI-CI headers](../src/midici/vendor/README.md) as MIDI2Sound.

## Split details

X splits between rows 4 and 5, Y between columns 4 and 5. The second half gets its own palette and channel (Contrast on channel 2 by default). Pitch mapping stays put. Changing the split releases held notes, and a pitch in both halves sends one note per channel. In a split, button 10 cycles both halves through Ocean / Contrast, Glacier / Rose and Citrus / Amethyst. Each palette is one hue family: brightest on the fifth, then root, third, scale and out-of-scale. A sounding pad goes white.
