# Battery: does it fit, and does it last?

**Calculated, not measured.** Printed by `python3 -m ringcalc` in `tools/`. A test checks that this page and the code agree.

## Result

1. A cell that is on sale fits into a band of 6.09 x 2.28 mm: 4.5 x 1.4 x 31.9 mm, 11.5 mAh. Size 6 takes only 9.4 mAh and size 7 only 10.4 mAh.
2. It allows 34 uA on average for 12 days, and 27 uA for 15 days.
3. The rich plan, which is the default, needs 49 uA, or 82 uA in the high case. **The target is not reached: 8 days, or 4.**
4. The normal plan, without raw data, reaches 9 days, or 5 in the high case. The saving plan reaches 14, or 8.
5. A band that is 1.5 mm wider holds almost twice the energy.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/power-dark.svg">
  <img alt="Average power by use: always on 71, infrared while still 50, red and infrared 18, sport 17, keeping raw data 10, green while moving 9 microwatts" src="pictures/power-light.svg">
</picture>

## Three plans

| Plan | Hand still, day and night | Moving | Sport | Red with infrared | Raw data |
|---|---|---|---|---|---|
| **Rich**, the default | infrared without a break | green, 30 s every 5 min | 30 min | 15 % of the still time, 2 h a day | kept, 7 MB a day |
| Normal | infrared without a break | green, 30 s every 5 min | 30 min | 5 % of the still time | minutes only |
| Saver | infrared, half of the time | green, 30 s every 15 min | none | none | minutes only |

Light at 25 Hz in all plans. "Still" means ten minutes without movement: 8 hours of sleep and, as an assumption, 6 hours awake.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/plan-dark.svg">
  <img alt="Timeline of one day: infrared and red while the hand is still, short green windows while it moves, movement and temperature all the time" src="pictures/plan-light.svg">
</picture>

The firmware uses the same windows, in [`duty.c`](../firmware/src/duty.c). The sampling rate is chosen by the application.

## Raw data

- **Packing.** [`record`](../firmware/include/record.h) packs light and motion without loss. On artificial signals it needs 9.5 bits a value for infrared at rest and 6.6 for green while moving, instead of 24. The calculation counts with 10 and 11. Raw movement is kept only while something moves. See the [format](record-format.md#packed-light-and-motion).
- **Sending.** Raw data leaves only while the ring is on its charger: [`send`](../firmware/include/send.h) refuses it otherwise. Sending it every day from the cell would cost about one day of battery life. One day of raw data takes about 80 seconds and a full memory about 5 minutes, if the phone takes 0.7 Mbit/s. That speed is an assumption.
- **Memory.** The chip holds 3.9 days of raw data next to 250 days of minutes. The battery lasts longer: who charges less often than every 3.9 days loses the oldest raw data. Raw data never pushes out minutes, because each has its own part of the chip.

## How much light

More light costs battery. Less light drowns the pulse in the noise of the light chip. So the driver asks for just enough, and the calculation uses the same table and the same rule. A test compares them.

- **Beats: noise of 3 % of the pulse.** In simulation the time between beats is then right to 1.3 ms of RMSSD. At 5 % the error doubles, at 8 % it is four times as large.
- **Red: 6 %.** The ratio of red to infrared averages a minute. In simulation this noise shifts it by 1.4 %.
- **Noise of the chip:** read from the curve in the MAX86141 datasheet, page 8.
- **Which photodiode counts?** Green: the near one, 30 degrees from the lamp. Red and infrared: the far one, 60 degrees away, where published work finds the cleaner pulse. It gets far less light, and that costs battery.
- **Flash length:** 29 us for infrared and red, 117 us for green. The chip has one length for all flashes of a plan. When the pulse is weak, the driver changes to 59 or 117 us, which is then cheaper.
- **The size of the pulse is measured on the finger** after each good minute at rest, and the light follows.

3 % of the scale, as we counted before, is **too little** at the far photodiode: with a pulse of 1 % the noise would be about 4.5 % of the pulse. It takes 4.7 % of the scale, 764 nA.

A finger with a weak pulse, for example a cold one, costs much more. The table below shows it. With a pulse of 0.3 % the noise goal cannot be reached at the far photodiode at all.

**A way to save:** if the near photodiode is good enough on a still hand, red and infrared need a tenth of the current. That would give 11 days, or 6 in the high case. Only a finger can tell.

## What the firmware does not do yet

The Bluetooth radio itself: `send` makes and reads the messages, the board has to carry them. There is no charger driver either.

## Corrected on 27 December 2026

Earlier versions of this page were wrong in three points:

- The protection chip at the cell was missing: about 4 uA, day and night.
- The motion chip was counted at 3 uA in the saving plan, and the specification gave that value for 25 Hz. Its datasheet gives 3 uA for 1.6 Hz only. Now 6.5 uA in every plan.
- Infrared by day was missing. The firmware switches to it when the hand is still, day or night.

At the same time the plan changed: 25 Hz instead of 50 at night and in sport, and shorter flashes for infrared.

**Corrected a second time, when the light driver was written.** The page then said 10 days, or 6. That was too good:

- The noise of the chip was taken from one line of its table and a formula. Its published curve shows 1.6 times as much at the light level of the plan.
- The light chip itself draws up to 1.8 times as much with long flashes.
- The LED needs 12 us to settle, not 4. The datasheet shows that ambient light leaks in with less.
- Red and infrared were counted with different flash lengths in one plan. The chip cannot do that.

## What decides the result

- **Light that reaches the photodiode.** Expected, for each mA in the LED: green 10 nA, red and infrared 40 nA. High case: half of that. Nobody has measured it in this ring.
- **Size of the pulse.** 2 % of the light in green, 0.5 % in red, 1 % in infrared. All assumptions.
- **LED supply.** Counted at 3.3 V. Green at 30 mA may need more.
- **Room inside.** Walls of 0.30 mm, glue of 0.05 mm, 8 % for swelling, 28 mm of arc for the board. All assumptions. The board is filled to 52 %, which is very dense.
- **Always on.** 40 % of the total. Processor, charger, protection, motion and radio have to be measured first.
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
| still: infrared | 11.90 | 101 | 196 | 50.1 | 97.0 |
| still: red and infrared | 2.10 | 202 | 391 | 17.7 | 34.2 |
| moving: green, 30 s every 5 min | 0.95 | 221 | 437 | 8.8 | 17.3 |
| sport: two green flashes | 0.50 | 838 | 1689 | 17.5 | 35.2 |
| keeping raw data | 24.00 | 10 | 21 | 10.2 | 21.0 |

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

### Light for a clean pulse

| Light | Pulse, part of the light | Noise allowed, of the pulse | Flash, us | At the photodiode, nA | LED, mA, expected | high |
| --- | --- | --- | --- | --- | --- | --- |
| infrared | 1 % | 3 % | 29 | 764 | 19 | 38 |
| red | 0.5 % | 6 % | 29 | 764 | 19 | 38 |
| green | 2 % | 3 % | 117 | 148 | 15 | 30 |
| green, sport | 2 % | 1.5 % | 117 | 311 | 31 | 62 |

### Rich plan with a stronger or a weaker pulse, GRP140432

| Infrared pulse | Red pulse | Flash, us | Infrared LED, mA, expected / high | Average, uW | Days, expected / high |
| --- | --- | --- | --- | --- | --- |
| 2 % | 1 % | 29 | 8 / 17 | 147 / 236 | 10.0 / 5.5 |
| 1 % | 0.5 % | 29 | 19 / 38 | 175 / 295 | 8.4 / 4.4 |
| 0.5 % | 0.25 % | 59 | 29 / 57 | 256 / 461 | 5.7 / 2.8 |
| 0.3 % | 0.15 % | 59 | 62 / 62 | 406 / 483 | 3.6 / 2.7 |

### Average and battery life with GRP140432, 11.5 mAh

| Profile | Average, uW, expected / high | uA at 3.6 V | Days, expected | Days, high case |
| --- | --- | --- | --- | --- |
| rich | 175 / 295 | 49 / 82 | 8.4 | 4.4 |
| normal | 159 / 262 | 44 / 73 | 9.2 | 4.9 |
| saver | 104 / 153 | 29 / 42 | 14.2 | 8.5 |

### Days by size at 6.09 x 2.28 mm, expected / high

| US size | Cell | rich | normal | saver |
| --- | --- | --- | --- | --- |
| 6 | GRP140428, 9.4 mAh | 6.8 / 3.6 | 7.5 / 4.0 | 11.6 / 6.9 |
| 6 | made to measure, 9.7 mAh | 7.1 / 3.7 | 7.8 / 4.2 | 11.9 / 7.1 |
| 7 | GRP140430, 10.4 mAh | 7.6 / 4.0 | 8.3 / 4.5 | 12.8 / 7.7 |
| 7 | made to measure, 11.1 mAh | 8.0 / 4.2 | 8.9 / 4.7 | 13.6 / 8.1 |
| 8 | GRP140432, 11.5 mAh | 8.4 / 4.4 | 9.2 / 4.9 | 14.2 / 8.5 |
| 8 | made to measure, 12.4 mAh | 9.0 / 4.7 | 9.9 / 5.3 | 15.3 / 9.1 |
| 9 | GRP140432, 11.5 mAh | 8.4 / 4.4 | 9.2 / 4.9 | 14.2 / 8.5 |
| 9 | made to measure, 13.8 mAh | 10.0 / 5.3 | 11.0 / 5.9 | 16.9 / 10.1 |
| 10 | GRP140432, 11.5 mAh | 8.4 / 4.4 | 9.2 / 4.9 | 14.2 / 8.5 |
| 10 | made to measure, 15.1 mAh | 11.0 / 5.8 | 12.1 / 6.5 | 18.6 / 11.1 |
| 11 | GRP140432, 11.5 mAh | 8.4 / 4.4 | 9.2 / 4.9 | 14.2 / 8.5 |
| 11 | made to measure, 16.5 mAh | 12.0 / 6.3 | 13.2 / 7.1 | 20.3 / 12.1 |
| 12 | GRP140432, 11.5 mAh | 8.4 / 4.4 | 9.2 / 4.9 | 14.2 / 8.5 |
| 12 | made to measure, 17.8 mAh | 13.0 / 6.8 | 14.3 / 7.6 | 21.9 / 13.1 |
| 13 | GRP140432, 11.5 mAh | 8.4 / 4.4 | 9.2 / 4.9 | 14.2 / 8.5 |
| 13 | made to measure, 19.2 mAh | 13.9 / 7.3 | 15.4 / 8.2 | 23.6 / 14.1 |

### Compromises, size 10, expected / high

| Band, mm | Best listed cell | mAh | rich, days | normal, days | saver, days |
| --- | --- | --- | --- | --- | --- |
| 6.09 x 2.28 | GRP140432 | 11.5 | 8.4 / 4.4 | 9.2 / 4.9 | 14.2 / 8.5 |
| 6.09 x 2.65 | GRP140432 | 11.5 | 8.4 / 4.4 | 9.2 / 4.9 | 14.2 / 8.5 |
| 7.1 x 2.35 | GRP1606024 | 14 | 10.5 / 5.5 | 11.5 / 6.2 | 17.7 / 10.6 |
| 7.6 x 2.35 | GRP1606027 | 21 | 16.3 / 8.6 | 18.0 / 9.6 | 27.7 / 16.5 |
| 8.1 x 2.35 | GRP1606027 | 21 | 16.3 / 8.6 | 18.0 / 9.6 | 27.7 / 16.5 |
| 8.1 x 2.45 | GRP1607030 | 27 | 20.7 / 10.9 | 22.8 / 12.2 | 35.1 / 21.0 |
| 8.1 x 2.65 | GRP1607030 | 27 | 20.7 / 10.9 | 22.8 / 12.2 | 35.1 / 21.0 |

### Stage A, 8.5 x 3.0 mm with thicker walls, expected / high

| US size | Cell | mAh | rich, days | normal, days | saver, days |
| --- | --- | --- | --- | --- | --- |
| 6 | GRP1606027 | 21 | 16.3 / 8.6 | 18.0 / 9.6 | 27.7 / 16.5 |
| 7 | GRP1607030 | 27 | 20.7 / 10.9 | 22.8 / 12.2 | 35.1 / 21.0 |
| 8 | GRP1607030 | 27 | 20.7 / 10.9 | 22.8 / 12.2 | 35.1 / 21.0 |
| 9 | GRP1607030 | 27 | 20.7 / 10.9 | 22.8 / 12.2 | 35.1 / 21.0 |
| 10 | GRP1607030 | 27 | 20.7 / 10.9 | 22.8 / 12.2 | 35.1 / 21.0 |
| 11 | GRP1607030 | 27 | 20.7 / 10.9 | 22.8 / 12.2 | 35.1 / 21.0 |
| 12 | GRP1607030 | 27 | 20.7 / 10.9 | 22.8 / 12.2 | 35.1 / 21.0 |
| 13 | GRP1607030 | 27 | 20.7 / 10.9 | 22.8 / 12.2 | 35.1 / 21.0 |

Raw data of the plan 'rich': 7.0 MB a day, so the memory holds 3.9 days of it, next to 256 days of minutes.

Board arc from the part list: 27.7 mm at 5.0 mm width, 21.2 mm at 7.0 mm; 28 mm is reserved.
