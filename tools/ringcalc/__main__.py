"""python3 -m ringcalc        prints every table of docs/battery.md, in Markdown"""
from . import model as m


def row(*x):
    print("| " + " | ".join(str(v) for v in x) + " |")


def head(*x):
    row(*x)
    row(*("---" for _ in x))


def main():
    s, ua = m.SHELL, lambda uw, c: uw / c.volts
    print("### Smallest band for each cell\n")
    head("Cell", "Thickness x width x length, mm", "mAh", "mWh", "Band width, mm", "Band thickness, mm")
    for c in m.CELLS:
        row(c.name, f"{c.thick} x {c.wide} x {c.long}", c.mah, f"{c.mwh:.0f}", f"{s.width_for(c):.1f}", f"{s.thickness_for(c):.2f}")
    print("\n### 6.09 x 2.28 mm: battery and allowed average current\n")
    head("US size", "Arc left for the cell, mm", "Listed cell that fits", "mAh", "12 days, uA", "15 days, uA", "Cell made to measure, mAh", "12 days, uA", "15 days, uA")
    for us in range(6, 14):
        c, x = m.best(us, 6.09, 2.28), m.made_to_measure(us)
        f = lambda cell, d: f"{ua(m.allowed_uw(cell, d, m.EXPECTED), cell):.0f}"
        row(us, f"{s.arc_left(us, 1.4):.1f}", c.name if c else "none", c.mah if c else 0, *((f(c, 12), f(c, 15)) if c else ("", "")), f"{x.mah:.1f}", f(x, 12), f(x, 15))
    print("\n### Power by use, plan 'rich'\n")
    head("Use", "Hours a day", "While running, uW, expected", "high", "Day average, uW, expected", "high")
    e, h = m.modes(m.RICH, m.EXPECTED), m.modes(m.RICH, m.HIGH)
    for k in e:
        (d, t), (g, _) = e[k], h[k]
        row(k, f"{t:.2f}", f"{d.uw:.0f}", f"{g.uw:.0f}", f"{d.uw * t / 24:.1f}", f"{g.uw * t / 24:.1f}")
    print("\n### What 'always on' is made of, uW\n")
    head("Part", "Expected", "High", "Kind")
    for d, g in zip(m.base(m.EXPECTED), m.base(m.HIGH)):
        row(d.name, f"{d.uw:.1f}", f"{g.uw:.1f}", d.kind)
    ref = m.CELLS[3]
    print("\n### Light for a clean pulse\n")
    head("Light", "Pulse, part of the light", "Noise allowed, of the pulse", "Flash, us", "At the photodiode, nA", "LED, mA, expected", "high")
    f, x = m.FINGER, m.cheapest(m.FINGER.ir, m.NOISE["ir"])
    for name, k, flash, noise in (("infrared", "ir", x, 1), ("red", "red", max(x, m.cheapest(f.red, m.NOISE["red"])), 1), ("green", "green", m.GREEN_FLASH, 1), ("green, sport", "green", m.GREEN_FLASH, 0.5)):
        pulse, n = getattr(f, k), m.NOISE[k] * noise
        row(name, f"{100 * pulse:g} %", f"{100 * n:g} %", flash, f"{m.need_na(flash, pulse, n):.0f}", *(f"{m.led_ma(flash, pulse, n, getattr(a, k + '_na')):.0f}" for a in (m.EXPECTED, m.HIGH)))
    print(f"\n### Rich plan with a stronger or a weaker pulse, {ref.name}\n")
    head("Infrared pulse", "Red pulse", "Flash, us", "Infrared LED, mA, expected / high", "Average, uW", "Days, expected / high")
    for ir in (0.02, 0.01, 0.005, 0.003):
        g = m.Finger(red=ir / 2, ir=ir)
        flash = m.cheapest(ir, m.NOISE["ir"])
        row(f"{100 * ir:g} %", f"{50 * ir:g} %", flash, " / ".join(f"{m.led_ma(flash, ir, m.NOISE['ir'], a.ir_na):.0f}" for a in (m.EXPECTED, m.HIGH)),
            " / ".join(f"{m.average_uw(m.RICH, a, g):.0f}" for a in (m.EXPECTED, m.HIGH)), " / ".join(f"{m.days(ref, m.RICH, a, g):.1f}" for a in (m.EXPECTED, m.HIGH)))
    print(f"\n### Average and battery life with {ref.name}, {ref.mah} mAh\n")
    head("Profile", "Average, uW, expected / high", "uA at 3.6 V", "Days, expected", "Days, high case")
    for p in m.PROFILES:
        a, b = m.average_uw(p, m.EXPECTED), m.average_uw(p, m.HIGH)
        row(p.name, f"{a:.0f} / {b:.0f}", f"{ua(a, ref):.0f} / {ua(b, ref):.0f}", f"{m.days(ref, p, m.EXPECTED):.1f}", f"{m.days(ref, p, m.HIGH):.1f}")
    print("\n### Days by size at 6.09 x 2.28 mm, expected / high\n")
    head("US size", "Cell", *(p.name for p in m.PROFILES))
    for us in range(6, 14):
        for c in (m.best(us, 6.09, 2.28), m.made_to_measure(us)):
            if c:
                row(us, f"{c.name}, {c.mah:.1f} mAh", *(f"{m.days(c, p, m.EXPECTED):.1f} / {m.days(c, p, m.HIGH):.1f}" for p in m.PROFILES))
    print("\n### Compromises, size 10, expected / high\n")
    head("Band, mm", "Best listed cell", "mAh", *(f"{p.name}, days" for p in m.PROFILES))
    for w, t in ((6.09, 2.28), (6.09, 2.65), (7.1, 2.35), (7.6, 2.35), (8.1, 2.35), (8.1, 2.45), (8.1, 2.65)):
        c = m.best(10, w, t)
        row(f"{w} x {t}", c.name, c.mah, *(f"{m.days(c, p, m.EXPECTED):.1f} / {m.days(c, p, m.HIGH):.1f}" for p in m.PROFILES))
    print("\n### Stage A, 8.5 x 3.0 mm with thicker walls, expected / high\n")
    head("US size", "Cell", "mAh", *(f"{p.name}, days" for p in m.PROFILES))
    for us in range(6, 14):
        c = m.best(us, 8.5, 3.0, m.SHELL_A)
        row(us, c.name, c.mah, *(f"{m.days(c, p, m.EXPECTED):.1f} / {m.days(c, p, m.HIGH):.1f}" for p in m.PROFILES))
    print(f"\nRaw data of the plan 'rich': {m.raw_mb(m.RICH):.1f} MB a day, so the memory holds {m.raw_days(m.RICH):.1f} days of it, next to {m.minute_days():.0f} days of minutes.")
    print(f"\nBoard arc from the part list: {m.board_arc():.1f} mm at 5.0 mm width, {m.board_arc(width=7.0):.1f} mm at 7.0 mm; {s.board_arc:.0f} mm is reserved.")


if __name__ == "__main__":
    main()
