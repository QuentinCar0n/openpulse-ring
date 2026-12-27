# Battery: does it fit, and does it last?

**Calculated, not measured.** Printed by `python3 -m ringcalc` in `tools/`. A test checks that this page and the code agree.

## Result

1. A cell that is on sale fits into a band of 6.09 x 2.28 mm: 4.5 x 1.4 x 31.9 mm, 11.5 mAh. Size 6 takes only 9.4 mAh and size 7 only 10.4 mAh.
2. It allows 34 uA on average for 12 days, and 27 uA for 15 days.
3. The rich plan, which is the default, needs 40 uA, or 64 uA in the high case. **The target is not reached: 10 days, or 6.**
4. The normal plan, without raw data, reaches 12 days, or 7 in the high case. The saving plan reaches 16, or 10.
5. A band that is 1.5 mm wider holds almost twice the energy.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/power-dark.svg">
  <img alt="Average power by use: always on 71, infrared while still 30, red and infrared 17, sport 10, keeping raw data 9, green while moving 5 microwatts" src="pictures/power-light.svg">
</picture>

## Three plans

| Plan | Hand still, day and night | Moving | Sport | Red with infrared | Raw data |
|---|---|---|---|---|---|
| **Rich**, the default | infrared without a break | green, 30 s every 5 min | 30 min | 15 % of the still time, 2 h a day | kept, 6 MB a day |
| Normal | infrared without a break | green, 30 s every 5 min | 30 min | 5 % of the still time | minutes only |
| Saver | infrared, half of the time | green, 30 s every 15 min | none | none | minutes only |

Light at 25 Hz in all plans. "Still" means ten minutes without movement: 8 hours of sleep and, as an assumption, 6 hours awake.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/plan-dark.svg">
  <img alt="Timeline of one day: infrared and red while the hand is still, short green windows while it moves, movement and temperature all the time" src="pictures/plan-light.svg">
</picture>

The firmware uses the same windows, in [`duty.c`](../firmware/src/duty.c). The sampling rate is chosen by the application.

## Raw data

- **Packing.** [`record`](../firmware/include/record.h) packs light and motion without loss. On artificial signals it needs 7.4 bits a value for light at rest and 8.6 while moving, instead of 24. The calculation counts with 8 and 11. Raw movement is kept only while something moves. See the [format](record-format.md#packed-light-and-motion).
- **Sending.** Raw data leaves while the ring is on its charger. Sending it every day from the cell would cost about one day of battery life.
- **Memory.** With the minutes, 32 MB hold 4 to 5 days. The battery lasts longer, so without a charger for that time the ring sends a part by radio or drops the oldest raw data. Minutes are never dropped.

## What the firmware does not do yet

The calculation is ahead of the light driver in two points. **Until both are written, the ring would draw more than this page says.**

- **Short flashes.** The driver always uses flashes of 117 us. The calculation counts with 29 us for infrared.
- **Little light.** The driver raises the LED current until the light fills 35 to 75 % of the scale, or until `max_ma`. The calculation assumes just enough light for a clean pulse, which fills about 3 %. Too much light also makes raw data about 40 % larger.

Writing raw data into the memory chip, and sending it on the charger, are not written either.

## Corrected on 27 December 2026

Earlier versions of this page were wrong in three points:

- The protection chip at the cell was missing: about 4 uA, day and night.
- The motion chip was counted at 3 uA in the saving plan, and the specification gave that value for 25 Hz. Its datasheet gives 3 uA for 1.6 Hz only. Now 6.5 uA in every plan.
- Infrared by day was missing. The firmware switches to it when the hand is still, day or night.

At the same time the plan changed: 25 Hz instead of 50 at night and in sport, and flashes of 29 us instead of 117, which need two thirds of the energy for the same noise.

## What decides the result

- **LED current.** Expected: green 10 mA, infrared 5 mA, red 10 mA. High case: twice that. Nobody has measured what this ring needs.
- **Room inside.** Walls of 0.30 mm, glue of 0.05 mm, 8 % for swelling, 28 mm of arc for the board. All assumptions. The board is filled to 52 %, which is very dense.
- **Always on.** Half of the total. Processor, charger, protection, motion and radio have to be measured first.
- **Usable part of the cell.** 85 %, or 75 % in the high case.

All inputs are in [`model.py`](../tools/ringcalc/model.py), each marked D (datasheet), C (calculated) or A (assumption).

## Tables

### Smallest band for each cell

| Cell | Thickness x width x length, mm | mAh | mWh | Band width, mm | Band thickness, mm |
| --- | --- | --- | --- | --- | --- |
| GRP140422 | 1.4 x 4.5 x 21.87 | 6.2 | 22 | 5.6 | 2.21 |
| GRP140428 | 1.4 x 4.5 x 27.83 | 9.4 | 34 | 5.6 | 2.21 |
| GRP140430 | 1.4 x 4.5 x 29.79 | 10.4 | 37 | 5.6 | 2.21 |
| GRP140432 | 1.4 x 4.5 x 31.89 | 11.5 | 41 | 5.6 | 2.21 |
| GRP1606024 | 1.52 x 6.0 x 24.0 | 14 | 52 | 7.1 | 2.34 |
| GRP1606027 | 1.52 x 6.5 x 27.4 | 21 | 81 | 7.6 | 2.34 |
| GRP1507025 | 1.5 x 7.0 x 25.27 | 19 | 72 | 8.1 | 2.32 |
| GRP170729 | 1.7 x 6.5 x 29.0 | 21.5 | 80 | 7.6 | 2.54 |
| GRP1607030 | 1.6 x 7.0 x 30.5 | 27 | 103 | 8.1 | 2.43 |

### 6.09 x 2.28 mm: battery and allowed average current

| US size | Arc left for the cell, mm | Listed cell that fits | mAh | 12 days, uA | 15 days, uA | Cell made to measure, mAh | 12 days, uA | 15 days, uA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 6 | 28.5 | GRP140428 | 9.4 | 28 | 22 | 9.7 | 29 | 23 |
| 7 | 31.0 | GRP140430 | 10.4 | 31 | 25 | 11.1 | 33 | 26 |
| 8 | 33.6 | GRP140432 | 11.5 | 34 | 27 | 12.4 | 37 | 29 |
| 9 | 36.1 | GRP140432 | 11.5 | 34 | 27 | 13.8 | 41 | 32 |
| 10 | 38.7 | GRP140432 | 11.5 | 34 | 27 | 15.1 | 45 | 36 |
| 11 | 41.2 | GRP140432 | 11.5 | 34 | 27 | 16.5 | 49 | 39 |
| 12 | 43.8 | GRP140432 | 11.5 | 34 | 27 | 17.8 | 53 | 42 |
| 13 | 46.3 | GRP140432 | 11.5 | 34 | 27 | 19.2 | 57 | 45 |

### Power by use, plan 'rich'

| Use | Hours a day | While running, uW, expected | high | Day average, uW, expected | high |
| --- | --- | --- | --- | --- | --- |
| always on | 24.00 | 71 | 90 | 71.0 | 89.8 |
| still: infrared | 11.90 | 60 | 113 | 29.8 | 55.8 |
| still: red and infrared | 2.10 | 194 | 379 | 17.0 | 33.2 |
| moving: green, 30 s every 5 min | 0.95 | 134 | 267 | 5.3 | 10.6 |
| sport: two green flashes | 0.50 | 493 | 997 | 10.3 | 20.8 |
| keeping raw data | 24.00 | 9 | 19 | 9.1 | 18.9 |

### What 'always on' is made of, uW

| Part | Expected | High | Kind |
| --- | --- | --- | --- |
| processor asleep, 3 uA at 3 V | 10.2 | 10.6 | D |
| processor awake | 9.1 | 18.8 | A |
| charger on standby, 3 uA | 11.1 | 11.1 | D |
| battery protection, 4 uA | 14.4 | 14.4 | A |
| motion sensor, 6.5 uA | 13.3 | 13.8 | D |
| light chip asleep, 0.6 uA | 1.2 | 1.3 | D |
| memory asleep | 2.0 | 2.1 | A |
| skin temperature, four times a minute | 1.6 | 1.7 | C |
| Bluetooth | 8.0 | 16.0 | A |

### Average and battery life with GRP140432, 11.5 mAh

| Profile | Average, uW, expected / high | uA at 3.6 V | Days, expected | Days, high case |
| --- | --- | --- | --- | --- |
| rich | 142 / 229 | 40 / 64 | 10.3 | 5.7 |
| normal | 126 / 195 | 35 / 54 | 11.7 | 6.7 |
| saver | 90 / 126 | 25 / 35 | 16.2 | 10.2 |

### Days by size at 6.09 x 2.28 mm, expected / high

| US size | Cell | rich | normal | saver |
| --- | --- | --- | --- | --- |
| 6 | GRP140428, 9.4 mAh | 8.4 / 4.6 | 9.5 / 5.4 | 13.3 / 8.4 |
| 6 | made to measure, 9.7 mAh | 8.7 / 4.8 | 9.9 / 5.6 | 13.7 / 8.6 |
| 7 | GRP140430, 10.4 mAh | 9.3 / 5.1 | 10.6 / 6.0 | 14.7 / 9.3 |
| 7 | made to measure, 11.1 mAh | 9.9 / 5.4 | 11.2 / 6.4 | 15.6 / 9.8 |
| 8 | GRP140432, 11.5 mAh | 10.3 / 5.7 | 11.7 / 6.7 | 16.2 / 10.2 |
| 8 | made to measure, 12.4 mAh | 11.1 / 6.1 | 12.6 / 7.2 | 17.5 / 11.1 |
| 9 | GRP140432, 11.5 mAh | 10.3 / 5.7 | 11.7 / 6.7 | 16.2 / 10.2 |
| 9 | made to measure, 13.8 mAh | 12.3 / 6.8 | 14.0 / 8.0 | 19.4 / 12.3 |
| 10 | GRP140432, 11.5 mAh | 10.3 / 5.7 | 11.7 / 6.7 | 16.2 / 10.2 |
| 10 | made to measure, 15.1 mAh | 13.5 / 7.4 | 15.3 / 8.7 | 21.3 / 13.5 |
| 11 | GRP140432, 11.5 mAh | 10.3 / 5.7 | 11.7 / 6.7 | 16.2 / 10.2 |
| 11 | made to measure, 16.5 mAh | 14.7 / 8.1 | 16.7 / 9.5 | 23.2 / 14.7 |
| 12 | GRP140432, 11.5 mAh | 10.3 / 5.7 | 11.7 / 6.7 | 16.2 / 10.2 |
| 12 | made to measure, 17.8 mAh | 15.9 / 8.8 | 18.1 / 10.3 | 25.1 / 15.9 |
| 13 | GRP140432, 11.5 mAh | 10.3 / 5.7 | 11.7 / 6.7 | 16.2 / 10.2 |
| 13 | made to measure, 19.2 mAh | 17.1 / 9.4 | 19.5 / 11.1 | 27.0 / 17.1 |

### Compromises, size 10, expected / high

| Band, mm | Best listed cell | mAh | rich, days | normal, days | saver, days |
| --- | --- | --- | --- | --- | --- |
| 6.09 x 2.28 | GRP140432 | 11.5 | 10.3 / 5.7 | 11.7 / 6.7 | 16.2 / 10.2 |
| 6.09 x 2.65 | GRP140432 | 11.5 | 10.3 / 5.7 | 11.7 / 6.7 | 16.2 / 10.2 |
| 7.1 x 2.35 | GRP1606024 | 14 | 12.9 / 7.1 | 14.6 / 8.3 | 20.3 / 12.8 |
| 7.6 x 2.35 | GRP1606027 | 21 | 20.1 / 11.0 | 22.8 / 13.0 | 31.7 / 20.0 |
| 8.1 x 2.35 | GRP1606027 | 21 | 20.1 / 11.0 | 22.8 / 13.0 | 31.7 / 20.0 |
| 8.1 x 2.45 | GRP1607030 | 27 | 25.5 / 14.0 | 28.9 / 16.5 | 40.2 / 25.4 |
| 8.1 x 2.65 | GRP1607030 | 27 | 25.5 / 14.0 | 28.9 / 16.5 | 40.2 / 25.4 |

### Stage A, 8.5 x 3.0 mm with thicker walls, expected / high

| US size | Cell | mAh | rich, days | normal, days | saver, days |
| --- | --- | --- | --- | --- | --- |
| 6 | GRP1606027 | 21 | 20.1 / 11.0 | 22.8 / 13.0 | 31.7 / 20.0 |
| 7 | GRP1607030 | 27 | 25.5 / 14.0 | 28.9 / 16.5 | 40.2 / 25.4 |
| 8 | GRP1607030 | 27 | 25.5 / 14.0 | 28.9 / 16.5 | 40.2 / 25.4 |
| 9 | GRP1607030 | 27 | 25.5 / 14.0 | 28.9 / 16.5 | 40.2 / 25.4 |
| 10 | GRP1607030 | 27 | 25.5 / 14.0 | 28.9 / 16.5 | 40.2 / 25.4 |
| 11 | GRP1607030 | 27 | 25.5 / 14.0 | 28.9 / 16.5 | 40.2 / 25.4 |
| 12 | GRP1607030 | 27 | 25.5 / 14.0 | 28.9 / 16.5 | 40.2 / 25.4 |
| 13 | GRP1607030 | 27 | 25.5 / 14.0 | 28.9 / 16.5 | 40.2 / 25.4 |

Raw data of the plan 'rich': 6.3 MB a day, so 5.1 days in 32 MB.

Board arc from the part list: 27.7 mm at 5.0 mm width, 21.2 mm at 7.0 mm; 28 mm is reserved.
