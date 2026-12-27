"""The calculation behind docs/battery.md: known cases, and the document must show what the code calculates."""
import contextlib
import io
import math
import pathlib
import re
import sys
import unittest

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(HERE.parent))
from ringcalc import model as m  # noqa: E402
from ringcalc.__main__ import main  # noqa: E402


class Geometry(unittest.TestCase):
    def test_bore(self):
        self.assertAlmostEqual(m.bore(6), 16.51)
        self.assertAlmostEqual(m.bore(10), 19.76, places=2)

    def test_arc_by_hand(self):
        middle = m.bore(10) + 2 * (0.30 + 0.05) + 1.4  # diameter of the middle line of the cell
        self.assertAlmostEqual(m.SHELL.arc_left(10, 1.4), math.pi * middle - 28 - 2)

    def test_what_fits(self):
        self.assertEqual(m.best(6, 6.09, 2.28).name, "GRP140428")
        self.assertEqual(m.best(8, 6.09, 2.28).name, "GRP140432")
        self.assertIsNone(m.best(10, 5.0, 2.28))
        self.assertIsNone(m.best(10, 6.09, 2.0))
        for us in range(6, 14):
            for w, t in ((6.09, 2.28), (7.6, 2.35), (8.5, 3.0)):
                c = m.best(us, w, t)
                self.assertTrue(m.fits(c, us, w, t))

    def test_board_fits_in_its_arc(self):
        self.assertLessEqual(m.board_arc(), m.SHELL.board_arc)


class Energy(unittest.TestCase):
    def test_light_by_hand(self):
        d = m.light("", 25, [10], m.EXPECTED)
        led = 10e-3 * 119.4e-6 * 25 * 3.3 / 0.88 * 1e6
        self.assertAlmostEqual(d.uw, led + 11 * 1.8 / 0.88, places=6)

    def test_days_and_allowed_current_agree(self):
        c = m.CELLS[3]
        for p in m.PROFILES:
            for a in (m.EXPECTED, m.HIGH):
                self.assertAlmostEqual(m.allowed_uw(c, m.days(c, p, a), a), m.average_uw(p, a))

    def test_order(self):
        c = m.CELLS[3]
        days = [m.days(c, p, m.EXPECTED) for p in m.PROFILES]
        self.assertEqual(days, sorted(days))
        self.assertTrue(all(m.days(c, p, m.HIGH) < m.days(c, p, m.EXPECTED) for p in m.PROFILES))


class SameEverywhere(unittest.TestCase):
    def test_plans_in_the_firmware(self):
        text = (ROOT / "firmware/src/duty.c").read_text()
        for name, p in (("rich", m.RICH), ("normal", m.NORMAL), ("saver", m.SAVER)):
            day_every, day, rest_every, rest, oxygen_every, oxygen, _ = map(int, re.search(rf"duty_{name} = {{(.*?)}}", text).group(1).split(","))
            self.assertEqual((day_every / 60, day), (p.day_every_min, p.day_window_s), name)
            self.assertAlmostEqual(rest / rest_every, p.rest_part, msg=name)
            self.assertAlmostEqual(oxygen / oxygen_every, p.oxygen_part, msg=name)

    def test_document(self):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            main()
        self.assertIn(out.getvalue().strip(), (ROOT / "docs/battery.md").read_text(), "run python3 -m ringcalc and paste it into docs/battery.md")


if __name__ == "__main__":
    unittest.main()
