"""The phone's side of sending, as described in docs/record-format.md. Knows nothing about Bluetooth: pass every message of the ring to
Phone.message() and send what it returns. Keep areas[...].born and .position, and the next connection goes on where this one ended."""
from __future__ import annotations

import struct
from dataclasses import dataclass, field
from typing import Dict, Optional

from .record import OVERHEAD, frames

ASK, STOP = b"\x01", b"\x03"
STATE, DATA, SKIP, END = 0x81, 0x82, 0x83, 0x84
REASONS = ("all sent", "not on the charger", "stopped", "memory failed", "other memory", "bad request", "connection not secure")


@dataclass
class Area:
    number: int
    born: int = -1
    position: int = 0  # the next byte that we need
    oldest: int = 0
    newest: int = 0
    skipped: int = 0  # bytes that the ring overwrote before we got them, or that sat in a worn block
    data: bytearray = field(default_factory=bytearray)
    ended: Optional[str] = None

    def recording(self) -> bytes:
        """Every good frame that has arrived, ready for a .opb file"""
        d = bytes(self.data)
        return b"".join(d[f.offset:f.offset + OVERHEAD + len(f.payload)] for f in frames(d))


class Phone:
    def __init__(self) -> None:
        self.areas: Dict[int, Area] = {}
        self.charging = False
        self.ring_time_us: Optional[int] = None  # clock of the ring when it wrote its state

    def request(self, number: int) -> bytes:
        """Asks for everything in an area that we do not have yet. Ask for the state first"""
        a = self.areas[number]
        a.ended = None
        return struct.pack("<BBI", 2, number, a.born) + a.position.to_bytes(6, "little")

    def message(self, m: bytes) -> Optional[bytes]:
        """One message of the ring. Returns what to send back, if anything. ValueError when it makes no sense"""
        if len(m) >= 12 and m[0] == STATE and m[1] == 1 and len(m) == 12 + 17 * m[3]:
            self.charging, self.ring_time_us = bool(m[2]), struct.unpack_from("<q", m, 4)[0]
            for i in range(12, len(m), 17):
                a = self.areas.setdefault(m[i], Area(m[i]))
                born = int.from_bytes(m[i + 1:i + 5], "little")
                if born != a.born:  # first contact, or wiped since: start again at the beginning
                    a.born, a.position = born, 0
                a.oldest, a.newest = int.from_bytes(m[i + 5:i + 11], "little"), int.from_bytes(m[i + 11:i + 17], "little")
            return None
        if len(m) < 8 or m[0] not in (DATA, SKIP, END) or (m[0] == END and (len(m) != 9 or m[8] >= len(REASONS))):
            raise ValueError("not a message of the ring")
        if m[0] == END and m[1] not in self.areas:
            raise ValueError(REASONS[m[8]])
        a, position = self.areas[m[1]], int.from_bytes(m[2:8], "little")
        if m[0] == SKIP:
            a.skipped += max(0, position - a.position)
            a.position = max(position, a.position)
        elif position > a.position and (m[0] == DATA or m[8] == 0):  # a message got lost on the way
            return self.request(a.number)
        elif m[0] == DATA:
            a.data += m[8 + a.position - position:]  # what came twice is dropped
            a.position = max(a.position, position + len(m) - 8)
        else:
            a.ended = REASONS[m[8]]
        return None
