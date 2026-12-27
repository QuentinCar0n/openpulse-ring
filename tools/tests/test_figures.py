import pathlib
import sys
import unittest
import xml.etree.ElementTree as ET

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import figures  # noqa: E402


class Figures(unittest.TestCase):
    def test_up_to_date(self):
        for name, draw in figures.FIGURES.items():
            if name == "signals":  # needs the simulated recording, whose last digits depend on the compiler
                continue
            for mode, theme in figures.THEMES.items():
                file = figures.OUT / f"{name}-{mode}.svg"
                self.assertEqual(file.read_text(), draw(theme), f"{file.name}: run python3 tools/figures.py")

    def test_valid(self):
        files = sorted(figures.OUT.glob("*.svg"))
        self.assertEqual(len(files), 2 * len(figures.FIGURES))
        for f in files:
            self.assertTrue(ET.parse(f).getroot().get("aria-label"), f.name)


if __name__ == "__main__":
    unittest.main()
