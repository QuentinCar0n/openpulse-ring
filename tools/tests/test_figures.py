import pathlib
import re
import sys
import unittest
import xml.etree.ElementTree as ET

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import figures  # noqa: E402

NUMBER = r"(?<![#\w.])(-?\d+(?:\.\d+)?)"


class Figures(unittest.TestCase):
    def test_up_to_date(self):
        for name, draw in figures.FIGURES.items():
            if name == "signals":  # needs the simulated recording, whose last digits depend on the compiler
                continue
            for mode, theme in figures.THEMES.items():
                file = figures.OUT / f"{name}-{mode}.svg"
                a, b = (re.split(NUMBER, x) for x in (file.read_text(), draw(theme)))
                hint = f"{file.name}: run python3 tools/figures.py"
                self.assertEqual(a[::2], b[::2], hint)
                for x, y in zip(a[1::2], b[1::2]):  # systems round the last digit differently
                    self.assertAlmostEqual(float(x), float(y), delta=0.11, msg=hint)

    def test_valid(self):
        files = sorted(figures.OUT.glob("*.svg"))
        self.assertEqual(len(files), 2 * len(figures.FIGURES))
        for f in files:
            self.assertTrue(ET.parse(f).getroot().get("aria-label"), f.name)


if __name__ == "__main__":
    unittest.main()
