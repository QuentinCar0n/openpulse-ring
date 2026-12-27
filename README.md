# OpenPulse Ring

[![CI](https://github.com/QuentinCar0n/openpulse-ring/actions/workflows/ci.yml/badge.svg)](https://github.com/QuentinCar0n/openpulse-ring/actions/workflows/ci.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)

An open ring for heart-rate research: raw data for everyone, and one hard goal. **The size of an Oura Ring 5 (6.09 x 2.28 mm) with 12 to 15 days of battery.**

> **Early stage.** The specification, sensor firmware, battery calculation and reading tools exist. **There is no board and no ring yet**, and the code has only run on simulated chips. Nothing here is a medical device.

## Is the goal possible?

Not with everything switched on, says our calculation. We publish the sum instead of a promise.

| Band | Cell on sale | All sensors | Normal plan |
|---|---|---|---|
| **6.09 x 2.28 mm** | 11.5 mAh | 10 days, 5 in the high case | 13 days, 7 in the high case |
| 7.6 x 2.35 mm | 21 mAh | 20 days, 10 in the high case | 25 days, 13 in the high case |
| 8.5 x 3.0 mm, first ring | 27 mAh | 25 days, 13 in the high case | 32 days, 17 in the high case |

US size 10, calculated, not measured. Finished products of this size are closer to our high case. So there are two steps: a thicker **measuring ring** that shows the real currents, then the **thin ring**. Every input is in [battery](docs/battery.md), and you can change it.

## Try it without hardware

You need a C compiler, `make` and Python 3.9 or newer. Nothing else to install.

```sh
git clone https://github.com/QuentinCar0n/openpulse-ring
cd openpulse-ring
make -C firmware demo                                   # eight minutes of a simulated ring
cd tools
python3 -m openpulse_ring info ../firmware/build/demo.opb    # what is in the recording
python3 -m openpulse_ring csv ../firmware/build/demo.opb out # light, motion and minutes as tables
python3 -m ringcalc                                          # size and battery
```

The simulated person moves, then rests. The light chip loses power once. The ring has to find 48 beats a minute, the change from beat to beat, and the one gap.

## What is here

| Part | What it does |
|---|---|
| [`max86141`](firmware/include/max86141.h) | Light sensor chip: sets LED current, notices loss, reset and dead wires |
| [`lis2dux12`](firmware/include/lis2dux12.h) | Motion sensor at 6.5 uA, through its buffer |
| [`tmp119`](firmware/include/tmp119.h) | Skin temperature, asleep between measurements |
| [`duty`](firmware/include/duty.h) | Decides each second which light is on. This is the battery life |
| [`beats`](firmware/include/beats.h) | Time between beats and its variation (RMSSD) |
| [`oxygen`](firmware/include/oxygen.h) | Raw ratio of red and infrared. **No percentage**, on purpose |
| [`record`](firmware/include/record.h) | Recording that survives power cuts. 250 days of minutes in 64 Mbit |
| [`clockfit`](firmware/include/clockfit.h), [`pulse`](firmware/include/pulse.h) | One clock for all sensors. Simple heart rate with confidence |
| [`ringcalc`](tools/ringcalc) | Which cell fits into which ring, and how long it lasts |
| [`openpulse_ring`](tools/openpulse_ring) | Python reader and CSV export, standard library only |

The C code allocates no memory and calls no operating system. See [porting](docs/porting.md).

## How it is tested

No result below comes from a real sensor.

| Check | Result |
|---|---|
| Unit tests, with address and undefined-behaviour checkers | about 5 million checks |
| Every single bus transfer of a driver fails once | Always reported |
| Planted faults: the code is broken on purpose in 121 places | All noticed |
| RMSSD of an artificial heart at 50 Hz, 3 % noise | 0.5 ms off (root mean square), 1.1 ms at most |
| Recording: every bit flipped, cut at every byte | Only the damaged frame is lost |

## Documentation

- [Specification](docs/specification.md): two rings, parts, stack in millimetres, antenna, charging, sealing, cost, gates
- [Battery](docs/battery.md): does it fit, and does it last?
- [Safety](docs/safety.md): read it before a battery comes near a finger
- [Patents](docs/patents.md): read it before you build or sell
- [Research](docs/research.md): targets and other open rings
- [Architecture](docs/architecture.md), [recording format](docs/record-format.md), [porting](docs/porting.md), [testing](docs/testing.md)

## Help wanted

1. Run a driver on a real MAX86141, LIS2DUX12 or TMP119 and send a bench report. This is the most useful thing today.
2. Find a supplier who sells single curved cells.
3. Measure the LED current that gives a clean pulse on a finger.

See [CONTRIBUTING](CONTRIBUTING.md).

## Licence

[Apache 2.0](LICENSE), for code and documents. Parts come from [OpenPulse Band](https://github.com/QuentinCar0n/openpulse-band), see [NOTICE](NOTICE). The licence covers our work. It gives no right to the patents of others.

Product names belong to their owners and are used only to name parts and to compare. This project is not connected to any of them.
