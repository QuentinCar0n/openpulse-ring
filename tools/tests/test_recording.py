"""python3 -m unittest discover -s tests, from tools/. The end-to-end part builds the simulated ring with make."""
import cmath
import contextlib
import csv
import io
import math
import pathlib
import random
import subprocess
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import openpulse_ring as openpulse  # noqa: E402
from openpulse_ring import record  # noqa: E402
from openpulse_ring.__main__ import main  # noqa: E402

FIRMWARE = HERE.parent.parent / "firmware"


def quiet(*args):
    out = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
        code = main([str(a) for a in args])
    return code, out.getvalue()


class Recording(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        subprocess.run(["make", "demo"], cwd=FIRMWARE, check=True, capture_output=True)
        cls.path = FIRMWARE / "build/demo.opb"
        cls.data = cls.path.read_bytes()

    def test_plan_with_and_without_flash_length(self):
        old = record.Frame(record.PLAN, 0, 0, bytes([25, 1, 2, 0, 2, 0, 3]), 0)
        self.assertIsNone(record.decode(old).flash_us)
        new = record.decode(record.Frame(record.PLAN, 0, 0, old.payload + bytes([59]), 0))
        self.assertEqual((new.hz, len(new.slots), new.flash_us), (25, 2, 59))
        for bad in (old.payload[:-1], old.payload + bytes([59, 0])):
            with self.assertRaises(ValueError):
                record.decode(record.Frame(record.PLAN, 0, 0, bad, 0))

    def test_c_writer_and_python_reader_agree(self):
        s = openpulse.summarize(self.data)
        self.assertTrue(s.clean)
        self.assertEqual(s.unknown, 0)
        self.assertEqual(dict(s.gaps), {"light": 1})
        self.assertAlmostEqual(s.seconds, 480, delta=1)
        self.assertGreater(s.rounds, 9500)  # 410 s at 25 Hz
        self.assertTrue(s.frames["light packed"] and s.frames["motion packed"])
        self.assertEqual(s.clipped, 0)

    def test_minutes(self):
        minutes = [m for _, r in openpulse.read(self.data) if isinstance(r, openpulse.Minutes) for m in r.minutes]
        self.assertEqual(len(minutes), 8)
        self.assertEqual([m.charging for m in minutes], [True] + [False] * 7)
        self.assertEqual([m.resting for m in minutes], [False] * 2 + [True] * 6)
        self.assertTrue(all(abs(m.celsius - 33.4) < 0.001 and m.battery == 0.8 and m.worn for m in minutes))
        self.assertTrue(all(abs(m.bpm - 48) < 2.5 for m in minutes))
        self.assertEqual([m.rmssd_ms is None for m in minutes[:2]], [True, True])
        self.assertEqual([round(m.ratio, 1) for m in minutes if m.ratio is not None], [0.6, 0.6])

    def test_csv(self):
        with tempfile.TemporaryDirectory() as t:
            self.assertEqual(quiet("csv", self.path, t)[0], 0)
            tables = {}
            for name in ("light", "motion", "minutes"):
                with open(pathlib.Path(t) / f"{name}.csv", newline="") as f:
                    tables[name] = list(csv.DictReader(f))
        self.assertEqual({r["led"] for r in tables["light"]}, {"led1", "led2", "led3"})
        self.assertEqual(len(tables["minutes"]), 8)
        self.assertEqual(tables["minutes"][0]["rmssd_ms"], "")
        for name in ("light", "motion"):
            times = [float(r["time_s"]) for r in tables[name]]
            self.assertLess(max(a - b for a, b in zip(times, times[1:])), 0.001, f"{name}: time runs backwards")
        # the light has the rhythm of the heart, on the clock of the processor: 48 a minute
        part = [(float(r["time_s"]), float(r["in1"]) / float(r["led_ma"])) for r in tables["light"]
                if r["led"] == "led3" and r["settling"] == "0" and 200 <= float(r["time_s"]) < 260]
        mean = sum(v for _, v in part) / len(part)
        power = {bpm: abs(sum((v - mean) * cmath.exp(-2j * math.pi * bpm / 60 * x) for x, v in part)) for bpm in range(30, 91)}
        self.assertIn(max(power, key=power.get), (47, 48, 49))

    def test_csv_without_a_plan(self):
        light = next(f for f in record.frames(self.data) if f.type == record.LIGHT_PACKED)
        with tempfile.TemporaryDirectory() as t:
            p = pathlib.Path(t) / "x.opb"
            p.write_bytes(self.data[light.offset:light.offset + record.OVERHEAD + len(light.payload)])
            self.assertEqual(quiet("csv", p, t)[0], 2)

    def test_csv_when_the_oldest_plan_was_overwritten(self):
        plans = [f.offset for f in record.frames(self.data) if f.type == record.PLAN]
        with tempfile.TemporaryDirectory() as t:
            p = pathlib.Path(t) / "x.opb"
            p.write_bytes(self.data[plans[0] + 1:])
            code, text = quiet("csv", p, t)
            self.assertEqual(code, 0)
            self.assertIn("plan is missing", text)

    def messages(self):
        data, at = (FIRMWARE / "build/demo.messages").read_bytes(), 0
        while at < len(data):
            size = int.from_bytes(data[at:at + 2], "little")
            yield data[at + 2:at + 2 + size]
            at += 2 + size

    def test_phone_gets_what_the_ring_sends(self):
        phone = openpulse.Phone()
        sent = list(self.messages())
        state = bytes([0x81, 1, 1, 2]) + (5).to_bytes(8, "little")
        for number, born in ((1, 0x4D494E), (2, 0x524157)):
            state += bytes([number]) + born.to_bytes(4, "little") + bytes(6) + (99999).to_bytes(6, "little")
        self.assertIsNone(phone.message(state))
        self.assertEqual((phone.ring_time_us, phone.charging, phone.areas[2].newest), (5, True, 99999))
        self.assertEqual(phone.request(2), bytes([2, 2, 0x57, 0x41, 0x52, 0]) + bytes(6))
        for m in sent:
            self.assertIsNone(phone.message(m))
        self.assertEqual([a.ended for a in phone.areas.values()], ["all sent"] * 2)
        self.assertEqual(phone.areas[2].recording() + phone.areas[1].recording(), self.data)

        # a lost message is noticed at the next one, and the phone asks from there. What comes twice counts once
        raw, again = [m for m in sent if m[1] == 2], openpulse.Phone()
        again.message(state)
        for m in raw[:10] + raw[8:20]:
            self.assertIsNone(again.message(m))
        self.assertEqual(again.message(raw[21]), bytes([2, 2, 0x57, 0x41, 0x52, 0]) + raw[20][2:8])
        self.assertEqual(again.message(raw[-1]), again.request(2))  # also when the lost one was the last
        for m in raw[20:]:
            self.assertIsNone(again.message(m))
        self.assertEqual(again.areas[2].data, phone.areas[2].data)

        again.message(bytes([0x83, 2]) + (1 << 20).to_bytes(6, "little"))  # overwritten before we came
        self.assertEqual((again.areas[2].position, again.areas[2].skipped), (1 << 20, (1 << 20) - phone.areas[2].position))
        again.message(state)
        self.assertEqual(again.areas[2].position, 1 << 20)  # the same memory: go on
        again.message(state.replace(b"WAR", b"XAR"))
        self.assertEqual(again.areas[2].position, 0)  # wiped: from the beginning
        for bad in (b"", b"\x82", state[:-1], bytes([0x84, 2]) + bytes(6) + b"\x09", bytes(9), bytes([0x84, 0]) + bytes(6) + b"\x06"):
            with self.assertRaises(ValueError):
                again.message(bad)

    def test_damage_costs_only_the_frames_it_hits(self):
        random.seed(2)
        total = sum(1 for _ in record.frames(self.data))
        for _ in range(10):
            broken = bytearray(self.data)
            for _ in range(5):
                broken[random.randrange(len(broken))] ^= 1 << random.randrange(8)
            left = sum(1 for _ in record.frames(bytes(broken)))
            self.assertTrue(total - 5 <= left < total)
        cut = self.data[:len(self.data) // 2]
        self.assertGreater(openpulse.summarize(cut).rounds, 4000)

    def test_info_reports_damage(self):
        with tempfile.TemporaryDirectory() as t:
            p = pathlib.Path(t) / "x.opb"
            self.assertEqual(quiet("info", self.path)[0], 0)
            p.write_bytes(self.data[:5000] + self.data[5100:])
            code, text = quiet("info", p)
            self.assertEqual(code, 1)
            self.assertNotIn(" 0 frames missing", text)
            self.assertEqual(quiet("info", pathlib.Path(t) / "absent")[0], 2)


class Format(unittest.TestCase):
    @staticmethod
    def frame(kind, payload, seq=0):
        import zlib
        b = record.HEAD.pack(b"OP", 1, kind, len(payload), seq, 0) + payload
        return b + zlib.crc32(b).to_bytes(4, "little")

    def test_noise(self):
        random.seed(1)
        for _ in range(200):
            self.assertEqual(list(record.frames(bytes(random.choice(b"OP\x01\x00\x03") for _ in range(500)))), [])

    def test_good_checksum_with_senseless_content(self):
        random.seed(3)
        for _ in range(3000):
            data = self.frame(random.randrange(1, 11), bytes(random.randrange(256) for _ in range(random.randrange(40))))
            f = next(record.frames(data))
            try:
                record.decode(f)
            except ValueError:
                pass
        self.assertIsNone(record.decode(next(record.frames(self.frame(99, b"later")))))

    def test_packed_values_by_hand(self):
        """Bits written by hand from docs/record-format.md, not by our code"""
        head = (5).to_bytes(4, "little") + bytes([3, 25, 8])
        # x: 32768, +1, -1 against the value before, k = 0. y: mean 32768, errors 0, 0, 0. z: plain values
        x = "01" + f"{32768:016b}" + "00000" + "110" + "10"
        y = "00" + f"{32768:016b}" + "00000" + "0" * 3
        z = "00" + f"{0:016b}" + "11111" + f"{0:016b}{65535:016b}{32769:016b}"
        bits = x + y + z
        bits += "0" * (-len(bits) % 8)
        body = int(bits, 2).to_bytes(len(bits) // 8, "big")
        m = record.decode(next(record.frames(self.frame(10, head + body))))
        step = 0.0305e-3 * 8
        self.assertEqual([[round(v / step) for v in row] for row in m.g], [[0, 0, -32768], [1, 0, 32767], [0, 0, 1]])
        self.assertEqual((m.first, m.hz, m.range_g), (5, 25, 8))
        for wrong in (body[:-1], body + b"\0", body[:-1] + bytes([body[-1] | 1])):
            with self.assertRaises(ValueError):
                record.decode(next(record.frames(self.frame(10, head + wrong))))

    def test_every_way_to_guess(self):
        """1, 4, 9, 16, 25 with each order, errors worked out by hand, k = 2"""
        zigzag = lambda e: 2 * e if e >= 0 else -2 * e - 1
        for order, base, errors in ((0, 11, (-10, -7, -2, 5, 14)), (1, 1, (3, 5, 7, 9)), (2, 1, (3, 2, 2, 2)), (3, 1, (3, 2, 0, 0))):
            bits = f"{order:02b}{base:016b}{2:05b}" + "".join("1" * (zigzag(e) >> 2) + "0" + f"{zigzag(e) & 3:02b}" for e in errors)
            bits += "0" * (-len(bits) % 8)
            b = record.Bits(int(bits, 2).to_bytes(len(bits) // 8, "big"))
            self.assertEqual(b.column(5, 16), [1, 4, 9, 16, 25], order)

    def test_empty(self):
        s = openpulse.summarize(b"")
        self.assertTrue(s.clean and s.seconds == 0)


if __name__ == "__main__":
    unittest.main()
