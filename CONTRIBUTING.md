# Contributing

Thanks for taking a look. This is a small project with one maintainer, so the
process is light. Bug reports from people who have flashed the firmware are
the most useful thing you can send.

## Reporting a bug

Open an issue with the bug report form. Please include:

- the firmware version (the Release you flashed, or the commit you built),
- your host: OS, and Windows MIDI Services version if you're on Windows,
- the Setup menu settings that matter (layout, velocity mode, tuning),
- what you expected and what happened, and a MIDI monitor capture if you have
  one (`midi endpoint monitor` on Windows MIDI Services works well).

Questions and ideas are welcome in
[Discussions](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/discussions)
rather than issues.

## Building and testing

See [Build](README.md#build) in the README. Before you open a pull request:

```sh
make test   # host unit tests, must end with 0 failures
make        # must build build/launchpad_pro.syx and pass the image size check
```

CI runs both on every pull request. The end-to-end suite in `tests/e2e`
also builds against a checkout of MIDI2Sound; it's optional for contributors.

If your change touches timing, USB or the pads, say in the pull request
whether you tried it on a real Launchpad Pro, and what you checked. Host tests
can't catch everything on this hardware.

## Pull requests

- Keep each pull request to one change, and branch from `master`.
- Write commit subjects in the imperative, under about 72 characters
  ("Add pressure smoothing", not "added pressure smoothing"). Use the body to
  say why.
- Add or update host tests in `tests/` for behaviour you change.
- Note user-visible changes under `[Unreleased]` in [CHANGELOG.md](CHANGELOG.md).
- Don't commit build output (`build/`, `.syx`, `.hex`, `.elf`).
- Leave `src/midici/vendor/` as it is. Those files are re-vendored from
  upstream, never edited (see its README).

## Code style

Match the file you're editing. C99 for firmware C, C++17 without exceptions
or RTTI for the MIDI-CI code, no heap allocation, and nothing that blocks in
the 1 ms timer callback. New source files start with an SPDX line:

```c
/* SPDX-License-Identifier: BSD-3-Clause */
```

## License

By contributing you agree that your work is released under this project's
[BSD 3-Clause license](LICENSE).
