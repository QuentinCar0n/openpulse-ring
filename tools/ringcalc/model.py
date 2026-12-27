"""Does the battery fit, and does it last? Geometry and energy of a finger ring, calculated. Nothing here is a measurement.

Every number is one of three kinds, and says which:
  D  read in a datasheet or on the page of a supplier
  C  calculated from the others
  A  assumption, to be replaced by a measurement
"""
from __future__ import annotations

import math
from dataclasses import dataclass, replace
from typing import Dict, List, Optional

# Inner diameter in mm for US ring sizes: 16.51 at size 6, 0.8128 per size (common US scale)
def bore(us: float) -> float:
    return 16.51 + 0.8128 * (us - 6)


@dataclass(frozen=True)
class Cell:
    name: str
    mah: float      # D
    volts: float    # D for the NeoRRow cells (3.6), else A from the charge voltage
    thick: float    # D
    wide: float     # D
    long: float     # D, the supplier does not say whether along the arc or straight

    @property
    def mwh(self) -> float:
        return self.mah * self.volts


# Grepow, curved cells for rings, read on 27 December 2026: https://www.grepow.com/wearables/smart-ring.html and
# https://grepow.com/shaped-battery/curved-battery.html . Stock, price and minimum order are not published.
CELLS = [
    Cell("GRP140422", 6.2, 3.6, 1.4, 4.5, 21.87),
    Cell("GRP140428", 9.4, 3.6, 1.4, 4.5, 27.83),
    Cell("GRP140430", 10.4, 3.6, 1.4, 4.5, 29.79),
    Cell("GRP140432", 11.5, 3.6, 1.4, 4.5, 31.89),
    Cell("GRP1606024", 14, 3.7, 1.52, 6.0, 24.0),
    Cell("GRP1606027", 21, 3.85, 1.52, 6.5, 27.4),
    Cell("GRP1507025", 19, 3.8, 1.5, 7.0, 25.27),
    Cell("GRP170729", 21.5, 3.7, 1.7, 6.5, 29.0),
    Cell("GRP1607030", 27, 3.8, 1.6, 7.0, 30.5),
]


@dataclass(frozen=True)
class Shell:
    """Radial and axial room that is not battery, in mm. All A."""
    outer: float = 0.30     # titanium
    inner: float = 0.30     # titanium or clear resin on the finger side
    glue: float = 0.05      # on each face of the cell
    swell: float = 0.08     # part of the cell thickness kept free
    side: float = 0.40      # wall on each edge
    tabs: float = 0.30      # play and tabs along the width
    ends: float = 2.0       # free arc for cell tabs and protection
    board_arc: float = 28.0 # electronics, optics, contacts and antenna, see board_arc()

    def thickness_for(self, c: Cell) -> float:
        return self.outer + self.inner + 2 * self.glue + c.thick * (1 + self.swell)

    def width_for(self, c: Cell) -> float:
        return c.wide + 2 * self.side + self.tabs

    def arc_left(self, us: float, thick: float) -> float:
        """Arc for the cell, along its middle line"""
        return math.pi * (bore(us) + 2 * (self.inner + self.glue) + thick) - self.board_arc - self.ends


SHELL = Shell()
# Stage A, the measuring ring: printed or machined walls that can be opened, and parts that a person can still repair
SHELL_A = Shell(outer=0.60, inner=0.45, side=0.60, board_arc=30.0)


def fits(c: Cell, us: float, width: float, thickness: float, s: Shell = SHELL) -> bool:
    return s.width_for(c) <= width + 1e-9 and s.thickness_for(c) <= thickness + 1e-9 and c.long <= s.arc_left(us, c.thick)


def best(us: float, width: float, thickness: float, s: Shell = SHELL) -> Optional[Cell]:
    return max((c for c in CELLS if fits(c, us, width, thickness, s)), key=lambda c: c.mwh, default=None)


def made_to_measure(us: float, s: Shell = SHELL) -> Cell:
    """A longer cell of the 4.5 x 1.4 mm family that uses all the arc of this size. Straight line through the four listed cells.
    Nobody sells it: this shows what a custom cell could give."""
    pts = [(c.long, c.mah) for c in CELLS if c.wide == 4.5]
    n, mx, my = len(pts), sum(x for x, _ in pts) / len(pts), sum(y for _, y in pts) / len(pts)
    k = sum((x - mx) * (y - my) for x, y in pts) / sum((x - mx) ** 2 for x, _ in pts)
    long = s.arc_left(us, 1.4)
    return Cell("made to measure", my + k * (long - mx), 3.6, 1.4, 4.5, long)


# --- Area of the parts on the board: a check of Shell.board_arc ---
# mm2 of body, from datasheets (D) unless marked A
PARTS = {
    "nRF54L15 CSP 2.4 x 2.2": 5.3, "MAX86141 2.05 x 1.85": 3.8, "LIS2DUX12 2 x 2": 4.0, "TMP119 0.95 x 1.49": 1.4, "BQ25180 1.6 x 1.1": 1.8,
    "TPS62840 0.97 x 1.47": 1.4, "TPS63900 2.5 x 2.5": 6.3, "flash in WLCSP (A)": 5.0, "crystals (A)": 3.5, "inductors (A)": 5.8,
    "capacitors, resistors, matching (A)": 9.0, "battery protection (A)": 3.0,
}


def board_arc(width: float = 5.0, filled: float = 0.45, optics: float = 0.0, antenna: float = 5.0) -> float:
    """mm of arc. Optics sit on the finger face, behind the parts, so they do not add. filled: part of the area under bodies (A)"""
    return max(sum(PARTS.values()) / filled / width, optics) + antenna


# --- Energy ---
@dataclass(frozen=True)
class Draw:
    """Microwatts taken from the cell while the thing runs"""
    name: str
    uw: float
    kind: str


@dataclass(frozen=True)
class Assume:
    green_ma: float = 10       # A: LED current. Decides the result, and only a bench test can tell
    ir_ma: float = 5           # A
    red_ma: float = 10         # A
    afe: float = 1.0           # A: factor on the datasheet current of the light chip, which is given for shorter flashes
    buck: float = 0.88         # A, datasheet curves reach about 90 %
    led_supply: float = 0.88   # A, TPS63900 at 3.3 V
    cpu_busy: float = 0.001    # A: part of the time at full speed, day and night average
    cpu_mw: float = 8.0        # A
    radio_uw: float = 8.0      # A: a sign of life every 5 s and one transfer a day
    usable: float = 0.85       # A: of the printed capacity, down to cut-off, cold and first ageing


EXPECTED = Assume()
HIGH = Assume(green_ma=20, ir_ma=10, red_ma=20, afe=1.5, buck=0.85, led_supply=0.85, cpu_busy=0.002, radio_uw=16.0, usable=0.75)

FLASH_S = 119.4e-6  # D: 62 mA at 25 Hz takes 185 uA from the LED supply (MAX86141), so one flash lasts this long
LED_V = 3.3         # C: green needs up to 2.8 V, the driver 0.16 V, the chip asks for at least 3.1 V
AFE_UA = {25: 11.0, 50: 23.0, 100: 46.0}  # D: MAX86141, one flash per round, low-power mode, LEDs at 0 mA


def light(name: str, hz: int, flashes: List[float], a: Assume) -> Draw:
    """One measuring mode while it runs. flashes: LED current of each flash of a round, in mA"""
    led = sum(flashes) * 1e-3 * FLASH_S * hz * LED_V / a.led_supply * 1e6
    afe = AFE_UA[hz] * len(flashes) * a.afe * 1.8 / a.buck
    return Draw(name, led + afe, "D+A")


def base(a: Assume, motion_ua: float) -> List[Draw]:
    r = 1.8 / a.buck
    return [
        Draw("processor asleep, 3 uA at 3 V", 9.0 / a.buck, "D"),
        Draw("processor awake", a.cpu_busy * a.cpu_mw * 1000 / a.buck, "A"),
        Draw("charger on standby, 3 uA", 3.0 * 3.7, "D"),
        Draw(f"motion sensor, {motion_ua:g} uA", motion_ua * r, "D"),
        Draw("flash memory asleep", 1.0 * r, "A"),
        Draw("skin temperature, once a minute", 0.2 * r, "C"),
        Draw("Bluetooth", a.radio_uw, "A"),
    ]


@dataclass(frozen=True)
class Profile:
    """What the ring measures in one day"""
    name: str
    night_h: float = 8
    night_hz: int = 25
    night_part: float = 1.0       # part of the night with light
    day_every_min: float = 5      # one window every ... minutes
    day_window_s: float = 30
    sport_min: float = 30
    spo2_part: float = 0.10       # part of the night
    motion_ua: float = 6.5        # D: 50 Hz low-power mode. 3.0: 25 Hz ultralow-power mode


FULL = Profile("all sensors", night_hz=50, day_every_min=5, sport_min=30, spo2_part=0.10)
NORMAL = Profile("normal", night_hz=25, day_every_min=5, sport_min=30, spo2_part=0.05)
SAVER = Profile("saver", night_hz=25, night_part=0.5, day_every_min=15, sport_min=0, spo2_part=0.0, motion_ua=3.0)
PROFILES = [FULL, NORMAL, SAVER]


def modes(p: Profile, a: Assume) -> Dict[str, tuple]:
    """name: (draw while running, hours a day)"""
    awake = 24 - p.night_h - p.sport_min / 60
    return {
        "always on": (Draw("", sum(d.uw for d in base(a, p.motion_ua)), ""), 24.0),
        f"night: infrared, {p.night_hz} Hz": (light("", p.night_hz, [a.ir_ma], a), p.night_h * p.night_part),
        "night: oxygen raw data, red and infrared, 25 Hz": (light("", 25, [a.red_ma, a.ir_ma], a), p.night_h * p.spo2_part),
        f"day: green, 25 Hz, {p.day_window_s:g} s every {p.day_every_min:g} min": (light("", 25, [a.green_ma], a), awake * p.day_window_s / 60 / p.day_every_min),
        "sport: two green flashes, 50 Hz": (light("", 50, [2 * a.green_ma] * 2, a), p.sport_min / 60),
    }


def average_uw(p: Profile, a: Assume) -> float:
    return sum(d.uw * h for d, h in modes(p, a).values()) / 24


def days(c: Cell, p: Profile, a: Assume) -> float:
    return c.mwh * a.usable * 1000 / average_uw(p, a) / 24


def allowed_uw(c: Cell, d: float, a: Assume) -> float:
    return c.mwh * a.usable * 1000 / (24 * d)
