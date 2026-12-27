"""The ring in three dimensions, from the numbers of docs/specification.md, and the check that everything fits. Needs CadQuery.
  python ring.py            writes step/*.step and out/*.stl, prints the check, ends with an error if two bodies overlap

A concept: no part of it has been built. Lengths in mm. z is the axis of the ring. Angle 0 is the middle of the battery and 180 the
middle of the electronics. The outline is a plain band with a shallow groove in one edge, which shows where the sensors are."""
import math
import pathlib
import sys
from dataclasses import dataclass

import cadquery as cq

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE / "out"
STEP = HERE / "step"
sys.path.insert(0, str(HERE.parent.parent / "tools"))
from ringcalc import model as m  # noqa: E402


@dataclass(frozen=True)
class Ring:
    us: float
    width: float
    thick: float
    shell: m.Shell
    cell: m.Cell
    board_w: float
    edge: float      # radius of the outer edges

    @property
    def r0(self):
        return m.bore(self.us) / 2

    @property
    def r1(self):
        return self.r0 + self.thick


CELL = {c.name: c for c in m.CELLS}
THIN = Ring(10, 6.09, 2.28, m.SHELL, CELL["GRP140432"], 5.0, 0.8)
MEASURING = Ring(10, 8.5, 3.0, m.SHELL_A, CELL["GRP1607030"], 7.0, 1.1)
FLEX, OPTICS = 0.20, 0.60
POCKET = 0.10    # depth of the pocket in the outer wall above the tallest parts


def tube(ra, rb, w, z=0.0):
    return cq.Workplane("XY").circle(rb).circle(ra).extrude(w).translate((0, 0, z - w / 2))


def arc(ra, rb, w, degrees, middle):
    """Part of a tube, centred on an angle"""
    half = math.radians(degrees / 2)
    far = 4 * rb
    n = 24
    wedge = [(0, 0)] + [(far * math.cos(-half + 2 * half * i / n), far * math.sin(-half + 2 * half * i / n)) for i in range(n + 1)]
    cut = cq.Workplane("XY").polyline(wedge).close().extrude(w + 2).translate((0, 0, -w / 2 - 1))
    return tube(ra, rb, w).intersect(cut).rotate((0, 0, 0), (0, 0, 1), middle)


def on_board(r, size, s, z, inward=False):
    """A flat part on the curved board, s mm along it from its middle. r: radius of the face it stands on"""
    along, across, high = size
    lift = 0 if inward else math.hypot(r, along / 2) - r  # nothing may cut into the curved board
    face = math.sqrt(r * r - along * along / 4) if inward else r + lift
    x = face - high / 2 if inward else face + high / 2
    return cq.Workplane("XY").box(high, along, across).translate((x, 0, z)).rotate((0, 0, 0), (0, 0, 1), 180 + math.degrees(s / r))


# name: (along, across, high), s, z. Bodies from datasheets where docs/specification.md names them, else assumptions
CHIP = {
    "nRF54L15": ((2.4, 2.2, 0.45), -1.6, -1.15), "MAX86141": ((1.85, 2.05, 0.5), 1.5, -1.15), "LIS2DUX12": ((2.0, 2.0, 0.74), 4.3, -1.15),
    "lamp switch": ((1.2, 0.8, 0.5), -1.6, 1.25), "memory": ((3.361, 3.794, 0.517), 9.0, 0.0), "BQ25180": ((1.6, 1.1, 0.5), -7.3, -1.7), "TPS62840": ((1.47, 0.97, 0.5), -7.3, -0.2),
    "TPS63900": ((2.5, 2.5, 0.8), -10.2, -1.0), "protection": ((1.5, 1.5, 0.5), -12.6, 1.4),
}
PASSIVE = {
    "crystal 32 MHz": ((1.6, 1.2, 0.4), 1.4, 0.95), "crystal 32 kHz": ((1.6, 1.0, 0.45), -4.4, 1.7),
    "inductor LED": ((2.0, 1.2, 0.8), -10.2, 1.55), "inductor 1.8 V": ((1.6, 0.8, 0.8), -7.3, 1.2),
}
SMALL = [(s, z) for s in (-4.9, -4.1, -3.4) for z in (-2.0, -1.3, -0.6, 0.1)] + [(s, z) for s in (3.2, 3.9, 4.6, 5.3, 6.0) for z in (0.5, 1.2, 1.9)] + [(6.4, z) for z in (-1.9, -1.2, -0.5)]
# SFH 7016 lamps and VEMD8080 photodiodes, angles around the finger. Each flash has one diode at 30 degrees and one at 60
LAMP, LAMPS, DIODE, DIODES = (1.85, 1.65, 0.6), (-45, 45), (2.5, 4.8, 0.48), (-15, 15)
PADS = ((-11.4, 0.0), (11.4, 0.0))
FEED = 12.0


def make(c: Ring):
    s, r0, r1 = c.shell, c.r0, c.r1
    parts = {}
    body = tube(r0 + s.inner, r1, c.width).edges(cq.selectors.RadiusNthSelector(-1)).fillet(c.edge)
    hollow = tube(r0 - 1, r1 - s.outer, c.width - 2 * s.side)
    notch = cq.Workplane("XZ").center(0, c.width / 2 + 0.45).circle(0.6).extrude(40).rotate((0, 0, 0), (0, 0, 1), -90)  # 0.15 deep: the side wall stays closed
    parts["shell"] = body.cut(hollow).cut(notch)
    if s.outer - POCKET >= 0.2 - 1e-9:  # the LED supply is flat and 0.8 mm high: in a curved ring its ends stand closer to the wall
        parts["shell"] = parts["shell"].cut(arc(r1 - s.outer - 0.1, r1 - s.outer + POCKET, c.width - 2 * s.side, 17, 180 + math.degrees(-10.2 / (r0 + s.inner + OPTICS + FLEX))))
    pads, liner = None, tube(r0, r0 + s.inner, c.width).edges("%CIRCLE").edges(cq.selectors.RadiusNthSelector(0)).fillet(min(0.25, s.inner * 0.8))
    for along, z in PADS:
        p = cq.Workplane("YZ").center(0, z).circle(0.75).extrude(3).translate((r0 - 1, 0, 0)).rotate((0, 0, 0), (0, 0, 1), 180 + math.degrees(along / r0))
        p = p.intersect(tube(r0 + 0.01, r0 + s.inner, c.width))
        pads = p if pads is None else pads.add(p)
    pads = cq.Workplane(obj=cq.Compound.makeCompound(pads.vals()))
    parts["liner"], parts["pads"] = liner.cut(pads), pads
    # the cell lies against the outer wall's glue, with room to swell towards the outside
    ca = r0 + s.inner + s.glue
    angle = math.degrees(c.cell.long / (ca + c.cell.thick / 2))
    parts["cell"] = arc(ca, ca + c.cell.thick, c.cell.wide, angle, 0).edges("|Z").fillet(0.3)
    fa = r0 + s.inner + OPTICS
    parts["board"] = arc(fa, fa + FLEX, c.board_w, math.degrees(s.board_arc / (fa + FLEX / 2)), 180)
    out = fa + FLEX

    def group(items):
        return cq.Workplane(obj=cq.Compound.makeCompound([v for w in items for v in w.vals()]))
    parts["chips"] = group(on_board(out, *CHIP[k]) for k in CHIP)
    parts["passives"] = group([on_board(out, *PASSIVE[k]) for k in PASSIVE] + [on_board(out, (0.6, 0.3, 0.3), a, z) for a, z in SMALL])
    parts["antenna"] = on_board(out, (1.6, 0.8, min(0.7, r1 - s.outer - out - 0.05)), FEED, 0)
    parts["lamp"] = group(on_board(fa, (LAMP[0], LAMP[1], 0.48), math.radians(a) * fa, 0, True) for a in LAMPS)
    parts["diodes"] = group(on_board(fa, DIODE, math.radians(a) * fa, 0, True) for a in DIODES)
    return parts


def cradle(c: Ring):
    """A post that fills the ring, so that no finger can be in it, with two spring pins and a side clip. No magnet."""
    top, low = c.width + 2.5, -c.width / 2
    base = cq.Workplane("XY").circle(19).extrude(9).translate((0, 0, low - 9)).edges(">Z or <Z").fillet(1.6)
    post = cq.Workplane("XY").circle(c.r0 - 0.25).extrude(top).translate((0, 0, low)).faces(">Z").edges().fillet(1.4)
    port = cq.Workplane("XZ").center(0, low - 4.6).slot2D(9.0, 3.2).extrude(12).translate((0, 25, 0))
    clip = arc(c.r1 + 0.05, c.r1 + 1.5, c.width + 1.2, 44, 0).translate((0, 0, 0.6)).edges("|Z").fillet(0.5)
    bump = cq.Workplane("XY").sphere(0.7).translate((c.r1 + 0.45, 0, c.width / 2 + 0.5)).intersect(tube(c.r1 - 1.2, c.r1 + 1, 20))
    pins = None
    for along, z in PADS:
        p = cq.Workplane("YZ").center(0, z).circle(0.45).extrude(0.95).translate((c.r0 - 1.0, 0, 0)).rotate((0, 0, 0), (0, 0, 1), 180 + math.degrees(along / c.r0))
        pins = p if pins is None else pins.add(p)
    pins = cq.Workplane(obj=cq.Compound.makeCompound(pins.vals()))
    return {"cradle": base.cut(port).union(post).union(clip).union(bump), "pins": pins}


def shared(a, b):
    return sum(s.Volume() for s in a.intersect(b).solids().vals())


def check(name, c, parts):
    bad = 0
    names = list(parts)
    for i, a in enumerate(names):
        for b in names[i + 1:]:
            v = shared(parts[a], parts[b])
            if v > 1e-4:
                bad += 1
                print(f"  OVERLAP {name}: {a} and {b}, {v:.4f} mm3")
    box = parts["shell"].val().BoundingBox()
    print(f"{name}: US size {c.us:g}, bore {2 * c.r0:.2f}, band {box.zlen:.2f} x {c.thick:.2f}, outside {box.xlen:.2f} mm")
    ok = abs(box.zlen - c.width) < 0.01 and abs(box.xlen - 2 * c.r1) < 0.01
    room = c.r1 - c.shell.outer - (c.r0 + c.shell.inner + c.shell.glue + c.cell.thick)
    print(f"  free above the cell: {room:.2f} mm, needed for swelling and glue: {c.cell.thick * c.shell.swell + c.shell.glue:.2f}")
    return bad + (not ok) + (room < c.cell.thick * c.shell.swell + c.shell.glue)


def save(name, shape):
    cq.exporters.export(shape, str(OUT / f"{name}.stl"), tolerance=0.003, angularTolerance=0.04)


def main():
    OUT.mkdir(exist_ok=True)
    STEP.mkdir(exist_ok=True)
    bad = 0
    for name, c in (("thin", THIN), ("measuring", MEASURING)):
        parts = make(c)
        bad += check(name, c, parts)
        a = cq.Assembly(name=f"openpulse-ring-{name}")
        for k, p in parts.items():
            save(f"{name}_{k}", p)
            a.add(p, name=k)
        a.export(str(STEP / f"{name}.step"))
        half = cq.Workplane("XY").box(60, 60, 30).translate((0, 0, 15))
        save(f"{name}_shell_half", parts["shell"].cut(half))
        save(f"{name}_liner_half", parts["liner"].cut(half))
        if name == "thin":
            charger = cradle(c)
            for k, p in charger.items():
                save(k, p)
                cq.exporters.export(p, str(STEP / f"{k}.step"))
                for other in ("shell", "liner"):
                    v = shared(p, parts[other])
                    if v > 1e-3 and not (k == "cradle" and other == "shell" and v < 0.6):  # the clip holds by a little spring
                        bad += 1
                        print(f"  OVERLAP {k} and {other}, {v:.3f} mm3")
    for us in range(6, 14):
        c = m.best(us, THIN.width, THIN.thick)
        r = Ring(us, THIN.width, THIN.thick, THIN.shell, c, THIN.board_w, THIN.edge)
        for k, p in make(r).items():
            if k in ("shell", "liner"):
                save(f"size{us:02d}_{k}", p)
    print("fits" if not bad else f"{bad} problems")
    return bad != 0


if __name__ == "__main__":
    sys.exit(main())
