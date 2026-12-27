# Battery: does it fit, and does it last?

**Calculated, not measured.** Printed by `python3 -m ringcalc` in `tools/`. A test checks that this page and the code agree.

## Result

1. A cell that is on sale fits into a band of 6.09 x 2.28 mm: 4.5 x 1.4 x 31.9 mm, 11.5 mAh. Size 6 takes only 9.4 mAh and size 7 only 10.4 mAh.
2. It allows 34 uA on average for 12 days, and 27 uA for 15 days.
3. All sensors need 40 uA, or 69 uA in the high case. **The target is not reached: 10 days, or 5.**
4. The normal plan reaches 13 days, or 7 in the high case. The saving plan reaches 23, or 13.
5. A band that is 1.5 mm wider holds almost twice the energy.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/power-dark.svg">
  <img alt="Average power by use: always on 54, night infrared 53, sport 21, day green 9, night red and infrared 7 microwatts" src="pictures/power-light.svg">
</picture>

## Three plans

| Plan | Night | Day | Sport | Red and infrared |
|---|---|---|---|---|
| All sensors | infrared at 50 Hz, all night | green, 30 s every 5 min | 30 min | 10 % of the night |
| Normal | infrared at 25 Hz, all night | green, 30 s every 5 min | 30 min | 5 % of the night |
| Saver | infrared at 25 Hz, half of the night | green, 30 s every 15 min | none | none |

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/plan-dark.svg">
  <img alt="Timeline of one day: infrared and red at night, short green windows by day, movement and temperature all the time" src="pictures/plan-light.svg">
</picture>

The firmware uses the same windows, in [`duty.c`](../firmware/src/duty.c). The sampling rate is chosen by the application.

## What decides the result

- **LED current.** Expected: green 10 mA, infrared 5 mA, red 10 mA. High case: twice that. Nobody has measured what this ring needs.
- **Room inside.** Walls of 0.30 mm, glue of 0.05 mm, 8 % for swelling, 28 mm of arc for the board. All assumptions.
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

### Power by mode, 'all sensors'

| Mode | Hours a day | While running, uW, expected | high | Day average, uW, expected | high |
| --- | --- | --- | --- | --- | --- |
| always on | 24.00 | 54 | 73 | 54.2 | 72.8 |
| night: infrared, 50 Hz | 8.00 | 159 | 305 | 53.0 | 101.6 |
| night: oxygen raw data, red and infrared, 25 Hz | 0.80 | 213 | 418 | 7.1 | 13.9 |
| day: green, 25 Hz, 30 s every 5 min | 1.55 | 134 | 267 | 8.7 | 17.2 |
| sport: two green flashes, 50 Hz | 0.50 | 990 | 2000 | 20.6 | 41.7 |

### What 'always on' is made of, uW

| Part | Expected | High | Kind |
| --- | --- | --- | --- |
| processor asleep, 3 uA at 3 V | 10.2 | 10.6 | D |
| processor awake | 9.1 | 18.8 | A |
| charger on standby, 3 uA | 11.1 | 11.1 | D |
| motion sensor, 6.5 uA | 13.3 | 13.8 | D |
| flash memory asleep | 2.0 | 2.1 | A |
| skin temperature, once a minute | 0.4 | 0.4 | C |
| Bluetooth | 8.0 | 16.0 | A |

### Average and battery life with GRP140432, 11.5 mAh

| Profile | Average, uW, expected / high | uA at 3.6 V | Days, expected | Days, high case |
| --- | --- | --- | --- | --- |
| all sensors | 144 / 247 | 40 / 69 | 10.2 | 5.2 |
| normal | 113 / 189 | 31 / 52 | 13.0 | 6.8 |
| saver | 63 / 96 | 18 / 27 | 23.2 | 13.4 |

### Days by size at 6.09 x 2.28 mm, expected / high

| US size | Cell | all sensors | normal | saver |
| --- | --- | --- | --- | --- |
| 6 | GRP140428, 9.4 mAh | 8.3 / 4.3 | 10.6 / 5.6 | 19.0 / 11.0 |
| 6 | made to measure, 9.7 mAh | 8.6 / 4.4 | 10.9 / 5.8 | 19.6 / 11.3 |
| 7 | GRP140430, 10.4 mAh | 9.2 / 4.7 | 11.7 / 6.2 | 21.0 / 12.1 |
| 7 | made to measure, 11.1 mAh | 9.8 / 5.0 | 12.5 / 6.6 | 22.3 / 12.9 |
| 8 | GRP140432, 11.5 mAh | 10.2 / 5.2 | 13.0 / 6.8 | 23.2 / 13.4 |
| 8 | made to measure, 12.4 mAh | 11.0 / 5.6 | 14.0 / 7.4 | 25.1 / 14.5 |
| 9 | GRP140432, 11.5 mAh | 10.2 / 5.2 | 13.0 / 6.8 | 23.2 / 13.4 |
| 9 | made to measure, 13.8 mAh | 12.2 / 6.3 | 15.5 / 8.2 | 27.8 / 16.0 |
| 10 | GRP140432, 11.5 mAh | 10.2 / 5.2 | 13.0 / 6.8 | 23.2 / 13.4 |
| 10 | made to measure, 15.1 mAh | 13.4 / 6.9 | 17.0 / 9.0 | 30.5 / 17.6 |
| 11 | GRP140432, 11.5 mAh | 10.2 / 5.2 | 13.0 / 6.8 | 23.2 / 13.4 |
| 11 | made to measure, 16.5 mAh | 14.6 / 7.5 | 18.5 / 9.8 | 33.3 / 19.2 |
| 12 | GRP140432, 11.5 mAh | 10.2 / 5.2 | 13.0 / 6.8 | 23.2 / 13.4 |
| 12 | made to measure, 17.8 mAh | 15.8 / 8.1 | 20.1 / 10.6 | 36.0 / 20.8 |
| 13 | GRP140432, 11.5 mAh | 10.2 / 5.2 | 13.0 / 6.8 | 23.2 / 13.4 |
| 13 | made to measure, 19.2 mAh | 17.0 / 8.7 | 21.6 / 11.4 | 38.7 / 22.3 |

### Compromises, size 10, expected / high

| Band, mm | Best listed cell | mAh | all sensors, days | normal, days | saver, days |
| --- | --- | --- | --- | --- | --- |
| 6.09 x 2.28 | GRP140432 | 11.5 | 10.2 / 5.2 | 13.0 / 6.8 | 23.2 / 13.4 |
| 6.09 x 2.65 | GRP140432 | 11.5 | 10.2 / 5.2 | 13.0 / 6.8 | 23.2 / 13.4 |
| 7.1 x 2.35 | GRP1606024 | 14 | 12.8 / 6.5 | 16.2 / 8.6 | 29.1 / 16.8 |
| 7.6 x 2.35 | GRP1606027 | 21 | 19.9 / 10.2 | 25.3 / 13.4 | 45.4 / 26.2 |
| 8.1 x 2.35 | GRP1606027 | 21 | 19.9 / 10.2 | 25.3 / 13.4 | 45.4 / 26.2 |
| 8.1 x 2.45 | GRP1607030 | 27 | 25.3 / 13.0 | 32.1 / 17.0 | 57.6 / 33.2 |
| 8.1 x 2.65 | GRP1607030 | 27 | 25.3 / 13.0 | 32.1 / 17.0 | 57.6 / 33.2 |

### Stage A, 8.5 x 3.0 mm with thicker walls, expected / high

| US size | Cell | mAh | all sensors, days | normal, days | saver, days |
| --- | --- | --- | --- | --- | --- |
| 6 | GRP1606027 | 21 | 19.9 / 10.2 | 25.3 / 13.4 | 45.4 / 26.2 |
| 7 | GRP1607030 | 27 | 25.3 / 13.0 | 32.1 / 17.0 | 57.6 / 33.2 |
| 8 | GRP1607030 | 27 | 25.3 / 13.0 | 32.1 / 17.0 | 57.6 / 33.2 |
| 9 | GRP1607030 | 27 | 25.3 / 13.0 | 32.1 / 17.0 | 57.6 / 33.2 |
| 10 | GRP1607030 | 27 | 25.3 / 13.0 | 32.1 / 17.0 | 57.6 / 33.2 |
| 11 | GRP1607030 | 27 | 25.3 / 13.0 | 32.1 / 17.0 | 57.6 / 33.2 |
| 12 | GRP1607030 | 27 | 25.3 / 13.0 | 32.1 / 17.0 | 57.6 / 33.2 |
| 13 | GRP1607030 | 27 | 25.3 / 13.0 | 32.1 / 17.0 | 57.6 / 33.2 |

Board arc from the part list: 27.4 mm at 5.0 mm width, 21.0 mm at 7.0 mm; 28 mm is reserved.
