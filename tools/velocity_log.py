#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
# SPDX-FileCopyrightText: 2026 IC Alchemy
"""Decode velocity calibration records (src/pads/hit_log.h) from an Alembic
UMP log (the midi_*.csv the Monitor page's REC chip writes).

    python3 tools/velocity_log.py midi_20261202_101500.csv > hits.csv

Writes one CSV row per hit to stdout and a per-mode summary, plus any gaps in
the sequence numbers (records the Launchpad couldn't send), to stderr. Each
hit also carries the pad scan speed (padScan) in use and how many passes over
the pads the Launchpad made per second, from its once-a-second scan record.
"""
import csv
import sys
from collections import defaultdict

MODES = ["peak_window", "zero_latency", "fixed", "two_stage"]
CURVES = ["soft", "linear", "hard", "3"]
SCAN_SPEEDS = ["stock", "continuous", "fast", "faster", "fastest"]


def sysex7_messages(rows):
    """Yield (time_us, bytes) for each complete SysEx7 message, per source and group."""
    partial = {}
    for row in rows:
        if row.get("mt", "").strip().upper() != "3":
            continue
        words = [int(w, 16) for w in row["words_hex"].split()]
        if len(words) < 2:
            continue
        w0, w1 = words[0], words[1]
        group = (row.get("source", ""), (w0 >> 24) & 0xF)
        status = (w0 >> 20) & 0xF
        count = min((w0 >> 16) & 0xF, 6)
        data = [(w0 >> 8) & 0xFF, w0 & 0xFF,
                (w1 >> 24) & 0xFF, (w1 >> 16) & 0xFF, (w1 >> 8) & 0xFF, w1 & 0xFF][:count]
        t = int(row["time_us"])
        if status == 0:  # complete in one packet
            yield t, bytes(data)
        elif status == 1:  # start
            partial[group] = (t, list(data))
        elif status == 2 and group in partial:  # continue
            partial[group][1].extend(data)
        elif status == 3 and group in partial:  # end
            t0, buf = partial.pop(group)
            buf.extend(data)
            yield t0, bytes(buf)


def decode(msg):
    if len(msg) != 12 or msg[0] != 0x7D or msg[1] != 0x56:
        return None
    return {
        "seq": msg[2],
        "pad": msg[3],
        "mode": MODES[msg[4] & 3],
        "curve": CURVES[(msg[4] >> 2) & 3],
        "zone": "upper" if (msg[4] >> 4) & 1 else "lower",
        "raw": (msg[5] << 7) | msg[6],
        "dt_ms": ((msg[7] << 7) | msg[8]) / 256.0,
        "velocity": ((msg[9] & 3) << 14) | (msg[10] << 7) | msg[11],
    }


def decode_scan(msg):
    if len(msg) != 5 or msg[0] != 0x7D or msg[1] != 0x57:
        return None
    speed = SCAN_SPEEDS[msg[2]] if msg[2] < len(SCAN_SPEEDS) else str(msg[2])
    return speed, (msg[3] << 7) | msg[4]


def main(path):
    with open(path, newline="", encoding="utf-8") as f:
        rows = csv.DictReader(line for line in f if not line.startswith("#"))
        hits = []
        scan = ("", "")  # last scan record: speed, passes per second
        rates = defaultdict(list)
        for t, msg in sysex7_messages(rows):
            sc = decode_scan(msg)
            if sc:
                scan = sc
                rates[sc[0]].append(sc[1])
                continue
            h = decode(msg)
            if h:
                h["time_us"] = t
                h["scan"], h["scan_rate"] = scan
                hits.append(h)

    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(["time_us", "seq", "pad", "zone", "mode", "curve", "raw", "dt_ms", "velocity", "velocity7",
                  "scan", "scan_per_s"])
    gaps = 0
    by_mode = defaultdict(list)
    for i, h in enumerate(hits):
        if i and (hits[i - 1]["seq"] + 1) & 0x7F != h["seq"]:
            gaps += 1
        by_mode[(h["mode"], h["curve"], h["zone"], h["scan"])].append(h)
        out.writerow([h["time_us"], h["seq"], h["pad"], h["zone"], h["mode"], h["curve"],
                      h["raw"], "%.3f" % h["dt_ms"], h["velocity"], h["velocity"] >> 9,
                      h["scan"], h["scan_rate"]])

    print("%d hits, %d sequence gaps" % (len(hits), gaps), file=sys.stderr)
    for speed, rs in sorted(rates.items()):
        rs = sorted(rs)
        print("scan %-10s %d..%d passes per second (median %d)" % (
            speed, rs[0], rs[-1], rs[len(rs) // 2]), file=sys.stderr)
    for (mode, curve, zone, speed), hs in sorted(by_mode.items()):
        raw = sorted(h["raw"] for h in hs)
        vel = sorted(h["velocity"] >> 9 for h in hs)
        line = "%-12s %-6s %-5s %4d hits  raw %d..%d  velocity %d..%d" % (
            mode, curve, zone, len(hs), raw[0], raw[-1], vel[0], vel[-1])
        if speed:
            line += "  scan %s" % speed
        if mode == "two_stage":
            dt = sorted(h["dt_ms"] for h in hs)
            line += "  dt %.2f..%.2f ms" % (dt[0], dt[-1])
        print(line, file=sys.stderr)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: velocity_log.py midi_YYYYMMDD_HHMMSS.csv")
    main(sys.argv[1])
