"""The recording format, as described in docs/record-format.md.

Damaged bytes are skipped and counted, never guessed. A frame is only returned when its checksum is right.
"""
from __future__ import annotations

import struct
import zlib
from collections import Counter
from dataclasses import dataclass, field
from typing import Iterator, List, Optional, Tuple, Union

VERSION = 1
HEAD = struct.Struct("<2sBBHIq")
OVERHEAD = HEAD.size + 4
MAX_PAYLOAD = 2048
INFO, PLAN, LIGHT, MOTION, TEMPERATURE, EVENT, GAP, MINUTES = range(1, 9)
NAMES = {INFO: "info", PLAN: "plan", LIGHT: "light", MOTION: "motion", TEMPERATURE: "temperature", EVENT: "event", GAP: "gap", MINUTES: "minutes"}
LEDS = {0: "dark", 1: "led1", 2: "led2", 3: "led3"}
SOURCES = {1: "light", 2: "motion", 3: "storage"}


@dataclass
class Frame:
    type: int
    seq: int
    time_us: int
    payload: bytes
    offset: int  # where it starts in the file


@dataclass
class Info:
    board: int
    firmware: str


@dataclass
class Plan:
    hz: int
    chips: int
    slots: List[Tuple[int, str]]  # chip that lights, and its LED


@dataclass
class Light:
    first: int
    ma: List[List[float]]  # [chip][LED]
    settling: List[bool]
    clipped: List[bool]
    values: List[List[int]]  # one row per round. Order: slot, chip, input
    slots: int
    chips: int


@dataclass
class Motion:
    first: int
    hz: int
    range_g: int
    g: List[Tuple[float, float, float]]


@dataclass
class Temperature:
    celsius: float


@dataclass
class Event:
    code: int


@dataclass
class Gap:
    source: str


@dataclass
class Minute:
    """None: nothing was measured in this minute"""
    bpm: Optional[float]
    confidence: Optional[float]  # 0 to 1
    rmssd_ms: Optional[float]
    celsius: Optional[float]
    ratio: Optional[float]  # red against infrared. Not an oxygen level
    motion_mg: Optional[float]
    battery: Optional[float]  # 0 to 1
    worn: bool
    resting: bool
    charging: bool


@dataclass
class Minutes:
    minutes: List[Minute]


Record = Union[Info, Plan, Light, Motion, Temperature, Event, Gap, Minutes]


def frames(data: bytes) -> Iterator[Frame]:
    """Every good frame, in file order."""
    at = 0
    while True:
        at = data.find(b"OP", at)
        if at < 0 or at + OVERHEAD > len(data):
            return
        _, version, kind, size, seq, time_us = HEAD.unpack_from(data, at)
        end = at + HEAD.size + size
        if version == VERSION and size <= MAX_PAYLOAD and end + 4 <= len(data):
            if zlib.crc32(data[at:end]) == int.from_bytes(data[end:end + 4], "little"):
                yield Frame(kind, seq, time_us, data[at + HEAD.size:end], at)
                at = end + 4
                continue
        at += 1


def decode(f: Frame) -> Optional[Record]:
    """The content of a frame. None for a type that this version does not know. ValueError when the content makes no sense."""
    p = f.payload
    try:
        if f.type == INFO:
            return Info(struct.unpack_from("<H", p)[0], p[2:].decode("utf-8", "replace"))
        if f.type == PLAN:
            hz, chips, slots = p[:3]
            _size(p, 3 + 2 * slots)
            return Plan(hz, chips, [(p[3 + 2 * s], LEDS[p[4 + 2 * s]]) for s in range(slots)])
        if f.type == LIGHT:
            first, count, slots, chips = struct.unpack_from("<IBBB", p)
            pa, paths = p[7:13], slots * chips * 2
            step = 1 + 3 * paths
            _size(p, 13 + count * step)
            rows = [p[13 + i * step:13 + (i + 1) * step] for i in range(count)]
            return Light(first, [[x * 62 / 255 for x in pa[i:i + 3]] for i in (0, 3)], [bool(r[0] & 1) for r in rows], [bool(r[0] & 2) for r in rows],
                         [[int.from_bytes(r[1 + 3 * k:4 + 3 * k], "little") for k in range(paths)] for r in rows], slots, chips)
        if f.type == MOTION:
            first, count, hz, range_g = struct.unpack_from("<IBBB", p)
            _size(p, 7 + 6 * count)
            scale = 0.0305e-3 * range_g
            raw = struct.unpack_from(f"<{3 * count}h", p, 7)
            return Motion(first, hz, range_g, [(raw[i] * scale, raw[i + 1] * scale, raw[i + 2] * scale) for i in range(0, 3 * count, 3)])
        if f.type == TEMPERATURE:
            _size(p, 2)
            return Temperature(struct.unpack("<h", p)[0] / 100)
        if f.type == EVENT:
            _size(p, 1)
            return Event(p[0])
        if f.type == GAP:
            _size(p, 1)
            return Gap(SOURCES.get(p[0], str(p[0])))
        if f.type == MINUTES:
            _size(p, 1 + 16 * p[0])
            out = []
            for *values, flags, _ in struct.iter_unpack("<7hBB", p[1:]):
                scaled = [None if v == -0x8000 else v / k for v, k in zip(values, (10, 100, 10, 100, 1000, 1, 100))]
                out.append(Minute(*scaled, bool(flags & 1), bool(flags & 2), bool(flags & 4)))
            return Minutes(out)
    except (struct.error, KeyError, IndexError, ValueError) as e:
        raise ValueError(f"{NAMES.get(f.type, f.type)} frame {f.seq} at byte {f.offset}: {e}") from e
    return None


def _size(p: bytes, want: int) -> None:
    if len(p) != want:
        raise ValueError(f"{len(p)} bytes, expected {want}")


def read(data: bytes) -> Iterator[Tuple[Frame, Record]]:
    """Frames together with their content. Unknown types are left out."""
    for f in frames(data):
        r = decode(f)
        if r is not None:
            yield f, r


def sample_times(blocks: List[Tuple[Frame, Union[Light, Motion]]], hz: float) -> List[List[float]]:
    """Seconds for every sample of light or motion blocks. The rate is measured between blocks that follow each other;
    hz, the promised rate, is only used where no such neighbour exists."""
    out = []
    for i, (f, r) in enumerate(blocks):
        count = len(r.values if isinstance(r, Light) else r.g)
        step = 1 / hz
        for a, b in ((i, i + 1), (i - 1, i)):
            if a >= 0 and b < len(blocks):
                samples, seconds = blocks[b][1].first - blocks[a][1].first, (blocks[b][0].time_us - blocks[a][0].time_us) / 1e6
                if samples > 0 and abs(seconds / samples * hz - 1) < 0.05:
                    step = seconds / samples
                    break
        out.append([f.time_us / 1e6 + k * step for k in range(count)])
    return out


@dataclass
class Summary:
    frames: Counter = field(default_factory=Counter)
    unknown: int = 0
    bad_content: int = 0
    skipped_bytes: int = 0
    missing_frames: int = 0
    gaps: Counter = field(default_factory=Counter)
    seconds: float = 0.0
    settling: int = 0
    clipped: int = 0
    rounds: int = 0

    @property
    def clean(self) -> bool:
        return not (self.bad_content or self.skipped_bytes or self.missing_frames)


def summarize(data: bytes) -> Summary:
    s, end, last, times = Summary(), 0, None, []
    for f in frames(data):
        s.skipped_bytes += f.offset - end
        end = f.offset + OVERHEAD + len(f.payload)
        if last is not None:
            s.missing_frames += max(0, f.seq - last - 1)
        last = f.seq
        times.append(f.time_us)
        try:
            r = decode(f)
        except ValueError:
            s.bad_content += 1
            continue
        if r is None:
            s.unknown += 1
            continue
        s.frames[NAMES[f.type]] += 1
        if isinstance(r, Gap):
            s.gaps[r.source] += 1
        if isinstance(r, Light):
            s.rounds += len(r.values)
            s.settling += sum(r.settling)
            s.clipped += sum(r.clipped)
    s.skipped_bytes += len(data) - end
    s.seconds = (max(times) - min(times)) / 1e6 if times else 0.0
    return s
