# Security

This firmware runs on a USB MIDI controller, so the main risks are malformed
MIDI or MIDI-CI messages that crash or hang the device, or a firmware image
that has been tampered with.

## Reporting a problem

Please don't open a public issue for a security problem. Use
[private vulnerability reporting](https://github.com/IC-Alchemy/launchpad-pro-MIDI2/security/advisories/new)
on this repository instead. It reaches the maintainer only.

## Supported versions

Only the latest release gets fixes.

## Checking a download

Each release lists the SHA-256 of its `.syx` in `SHA256SUMS.txt`. Only flash
images downloaded from this repository's Releases page.
