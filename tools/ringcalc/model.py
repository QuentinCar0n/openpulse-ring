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
    "TPS62840 0.97 x 1.47": 1.4, "TPS63900 2.5 x 2.5": 6.3, "memory AT25SL2561C 3.36 x 3.79": 12.7, "lamp switch (A)": 1.0, "crystals (A)": 3.5, "inductors (A)": 5.8,
    "capacitors, resistors, matching (A)": 9.0, "battery protection (A)": 3.0,
}


def board_arc(width: float = 5.0, filled: float = 0.52, optics: float = 0.0, antenna: float = 5.0) -> float:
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
    # nA in the photodiode for 1 mA in the LED: A. Decides the result, and only a finger can tell. Green counts at the photodiode 30 degrees
    # away, red and infrared at the one 60 degrees away, which gets far less light but a cleaner pulse
    green_na: float = 10
    red_na: float = 40
    ir_na: float = 40
    afe: float = 1.0           # A: factor on the current of the light chip. A chart in the datasheet shows more than its table at 25 Hz
    buck: float = 0.88         # A, datasheet curves reach about 90 %
    led_supply: float = 0.88   # A, TPS63900 at 3.3 V
    cpu_busy: float = 0.001    # A: part of the time at full speed, day and night average
    cpu_mw: float = 8.0        # A
    radio_uw: float = 8.0      # A: a sign of life every 5 s and one transfer of the minutes a day
    protection_ua: float = 4.0 # A: protection chip at the cell
    store_uj: float = 0.11     # A: per byte of raw data. 0.055 to write and erase (D: AT25SL2561C), as much for reading sensors and packing
    usable: float = 0.85       # A: of the printed capacity, down to cut-off, cold and first ageing


EXPECTED = Assume()
HIGH = Assume(green_na=5, red_na=20, ir_na=20, afe=1.5, buck=0.85, led_supply=0.85, cpu_busy=0.002, radio_uw=16.0, store_uj=0.22, usable=0.75)

# --- Light: how much does a clean pulse need? The same table and rule as max86141_need() in the firmware ---
# D: signal-to-noise ratio in dB of one flash, read from the first chart on page 8 of the MAX86141 datasheet
CURVE_NA = [30, 100, 300, 1000, 3000, 10000, 30000]
CURVE_DB = {29: [43.8, 54.3, 63.7, 72.4, 77.9, 81.2, 84.1], 59: [47.7, 57.9, 67.1, 75.8, 81.3, 84.5, 87.2], 117: [50.9, 61.2, 70.2, 78.8, 83.7, 87.4, 89.8]}
ON_US = {29: 41.9, 59: 71.2, 117: 129.8}  # D: the LED is on for the flash, 12 us to settle and 0.5 us
MOST_NA, MOST_MA = 12000, 62


def need_na(flash: int, pulse: float, noise: float) -> float:
    """Photodiode current for which the noise of the chip is this part of a pulse that takes this part of the light"""
    want, db = -20 * math.log10(pulse * noise), CURVE_DB[flash]
    if want <= db[0]:
        return CURVE_NA[0]
    for i in range(6):
        if want <= db[i + 1]:
            return min(MOST_NA, CURVE_NA[i] * (CURVE_NA[i + 1] / CURVE_NA[i]) ** ((want - db[i]) / (db[i + 1] - db[i])))
    return MOST_NA


def cheapest(pulse: float, noise: float) -> int:
    return min(ON_US, key=lambda f: need_na(f, pulse, noise) * ON_US[f])


@dataclass(frozen=True)
class Finger:
    """Part of the light that one beat takes away: A. The firmware measures it and sets the light by it"""
    green: float = 0.02
    red: float = 0.005
    ir: float = 0.01


FINGER = Finger()
NOISE = {"green": 0.03, "red": 0.06, "ir": 0.03}  # allowed noise, as a part of the pulse. See docs/battery.md
GREEN_FLASH = 117  # short green flashes would need more current than the LED supply can push


def led_ma(flash: int, pulse: float, noise: float, na_per_ma: float) -> float:
    return min(MOST_MA, need_na(flash, pulse, noise) / na_per_ma)


LED_V = 3.3         # A: green needs up to 2.8 V, more at high current, the driver 0.16 V, the chip asks for at least 3.1 V


def afe_ua(hz: int, flash: int) -> float:
    """Light chip on two inputs, one flash per round, low-power mode. D: 11 uA at 25 Hz for a flash of 14.8 us (LED on for 21.3 us).
    C: longer flashes cost more, 1.76 times at 117 us, from the slopes in the fifth chart on page 8"""
    return 11.0 * hz / 25 * (1 + 0.00745 * (ON_US[flash] - 21.3))


def light(name: str, hz: int, flash: int, ma: List[float], a: Assume) -> Draw:
    """One measuring mode while it runs. ma: LED current of each flash of a round. The chip has one flash length for all of them"""
    led = sum(ma) * 1e-3 * ON_US[flash] * 1e-6 * hz * LED_V / a.led_supply * 1e6
    return Draw(name, led + afe_ua(hz, flash) * len(ma) * a.afe * 1.8 / a.buck, "D+A")


MOTION_UA = 6.5  # D: LIS2DUX12 at 50 Hz, used for 25 Hz too. The datasheet gives 3 uA only for 1.6 Hz


def base(a: Assume) -> List[Draw]:
    r = 1.8 / a.buck
    return [
        Draw("processor asleep, 3 uA at 3 V", 9.0 / a.buck, "D"),
        Draw("processor awake", a.cpu_busy * a.cpu_mw * 1000 / a.buck, "A"),
        Draw("charger on standby, 3 uA", 3.0 * 3.7, "D"),
        Draw(f"battery protection, {a.protection_ua:g} uA", a.protection_ua * 3.6, "A"),
        Draw(f"motion sensor, {MOTION_UA:g} uA", MOTION_UA * r, "D"),
        Draw("light chip asleep, 0.6 uA", 0.6 * r, "D"),
        Draw("memory asleep", 1.0 * r, "A"),
        Draw("skin temperature, four times a minute", 0.8 * r, "C"),
        Draw("Bluetooth", a.radio_uw, "A"),
    ]


@dataclass(frozen=True)
class Profile:
    """What the ring measures in one day"""
    name: str
    night_h: float = 8
    still_h: float = 6            # A: hours awake with a still hand. The firmware uses infrared then, as at night
    rest_part: float = 1.0        # part of the night and of the still hours with light
    oxygen_part: float = 0.15     # part of the night and of the still hours with red next to infrared
    day_every_min: float = 5      # one window every ... minutes
    day_window_s: float = 30
    sport_min: float = 30
    raw: bool = False             # keep raw data, not only the minutes

    @property
    def rest_h(self) -> float:
        return self.night_h + self.still_h

    @property
    def day_h(self) -> float:
        return (24 - self.rest_h - self.sport_min / 60) * self.day_window_s / 60 / self.day_every_min


RICH = Profile("rich", raw=True)
NORMAL = Profile("normal", oxygen_part=0.05)
SAVER = Profile("saver", rest_part=0.5, day_every_min=15, sport_min=0, oxygen_part=0.0)
PROFILES = [RICH, NORMAL, SAVER]


def raw_mb(p: Profile) -> float:
    """MB of raw data a day, packed. Light at 25 rounds a second on two photodiodes. 10 bits a value at rest and 11 while moving:
    firmware/tests/test_pack.c reaches 9.5 and 6.6 (green) to 10.9 (infrared) on artificial signals, frames included. Motion at 25 Hz, only while something moves: A, 30 % of
    the day, 12 bits per axis, where the test reaches 11.6"""
    if not p.raw:
        return 0.0
    light = 25 * 2 * 3600 / 8 * (p.rest_h * (p.rest_part + p.oxygen_part) * 10 + (p.day_h + 2 * p.sport_min / 60) * 11)
    return (light + 25 * 3 * 86400 * 0.30 * 12 / 8) / 1e6


BLOCK, BLOCKS, BLOCKS_MINUTES = 65536, 512, 94  # memory chip, and its division in firmware/examples/sim_ring.c


def raw_days(p: Profile) -> float:
    """Days of raw data that are always there. One block of the area is being erased, and a frame of light (660 bytes) never crosses the end of a
    block, so half a frame is lost in each"""
    return (BLOCKS - BLOCKS_MINUTES - 1) * (BLOCK - 16 - 330) / 1e6 / raw_mb(p)


def minute_days() -> float:
    """Written once an hour: 60 minutes of 16 bytes, one byte for their number, 22 for the frame"""
    return (BLOCKS_MINUTES - 1) * ((BLOCK - 16) // (60 * 16 + 23)) / 24


def modes(p: Profile, a: Assume, f: Finger = FINGER) -> Dict[str, tuple]:
    """name: (draw while running, hours a day)"""
    oxygen = p.rest_h * p.oxygen_part
    rest = cheapest(f.ir, NOISE["ir"])
    both = max(rest, cheapest(f.red, NOISE["red"]))
    ir = lambda flash: led_ma(flash, f.ir, NOISE["ir"], a.ir_na)
    green = lambda noise: led_ma(GREEN_FLASH, f.green, noise, a.green_na)
    return {
        "always on": (Draw("", sum(d.uw for d in base(a)), ""), 24.0),
        "still: infrared": (light("", 25, rest, [ir(rest)], a), p.rest_h * p.rest_part - oxygen),
        "still: red and infrared": (light("", 25, both, [led_ma(both, f.red, NOISE["red"], a.red_na), ir(both)], a), oxygen),
        f"moving: green, {p.day_window_s:g} s every {p.day_every_min:g} min": (light("", 25, GREEN_FLASH, [green(NOISE["green"])], a), p.day_h),
        "sport: two green flashes": (light("", 25, GREEN_FLASH, [green(NOISE["green"] / 2)] * 2, a), p.sport_min / 60),
        "keeping raw data": (Draw("", raw_mb(p) * 1e6 * a.store_uj / 86400 / a.buck, "A"), 24.0),
    }


def average_uw(p: Profile, a: Assume, f: Finger = FINGER) -> float:
    return sum(d.uw * h for d, h in modes(p, a, f).values()) / 24


def days(c: Cell, p: Profile, a: Assume, f: Finger = FINGER) -> float:
    return c.mwh * a.usable * 1000 / average_uw(p, a, f) / 24


def allowed_uw(c: Cell, d: float, a: Assume) -> float:
    return c.mwh * a.usable * 1000 / (24 * d)
