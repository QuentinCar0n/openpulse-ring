# OpenPulse Ring

[![CI](https://github.com/QuentinCar0n/openpulse-ring/actions/workflows/ci.yml/badge.svg)](https://github.com/QuentinCar0n/openpulse-ring/actions/workflows/ci.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/pictures/hero-dark.webp">
  <img alt="A plain titanium ring that stands on its edge. A green light shows through the clear resin inside" src="docs/pictures/hero-light.webp">
</picture>

*Computer picture of the concept. No ring has been built.*

An open ring for heart-rate research: raw data for everyone, and one hard goal. **The size of an Oura Ring 5 (6.09 x 2.28 mm) with 12 to 15 days of battery.**

> **Early stage.** The specification, sensor firmware, battery calculation and reading tools exist. **There is no board and no ring yet**, and the code has only run on simulated chips. Nothing here is a medical device.

## Look inside

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/pictures/opening-dark.webp">
  <img alt="The ring opens into its parts: clear resin with two gold pads, flexible board, curved battery, titanium" src="docs/pictures/opening-light.webp">
</picture>

Clear resin with two gold contacts, a flexible board, a curved battery, titanium. The chips have the sizes of their datasheets, the smallest parts are assumed.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/pictures/cutaway-dark.webp">
  <img alt="The ring cut in half: the curved battery at the back, the board with its chips at the front" src="docs/pictures/cutaway-light.webp" width="49%">
</picture>
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/pictures/sensors-dark.webp">
  <img alt="View into the ring: two photodiodes between two green lamps, and two gold contacts" src="docs/pictures/sensors-light.webp" width="49%">
</picture>
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/pictures/electronics-dark.webp">
  <img alt="The flexible board with its chips, bent as in the ring" src="docs/pictures/electronics-light.webp" width="49%">
</picture>
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/pictures/cradle-dark.webp">
  <img alt="The ring on its round cradle, held by a clip" src="docs/pictures/cradle-light.webp" width="49%">
</picture>

More pictures, and the model to open in your own CAD program: [hardware](hardware/README.md).

## Is the goal possible?

Not yet, says our calculation. We publish the sum instead of a promise.

| Band | Cell on sale | Rich plan, the default | Normal plan, minutes only |
|---|---|---|---|
| **6.09 x 2.28 mm** | 11.5 mAh | 8 days, 4 in the high case | 9 days, 5 in the high case |
| 7.1 x 2.35 mm | 14 mAh | 10 days, 5 in the high case | 12 days, 6 in the high case |
| 7.6 x 2.35 mm | 21 mAh | 16 days, 9 in the high case | 18 days, 10 in the high case |
| 8.5 x 3.0 mm, first ring | 27 mAh | 21 days, 11 in the high case | 23 days, 12 in the high case |

The rich plan keeps the raw data: about 15 hours of pulse light and 2 hours of red with infrared a day, on two photodiodes. Packed without loss, that is about 7 MB a day.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/pictures/days-dark.svg">
  <img alt="Calculated days on one charge. 6.09 mm: 4 to 8. 7.1 mm: 5 to 10. 7.6 mm: 9 to 16. 8.5 mm: 11 to 21. Goal: 12 to 15" src="docs/pictures/days-light.svg">
</picture>

US size 10, calculated, not measured. A finished product of this size lasts 6 to 9 days. So there are two steps: a thicker **measuring ring** that shows the real currents, then the **thin ring**. Every input is in [battery](docs/battery.md), and you can change it.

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

The simulated person moves, then rests. The light chip loses power once. The ring has to find 48 beats a minute, the change from beat to beat, and the one gap. The recording goes through a simulated memory chip to a simulated phone.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/pictures/signals-dark.svg">
  <img alt="Eight seconds of simulated green, infrared and red light, with a dip at every beat" src="docs/pictures/signals-light.svg">
</picture>

## What is here

| Part | What it does |
|---|---|
| [`max86141`](firmware/include/max86141.h) | Light sensor chip: just enough light for a clean pulse, notices loss, reset and dead wires |
| [`lis2dux12`](firmware/include/lis2dux12.h) | Motion sensor at 6.5 uA, through its buffer |
| [`tmp119`](firmware/include/tmp119.h) | Skin temperature, asleep between measurements |
| [`duty`](firmware/include/duty.h) | Decides each second which light is on. This is the battery life |
| [`beats`](firmware/include/beats.h) | Time between beats, its variation (RMSSD), size of the pulse |
| [`oxygen`](firmware/include/oxygen.h) | Raw ratio of red and infrared. **No percentage**, on purpose |
| [`record`](firmware/include/record.h) | Recording that survives power cuts. Packs raw light and motion without loss. 250 days of minutes in 6 MB |
| [`at25sl`](firmware/include/at25sl.h), [`store`](firmware/include/store.h) | Memory chip, 32 MB: survives power cuts, holds 3.9 days of raw data next to 250 days of minutes |
| [`send`](firmware/include/send.h) | Sends the memory to a phone. Raw data only on the charger, nothing without a secure connection |
| [`clockfit`](firmware/include/clockfit.h), [`pulse`](firmware/include/pulse.h) | One clock for all sensors. Simple heart rate with confidence |
| [`hardware/ring`](hardware/README.md) | Model of both rings and the cradle, with a check that every part fits. STEP files |
| [`ringcalc`](tools/ringcalc) | Which cell fits into which ring, and how long it lasts |
| [`openpulse_ring`](tools/openpulse_ring) | Python reader, CSV export and the phone's side of sending, standard library only |

The C code allocates no memory and calls no operating system. See [porting](docs/porting.md).

## How it is tested

No result below comes from a real sensor.

| Check | Result |
|---|---|
| Unit tests, with address and undefined-behaviour checkers | about 5 million checks |
| Every single bus transfer of a driver fails once | Always reported |
| Planted faults: the code is broken on purpose in 261 places | All noticed |
| RMSSD of an artificial heart at 50 Hz, 3 % noise | 1.2 ms off (root mean square), 2.2 ms at most |
| Memory chip: power cut in every transfer | Every saved frame is there |
| Recording: every bit flipped, cut at every byte | Only the damaged frame is lost |

## Documentation

- [Specification](docs/specification.md): two rings, parts, stack in millimetres, antenna, charging, sealing, cost, gates
- [Hardware](hardware/README.md): pictures and model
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
