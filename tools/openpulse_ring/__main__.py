"""openpulse-ring info FILE        what is in a recording, and what is missing. Exit code 1 when it is damaged
openpulse-ring csv FILE FOLDER  light, motion and minute tables, on one clock"""
from __future__ import annotations

import argparse
import csv
import pathlib
import sys

from .record import Light, Minutes, Motion, Plan, read, sample_times, summarize


def info(data: bytes) -> int:
    s = summarize(data)
    print(f"length      {s.seconds:.1f} s")
    print("frames      " + ", ".join(f"{k} {v}" for k, v in sorted(s.frames.items())))
    print(f"light       {s.rounds} rounds, {s.settling} while the LED current changed, {s.clipped} at full scale")
    print("gaps        " + (", ".join(f"{k} {v}" for k, v in s.gaps.items()) or "none"))
    print(f"damage      {s.skipped_bytes} bytes skipped, {s.missing_frames} frames missing, {s.bad_content} unreadable, {s.unknown} of unknown type")
    return 0 if s.clean else 1


def table(path: pathlib.Path, header: list, rows) -> int:
    n = 0
    with open(path, "w", newline="") as out:
        w = csv.writer(out)
        w.writerow(header)
        for n, row in enumerate(rows, 1):
            w.writerow(row)
    return n


def light_rows(windows):
    """One row for each flash. The ring changes its light plan all the time, so a table with one column per LED would not work"""
    for number, (plan, blocks) in enumerate(windows):
        for (_, r), times in zip(blocks, sample_times(blocks, plan.hz)):
            for k, t in enumerate(times):
                for s, (_, led) in enumerate(plan.slots):
                    ma = r.ma[0][int(led[3:]) - 1] if led != "dark" else 0.0
                    yield [f"{t:.6f}", number, r.first + k, led, f"{ma:.2f}", *r.values[k][2 * s:2 * s + 2], int(r.settling[k]), int(r.clipped[k])]


def motion_rows(motion):
    for (_, r), times in zip(motion, sample_times(motion, motion[0][1].hz)):
        for k, t in enumerate(times):
            yield [f"{t:.6f}", r.first + k, *(f"{v:.5f}" for v in r.g[k])]


def minute_rows(minutes):
    for f, r in minutes:
        for k, m in enumerate(r.minutes):
            values = ("" if v is None else f"{v:g}" for v in (m.bpm, m.confidence, m.rmssd_ms, m.celsius, m.ratio, m.motion_mg, m.battery))
            yield [f"{f.time_us / 1e6 + 60 * k:.0f}", *values, int(m.worn), int(m.resting), int(m.charging)]


def to_csv(data: bytes, folder: pathlib.Path) -> int:
    folder.mkdir(parents=True, exist_ok=True)
    windows, motion, minutes, early = [], [], [], 0  # a window: the light plan and its blocks
    for f, r in read(data):
        if isinstance(r, Plan):
            windows.append((r, []))
        elif isinstance(r, Light):
            if not windows:  # the memory of the ring is full, and the plan of the oldest light was overwritten
                early += 1
                continue
            if (len(windows[-1][0].slots), 1, 1) != (r.slots, windows[-1][0].chips, r.chips):
                print("a light plan is missing or does not match, so the values have no names", file=sys.stderr)
                return 2
            windows[-1][1].append((f, r))
        elif isinstance(r, Motion):
            motion.append((f, r))
        elif isinstance(r, Minutes):
            minutes.append((f, r))
    if early:
        print(f"{early} light frames left out: their plan is missing, so the values have no names", file=sys.stderr)
        if not windows:
            return 2
    a = table(folder / "light.csv", ["time_s", "window", "round", "led", "led_ma", "in1", "in2", "settling", "clipped"], light_rows(windows))
    b = table(folder / "motion.csv", ["time_s", "sample", "x_g", "y_g", "z_g"], motion_rows(motion))
    c = table(folder / "minutes.csv", ["time_s", "bpm", "confidence", "rmssd_ms", "celsius", "red_infrared_ratio", "motion_mg", "battery", "worn", "resting", "charging"], minute_rows(minutes))
    print(f"{a} flashes, {b} motion samples and {c} minutes in {folder}")
    return 0


def main(argv=None) -> int:
    p = argparse.ArgumentParser(prog="openpulse-ring", description="Reads recordings of the OpenPulse Ring.")
    sub = p.add_subparsers(dest="do", required=True)
    a = sub.add_parser("info", help="what is in a recording, and what is missing")
    a.add_argument("file", type=pathlib.Path)
    a = sub.add_parser("csv", help="write light.csv, motion.csv and minutes.csv")
    a.add_argument("file", type=pathlib.Path)
    a.add_argument("folder", type=pathlib.Path)
    args = p.parse_args(argv)
    try:
        data = args.file.read_bytes()
        return info(data) if args.do == "info" else to_csv(data, args.folder)
    except (OSError, ValueError) as e:
        print(f"openpulse-ring: {e}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
