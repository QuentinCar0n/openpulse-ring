"""python3 figures.py        draws docs/pictures/*.svg, each in a light and a dark version

Every number comes from ringcalc, from the parts list of the model or from the simulated recording (make -C ../firmware demo).
Standard library only. tests/test_figures.py checks that the files in docs/ are up to date."""
import math
import pathlib
import sys

from openpulse_ring import Light, Plan, read, sample_times
from ringcalc import model as m

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE.parent / "docs" / "pictures"
DEMO = HERE.parent / "firmware" / "build" / "demo.opb"
THEMES = {
    "light": dict(bg="#f3f4f2", ink="#15191a", soft="#5a6462", line="#8d9896", grid="#dde1de", box="#ffffff", edge="#cfd5d2", key="#1f5b45", keyink="#ffffff",
                  mark="#257de0", green="#008a17", red="#ec4647", ir="#6a4ce2", metal="#8f9694", cell="#c9ced0", board="#1f5b45", resin="#cfe3e6", chip="#30373a", skin="#eccdb8", blood="#c9483f", bone="#f7f1e6"),
    "dark": dict(bg="#0d1011", ink="#eef2f0", soft="#9aa6a3", line="#6d7977", grid="#23292a", box="#171c1d", edge="#313a3a", key="#5fb394", keyink="#08120e",
                 mark="#338ced", green="#0aac23", red="#eb6263", ir="#9887ef", metal="#8b9391", cell="#5d6669", board="#3f8f72", resin="#2b4247", chip="#aeb7b5", skin="#5b4335", blood="#c9483f", bone="#a89f8f"),
}
FONT = "-apple-system, 'SF Pro Text', Inter, 'Helvetica Neue', Arial, sans-serif"


def text(x, y, s, size, fill, weight=400, anchor="middle"):
    return f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" font-weight="{weight}" fill="{fill}" text-anchor="{anchor}">{s}</text>'


def rect(x, y, w, h, fill, r=0, stroke="none", sw=0):
    return f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="{r}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}"/>'


def line(x0, y0, x1, y1, c, w=1, dash=""):
    return f'<line x1="{x0:.1f}" y1="{y0:.1f}" x2="{x1:.1f}" y2="{y1:.1f}" stroke="{c}" stroke-width="{w}"' + (f' stroke-dasharray="{dash}"' if dash else "") + "/>"


def path(points, c, w=2):
    return f'<path d="M{" L".join(f"{x:.1f} {y:.1f}" for x, y in points)}" fill="none" stroke="{c}" stroke-width="{w}" stroke-linejoin="round" stroke-linecap="round"/>'


def page(w, h, t, title, body):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" role="img" aria-label="{title}" font-family="{FONT}">'
            f'<title>{title}</title>' + rect(0, 0, w, h, t["bg"]) + "".join(body) + "</svg>\n")


def days(t):
    rows = [("6.09 x 2.28 mm, thin ring", m.best(10, 6.09, 2.28)), ("7.1 x 2.35 mm", m.best(10, 7.1, 2.35)), ("7.6 x 2.35 mm", m.best(10, 7.6, 2.35)),
            ("8.5 x 3.0 mm, measuring ring", m.best(10, 8.5, 3.0, m.SHELL_A))]
    return ranges(t, rows, "Days on one charge, all sensors on", "Calculated for US size 10.", "Calculated battery life for four band sizes")


def sizes(t):
    return ranges(t, [(f"US size {us}", m.best(us, 6.09, 2.28)) for us in range(6, 14)], "The same thin ring for other fingers",
                  "Calculated days for 6.09 x 2.28 mm, all sensors on.", "Calculated battery life of the thin ring for US sizes 6 to 13", 72)


def ranges(t, rows, title, note, alt, step=100):
    """Battery life: from the high case to the expected case"""
    x0, k, top = 470, 33.0, 190
    out = [text(60, 62, title, 32, t["ink"], 600, "start"), text(60, 98, note + " Left end: high case. Right end: expected case.", 21, t["soft"], 400, "start")]
    bottom = top + step * len(rows) - 30
    out += [rect(x0 + 12 * k, top - 40, 3 * k, bottom - top + 40, t["key"]).replace("/>", ' opacity="0.16"/>'), text(x0 + 13.5 * k, top - 52, "Goal: 12 to 15 days", 20, t["ink"], 600)]
    for d in range(0, 31, 5):
        out += [line(x0 + d * k, top - 40, x0 + d * k, bottom, t["grid"]), text(x0 + d * k, bottom + 32, d, 19, t["soft"])]
    for i, (name, c) in enumerate(rows):
        y, lo, hi = top + step * i, m.days(c, m.FULL, m.HIGH), m.days(c, m.FULL, m.EXPECTED)
        out += [text(60, y + 4, name, 23, t["ink"], 600, "start"), text(60, y + 33, f"{c.mah:g} mAh", 20, t["soft"], 400, "start"),
                line(x0 + lo * k, y + 8, x0 + hi * k, y + 8, t["mark"], 6)]
        for v, dx, a in ((lo, -18, "end"), (hi, 18, "start")):
            out += [f'<circle cx="{x0 + v * k:.1f}" cy="{y + 8}" r="9" fill="{t["mark"]}" stroke="{t["bg"]}" stroke-width="2"/>', text(x0 + v * k + dx, y + 15, f"{v:.0f}", 23, t["ink"], 600, a)]
    return page(1500, bottom + 70, t, alt, out)


def power(t):
    names = {"always on": "Always on: processor, motion, radio", "night": "Night: infrared, 50 Hz", "night: oxygen": "Night: red and infrared", "day": "Day: green, 30 s every 5 min", "sport": "Sport: green, 30 min"}
    e = [(k, d.uw * h / 24) for k, (d, h) in m.modes(m.FULL, m.EXPECTED).items()]
    label = lambda k: names["night: oxygen"] if "oxygen" in k else names[k.split(":")[0]]
    e = sorted(((label(k), v) for k, v in e), key=lambda x: -x[1])
    total = sum(v for _, v in e)
    allowed = m.allowed_uw(m.CELLS[3], 12, m.EXPECTED)
    x0, k, top = 520, 5.4, 170
    out = [text(60, 62, f"Where {total:.0f} microwatts go", 32, t["ink"], 600, "start"),
           text(60, 98, f"Average over a day, all sensors on, expected case, calculated. 12 days in the thin ring allow {allowed:.0f}.", 21, t["soft"], 400, "start")]
    for i, (n, v) in enumerate(e):
        y = top + 62 * i
        out += [text(60, y + 8, n, 23, t["ink"], 400, "start"), f'<path d="M{x0} {y - 12} h{v * k - 4:.1f} a4 4 0 0 1 4 4 v16 a4 4 0 0 1 -4 4 h{-(v * k - 4):.1f} z" fill="{t["mark"]}"/>',
                text(x0 + v * k + 14, y + 8, f"{v:.0f}", 23, t["ink"], 600, "start")]
    out.append(line(x0, top - 30, x0, top + 62 * len(e) - 30, t["line"]))
    return page(1000, top + 62 * len(e) + 10, t, "Calculated average power by use, in microwatts", out)


def stack(t):
    """The layers of both rings, to scale"""
    k, base = 175, 640
    b, a = m.SHELL, m.SHELL_A
    cb, ca = m.CELLS[3], m.CELLS[8]
    cols = [
        ("Thin ring, at the battery", 2.28, [("Resin", b.inner, "resin"), ("Glue", b.glue, None), ("Cell", cb.thick, "cell"), ("Room to swell, glue", None, None), ("Titanium", b.outer, "metal")]),
        ("Thin ring, at the sensors", 2.28, [("Resin window", b.inner, "resin"), ("Lamp, photodiodes", 0.60, "green"), ("Flexible board", 0.20, "board"), ("Chips", 0.80, "chip"), ("Glue, play", None, None), ("Titanium", b.outer, "metal")]),
        ("Measuring ring, at the battery", 3.0, [("Inner wall", a.inner, "resin"), ("Glue", a.glue, None), ("Cell", ca.thick, "cell"), ("Room to swell, glue", None, None), ("Outer wall", a.outer, "metal")]),
    ]
    out = [text(60, 62, "What lies between finger and air", 32, t["ink"], 600, "start"), text(60, 98, "Layers to scale, in millimetres. Design values, nothing built.", 21, t["soft"], 400, "start")]
    for i, (title, total, layers) in enumerate(cols):
        x, w, y = 60 + 500 * i, 190, base
        known = sum(v for _, v, _ in layers if v)
        for name, v, c in layers:
            v = total - known if v is None else v
            h = v * k
            y -= h
            if c:
                out.append(rect(x, y + 1, w, h - 2, t[c], 2))
            if v >= 0.045:
                out += [text(x + w + 18, y + h / 2 + 7, name, 20, t["ink"], 400, "start"), text(x + w + 250, y + h / 2 + 7, f"{v:.2f}", 20, t["soft"], 400, "end")]
        out += [text(x, base + 74, title, 22, t["ink"], 600, "start"), text(x, base + 104, f"{total:.2f} mm", 22, t["soft"], 400, "start")]
    out += [rect(40, base + 3, 1480, 36, t["skin"], 6), text(780, base + 28, "Finger", 20, t["ink"], 600)]
    return page(1560, base + 135, t, "Layers of the thin ring and the measuring ring, to scale", out)


def sector(cx, cy, ra, rb, mid, span, fill):
    a, b = math.radians(mid - span / 2), math.radians(mid + span / 2)
    p = lambda r, w: f"{cx + r * math.cos(w):.2f} {cy - r * math.sin(w):.2f}"
    big = int(span > 180)
    return f'<path d="M{p(ra, a)} L{p(rb, a)} A{rb:.2f} {rb:.2f} 0 {big} 0 {p(rb, b)} L{p(ra, b)} A{ra:.2f} {ra:.2f} 0 {big} 1 {p(ra, a)} Z" fill="{fill}"/>'


def layout(t):
    """Size 10 seen along the finger, and the light in the finger"""
    k, cx, cy = 26.0, 420, 480
    s, c = m.SHELL, m.CELLS[3]
    r0 = m.bore(10) / 2
    out = [text(60, 62, "Around the finger", 32, t["ink"], 600, "start"), text(60, 98, "Thin ring, US size 10, to scale. Concept, not built.", 21, t["soft"], 400, "start")]
    ring = lambda ra, rb, col: f'<path fill-rule="evenodd" fill="{col}" d="M{cx - rb * k:.1f} {cy} a{rb * k:.1f} {rb * k:.1f} 0 1 0 {2 * rb * k:.1f} 0 a{rb * k:.1f} {rb * k:.1f} 0 1 0 {-2 * rb * k:.1f} 0 Z M{cx - ra * k:.1f} {cy} a{ra * k:.1f} {ra * k:.1f} 0 1 0 {2 * ra * k:.1f} 0 a{ra * k:.1f} {ra * k:.1f} 0 1 0 {-2 * ra * k:.1f} 0 Z"/>'
    out += [f'<circle cx="{cx}" cy="{cy}" r="{r0 * k - 5:.1f}" fill="{t["skin"]}"/>', f'<circle cx="{cx}" cy="{cy - 40}" r="{3.9 * k:.1f}" fill="{t["bone"]}"/>', text(cx, cy - 34, "Bone", 20, "#15191a")]
    out += [ring(r0, r0 + 2.28 - s.outer, t["resin"]), ring(r0 + 2.28 - s.outer, r0 + 2.28, t["metal"])]
    ra = r0 + s.inner + s.glue
    span = math.degrees(c.long / (ra + c.thick / 2))
    out.append(sector(cx, cy, ra * k, (ra + c.thick) * k, 90, span, t["cell"]))
    fa = r0 + s.inner + 0.6
    arc_ = math.degrees(s.board_arc / (fa + 0.1))
    out.append(sector(cx, cy, fa * k, (fa + 0.2) * k, 270, arc_, t["board"]))
    deg = lambda mm: 270 + math.degrees(mm / fa)
    for mid, w in ((-10.2, 2.5), (-7.3, 1.6), (-1.6, 2.4), (1.5, 1.85), (4.3, 2.0)):  # as in hardware/ring/ring.py
        out.append(sector(cx, cy, (fa + 0.24) * k, (fa + 0.75) * k, deg(mid), math.degrees(w / fa), t["chip"]))
    lamps = [(0, 1.6, t["green"]), (-3.4, 2.5, t["ir"]), (3.4, 2.5, t["ir"])]
    for mid, w, col in lamps:
        out.append(sector(cx, cy, (fa - 0.5) * k, fa * k, deg(mid), math.degrees(w / fa), col))
    vessel = [(cx - 95, cy + 150), (cx + 95, cy + 150)]
    for x, y in vessel:
        out.append(f'<circle cx="{x}" cy="{y}" r="14" fill="{t["blood"]}"/>')
    lamp_y = cy + (r0 + 0.1) * k
    for sign in (-1, 1):
        ex = cx + sign * (r0 + 0.1) * k * math.sin(3.4 / fa)
        ey = cy + (r0 + 0.1) * k * math.cos(3.4 / fa)
        for depth in (46, 92):
            out.append(f'<path d="M{cx + sign * 6} {lamp_y - 8:.1f} C{cx + sign * 12} {lamp_y - depth:.1f} {ex - sign * 4:.1f} {ey - depth:.1f} {ex:.1f} {ey - 8:.1f}" fill="none" stroke="{t["green"]}" stroke-width="2.5"/>')
    notes = [("Cell, 4.5 x 1.4 x 31.9 mm, 11.5 mAh", "cell", 200), ("Titanium, 0.30 mm", "metal", 260), ("Clear resin, 0.30 mm and between the parts", "resin", 320), ("Flexible board, 28 mm of arc", "board", 380), ("Chips", "chip", 440),
             ("Lamp: green, red, infrared", "green", 500), ("Two photodiodes", "ir", 560), ("Arteries on both sides of the finger", "blood", 620)]
    for name, col, y in notes:
        out += [rect(830, y - 17, 24, 24, t[col], 5), text(872, y + 3, name, 23, t["ink"], 400, "start")]
    out += [text(830, 700, "Blood takes light away at every beat. The", 21, t["soft"], 400, "start"), text(830, 730, "photodiodes see what is left. Finger drawn", 21, t["soft"], 400, "start"), text(830, 760, "as a simple sketch, light paths too.", 21, t["soft"], 400, "start")]
    return page(1360, 840, t, "The thin ring seen along the finger, with battery, board and light paths", out)


def plan(t):
    """One day of the plan with all sensors"""
    p, x0, k = m.FULL, 230, 53.0
    out = [text(60, 62, "One day of the measuring plan", 32, t["ink"], 600, "start"), text(60, 98, "All sensors on. Example day with 8 hours of sleep and 30 minutes of sport.", 21, t["soft"], 400, "start")]
    x = lambda h: x0 + h * k  # 0 = 22:00
    rows = [("Infrared", 165), ("Red, infrared", 235), ("Green", 305), ("Movement", 375), ("Temperature", 445)]
    for h in range(0, 25, 3):
        out += [line(x(h), 135, x(h), 480, t["grid"]), text(x(h), 512, f"{(22 + h) % 24:02d}:00", 19, t["soft"])]
    for n, y in rows:
        out.append(text(60, y + 8, n, 22, t["ink"], 400, "start"))
    night, sport = (0.5, 8.5), (19.0, 19.5)
    every = 10  # minutes between looks at red and infrared, as in firmware/src/duty.c
    n = int((night[1] - night[0]) * 60 / every)
    for i in range(n):
        a = night[0] + i * every / 60
        w = every * p.spo2_part / 60
        out += [rect(x(a), 223, max(w * k, 2), 24, t["red"]), rect(x(a + w), 153, (every / 60 - w) * k - 1, 24, t["ir"])]
    h = night[1]
    while h < 24 + night[0]:
        g = h % 24
        if not sport[0] <= g < sport[1]:
            out.append(rect(x(g), 293, 1.6, 24, t["green"]))
        h += p.day_every_min / 60
    out += [rect(x(sport[0]), 289, (sport[1] - sport[0]) * k, 32, t["green"], 4), text(x(19.25), 276, "Sport", 19, t["ink"], 600), text(x(4.5), 142, "Sleep", 19, t["ink"], 600),
            rect(x(0), 363, 24 * k, 24, t["metal"], 4), text(x(12), 381, "all the time, 50 Hz", 18, "#15191a" if t is THEMES["light"] else "#0d1011", 600),
            "".join(f'<circle cx="{x(i / 4):.1f}" cy="445" r="2.5" fill="{t["soft"]}"/>' for i in range(97)), text(x(24), 480, "once a minute, every 15th dot shown", 18, t["soft"], 400, "end")]
    return page(1560, 545, t, "When each sensor works during one day", out)


def signals(t):
    """Eight seconds of the simulated recording"""
    data = DEMO.read_bytes()
    windows = []
    for f, r in read(data):
        if isinstance(r, Plan):
            windows.append((r, []))
        elif isinstance(r, Light):
            windows[-1][1].append((f, r))
    out = [text(60, 62, "What the light sensor sees", 32, t["ink"], 600, "start"), text(60, 98, "Simulated recording of firmware/examples/sim_ring.c, 8 seconds of each colour. Not a person.", 21, t["soft"], 400, "start")]
    top = 150
    for name, led, a, col in (("Green, moving", "led1", 40, "green"), ("Infrared, at rest", "led3", 260, "ir"), ("Red, at rest", "led2", 165, "red")):
        cut = []
        for p, blocks in windows:
            slot = next((i for i, (_, x) in enumerate(p.slots) if x == led), None)
            if slot is None or (led == "led3" and len(p.slots) > 1):
                continue
            pts = []
            for (_, r), times in zip(blocks, sample_times(blocks, p.hz)):
                pts += [(ts, (v[2 * slot] + v[2 * slot + 1]) / r.ma[0][int(led[3]) - 1]) for ts, v, q in zip(times, r.values, r.settling) if not q]
            start = next((ts for ts, _ in pts if ts >= a), None)
            if not cut and start is not None and pts[-1][0] - start >= 8:  # the first run of light that is long enough
                cut = [(ts - start, v) for ts, v in pts if 0 <= ts - start <= 8]
        mean = sum(v for _, v in cut) / len(cut)
        y = top + 60
        # the same scale for all three: 1 % of the light is 95 px
        out += [text(60, y - 14, name, 23, t["ink"], 600, "start"), text(60, y + 16, f"{len(cut) / 8:.0f} a second", 20, t["soft"], 400, "start"), line(330, y, 1450, y, t["grid"]),
                path([(330 + ts * 140, y - (v / mean - 1) * 9500) for ts, v in cut], t[col], 2.5)]
        top += 145
    y = top - 10
    out += [line(1480, 160, 1480, 160 + 95, t["line"], 2), text(1470, 150, "1 % of the light", 18, t["soft"], 400, "end")]
    for i in range(9):
        out.append(text(330 + 140 * i, y + 30, f"{i} s", 19, t["soft"]))
    return page(1520, y + 60, t, "Simulated light signals in green, infrared and red", out)


BLOCKS = {
    "leds": (70, 90, 260, 110, "Lamp and diodes", "SFH 7016, 2 x VEMD8080"), "afe": (430, 90, 260, 110, "Light sensor chip", "MAX86141"), "imu": (430, 250, 260, 110, "Motion", "LIS2DUX12"),
    "temp": (430, 410, 260, 110, "Skin temperature", "TMP119"), "mcu": (840, 90, 290, 430, "Processor and radio", "nRF54L15"), "mem": (1270, 90, 230, 110, "Memory", "64 Mbit"), "phone": (1270, 410, 230, 110, "Phone", "Bluetooth LE"),
    "pads": (70, 640, 230, 110, "Two gold pads", "Cradle"), "chg": (390, 640, 230, 110, "Charger", "BQ25180"), "bat": (710, 640, 230, 110, "Curved cell", "11.5 or 27 mAh"), "v18": (1030, 640, 210, 110, "1.8 V", "TPS62840"), "v33": (1290, 640, 210, 110, "3.3 V for light", "TPS63900"),
}


def blocks(t):
    def arrow(pts, label="", lx=0, ly=0, both=False):
        d = "M" + " L".join(f"{x} {y}" for x, y in pts)
        tail = ' marker-start="url(#b)"' if both else ""
        return f'<path d="{d}" fill="none" stroke="{t["line"]}" stroke-width="2.5" stroke-linejoin="round" marker-end="url(#a)"{tail}/>' + (text(lx, ly, label, 20, t["soft"]) if label else "")
    out = [f'<defs><marker id="a" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="5" markerHeight="5" orient="auto"><path d="M0 0L10 5L0 10z" fill="{t["line"]}"/></marker>'
           f'<marker id="b" viewBox="0 0 10 10" refX="1" refY="5" markerWidth="5" markerHeight="5" orient="auto"><path d="M10 0L0 5L10 10z" fill="{t["line"]}"/></marker></defs>',
           arrow([(330, 145), (428, 145)]), arrow([(690, 145), (838, 145)], "SPI", 765, 133, True), arrow([(690, 305), (838, 305)], "SPI", 765, 293, True), arrow([(690, 465), (838, 465)], "I2C", 765, 453, True),
           arrow([(1130, 145), (1268, 145)], "SPI", 1200, 133, True), arrow([(1130, 465), (1268, 465)], "Radio", 1200, 453, True), arrow([(300, 695), (388, 695)]), arrow([(620, 695), (708, 695)], "", 0, 0, True),
           arrow([(505, 640), (505, 580), (1395, 580), (1395, 638)]), arrow([(1135, 580), (1135, 638)])]
    for key, (x, y, w, h, title, part) in BLOCKS.items():
        main = key == "mcu"
        ink, soft = (t["keyink"],) * 2 if main else (t["ink"], t["soft"])
        out += [rect(x, y, w, h, t["key"] if main else t["box"], 16, t["key"] if main else t["edge"], 2), text(x + w / 2, y + h / 2 - 4, title, 25, ink, 600), text(x + w / 2, y + h / 2 + 27, part, 19, soft)]
    return page(1570, 810, t, "Electronics of the ring: concept, not built", out)


FIGURES = {"days": days, "sizes": sizes, "power": power, "stack": stack, "layout": layout, "plan": plan, "signals": signals, "blocks": blocks}


def draw():
    return {f"{n}-{mode}.svg": f(t) for n, f in FIGURES.items() for mode, t in THEMES.items()}


if __name__ == "__main__":
    if not DEMO.exists():
        sys.exit("first run: make -C ../firmware demo")
    OUT.mkdir(parents=True, exist_ok=True)
    for name, svg in draw().items():
        (OUT / name).write_text(svg)
    print(f"{2 * len(FIGURES)} pictures in {OUT}")
