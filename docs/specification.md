# Ring specification

Draft, 27 December 2026. **Nothing has been built.** Every value says where it comes from:

- **official**: page of the manufacturer, or datasheet
- **calculated**: our own model, in [`tools/ringcalc`](../tools/ringcalc), or the [CAD model](../hardware/README.md)
- **simulated**: our code on artificial sensors
- **assumption**: a guess that a bench test has to replace

## 1. Goal

An open ring that records heart rate, heart rate variability, raw red and infrared light, skin temperature, movement and sleep signals. Final target:

- **Size:** 6.09 x 2.28 mm, the size that Oura publishes for its Ring 5
- **Performance:** 12 to 15 days and 250 days of memory, what Ultrahuman publishes for its Ring PRO

This takes two rings:

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/pair-dark.webp">
  <img alt="The thin titanium ring next to the thicker dark measuring ring" src="pictures/pair-light.webp">
</picture>

*Left: ring B. Right: ring A. Computer picture, not built.*

| | Ring A, measuring ring | Ring B, thin ring |
|---|---|---|
| Purpose | Measure real currents and real signals on a finger | The final target |
| Band | 8.5 x 3.0 mm | 6.09 x 2.28 mm |
| Cell | Grepow GRP1607030, 27 mAh (size 6: GRP1606027, 21 mAh) | Grepow GRP140432, 11.5 mAh (smaller in sizes 6 and 7) |
| Battery life, rich plan, calculated | 21 days, 11 in the high case | **8 days, 4 in the high case** |
| Battery life, normal plan, calculated | 23 days, 12 in the high case | 9 days, 5 in the high case |
| Housing | Printed or machined, can be opened | Titanium outside, clear resin inside |
| Can be built today? | Yes, if the supplier sells single cells | Not before ring A has given its numbers |

**Ring B does not reach its battery target with the rich plan, which is the default.** With the listed cell, 12 days allow 34 uA on average and 15 days allow 27 uA. The rich plan needs 49 to 82 uA by calculation. The full sum is in [battery](battery.md).

### What will not equal a finished product

| Point | Why |
|---|---|
| Size and battery life together | Oura gives 6 to 9 days in this size (official). Ultrahuman gives 12 to 15 days in a ring that is 2.65 mm thick (official) |
| Heart rate and sleep algorithms | They come from years of data on many people. We start with none |
| Oxygen percentage | Needs a calibration study on people. We give the raw ratio only |
| Water, 100 m | Needs a sealed shell, pressure tests and many samples. Our first goal is hand washing |
| Finish, weight from 2 g, sizes 6 to 13 | Each size needs its own flexible board, cell and shell |
| Health features | Any medical claim needs approval. This project makes none |

What can be better: open raw data, a plan that everyone can read and change, and a ring that says what it does not know.

## 2. Requirements

| ID | Requirement | Ring A | Ring B |
|---|---|---|---|
| R1 | Band, width x thickness, without the sensor dome | 8.5 x 3.0 mm | 6.09 x 2.28 mm |
| R2 | Average current from the cell, rich plan | measured, whatever it is | 34 uA or less |
| R3 | Night heart rate against a chest strap, mean absolute error | 2 bpm or less | the same |
| R4 | Night RMSSD against a chest strap, median error per 5 minutes | 10 % or less | the same |
| R5 | Skin temperature, change from night to night | 0.1 °C | the same |
| R6 | Memory for minute summaries | 250 days | 250 days |
| R6b | Memory for raw data, rich plan | 4 days | 4 days |
| R7 | Skin side, at the highest setting and in a warm room | 41 °C or less | the same |
| R8 | Water | none | hand washing first |
| R9 | Light | dark after any software crash | the same |
| R10 | Battery | never charged on the finger | the same |

R3 to R5 are targets of this project, not results.

## 3. Parts

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/blocks-dark.svg">
  <img alt="Block diagram: sensors, processor, memory, phone, charger, cell and two supplies" src="pictures/blocks-light.svg">
</picture>

Stock and price are snapshots from 27 December 2026, for one piece. LCSC values come from [jlcsearch](https://jlcsearch.tscircuit.com). They change every day.

| Job | Part | Body, mm | Current that matters (official) | Stock and price |
|---|---|---|---|---|
| Processor and Bluetooth | nRF54L15-CAAA, 0.3 mm pitch | 2.4 x 2.2 | about 3 uA asleep with 256 KB memory | DigiKey, 2,146 to 3,515 depending on region, about 3.4 EUR |
| Light sensor chip | MAX86141, 0.4 mm pitch | 2.05 x 1.85 | 11 uA at 25 Hz, 23 uA at 50 Hz, without LED | LCSC 92, 3.75 USD |
| LEDs, green, red, infrared, two | ams OSRAM SFH 7016 | 1.85 x 1.65 x 0.6 | set by firmware | Listed by DigiKey, price not read. LCSC has only a copy with a similar name |
| Photodiodes, two | VEMD8080 | 4.8 x 2.5 x 0.48 | none | LCSC 2,454, 0.97 USD |
| Switch between the two lamps | not chosen | 1.2 x 0.8, assumption | not in the calculation | |
| Motion | LIS2DUX12 | 2 x 2 x 0.74 | 6.5 uA at 50 Hz. 3 uA only at 1.6 Hz | LCSC 5,000, 4.47 USD |
| Skin temperature | TMP119 | 0.95 x 1.49 | 0.15 uA asleep | LCSC 222, 3.46 USD. The TMP117 also works: 1,335, 2.56 USD |
| Charger, power path | BQ25180 | 1.6 x 1.1 | 3 uA from the cell | LCSC 6,632, 1.87 USD |
| 1.8 V supply | TPS62840 | 0.97 x 1.47 | 60 nA | LCSC 2,362, 1.14 USD |
| 3.3 V for the LEDs | TPS63900 | 2.5 x 2.5 x 0.8 | 75 nA | LCSC 3,603, 0.99 USD |
| Battery protection | not chosen | 1.5 x 1.5, assumption | 4 uA, assumption. 1 uA or less would add almost a day | |
| Memory, 256 Mbit | AT25SL2561C in WLCSP | 3.36 x 3.79 x 0.52 | 0.6 uA asleep, 3.2 mA while writing | DigiKey: none in stock, 12 weeks, about 5 USD, according to a search result. Plan B: 128 Mbit, 2.6 days of raw data |

The chips with a price above come to about 27 USD per ring, including two photodiodes. LEDs, small parts, board, cell and shell are not in this sum.

Why these and not others:

- **Sensor chip:** the MAX86174A draws a little less, but its public datasheet is short. The AFE4432 shows its registers only under a confidentiality agreement. An open project cannot use either well. The MAX86141 already has a tested driver.
- **Motion:** a chip with a gyroscope (LSM6DSV16X) needs 17 uA for the accelerometer alone. That is half of the whole budget.
- **Memory:** the rich plan makes about 6 MB of raw data a day. The first choice, 64 Mbit, held little more than one day.
- **No Nordic power chip:** the nPM1300 would replace three parts, but LCSC had 21 pieces.

## 4. The stack, in millimetres

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/stack-dark.svg">
  <img alt="Layers of both rings to scale, from the finger to the outer wall" src="pictures/stack-light.svg">
</picture>

All shell values are assumptions. Cell sizes are official.

| Layer, from outside to finger | Ring A, battery side | Ring B, battery side | Ring B, sensor side |
|---|---|---|---|
| Outer wall | 0.60 | 0.30 titanium | 0.30 titanium |
| Glue | 0.05 | 0.05 | 0.05 |
| Cell, or parts on the board | 1.60 | 1.40 | 0.80 |
| Free room for swelling, 8 % | 0.13 | 0.11 | |
| Flexible board | | | 0.20 |
| LEDs and photodiodes | | | 0.60 |
| Glue | 0.05 | 0.05 | |
| Inner wall or window | 0.45 | 0.30 | 0.30 |
| **Sum** | **2.88** | **2.21** | **2.25** |
| Target | 3.0 | 2.28 | 2.28, plus a dome of up to 0.7 |

The thin ring has **0.03 to 0.07 mm** left. A sheet of paper is thicker than that. This is a calculation that closes, not a design that is safe.

**The table is too kind to the sensor side.** The [CAD model](../hardware/README.md) shows why: chips are flat and the ring is round, so the ends of a wide chip stand closer to the outer wall. The TPS63900 (2.5 x 2.5 x 0.8 mm) and the tallest coil hit the titanium. The model now has a pocket there: the wall is 0.20 mm instead of 0.30 mm over 17 degrees. With it, no part touches another one. If a wall of 0.20 mm is too weak, a flatter supply chip has to be found.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/layout-dark.svg">
  <img alt="The thin ring seen along the finger: battery on top, sensors and board below" src="pictures/layout-light.svg">
</picture>

### Where the light goes

Two lamps stand at 45 degrees to each side of the middle, two photodiodes at 15 degrees. So every flash has one photodiode at 30 degrees and one at 60. The MAX86141 reads both at once. Earlier versions had one lamp in the middle with photodiodes at about 19 degrees. That is far from the best angles we found published: a [study on 10 people](https://www.ncbi.nlm.nih.gov/pmc/articles/PMC12567997/) found the best signal at 30 degrees in green and at 60 degrees in red and infrared. Two makers of rings paid for that study. The gold contacts moved outwards to make room.

The new layout fits in the CAD model, with the larger memory. The switch between the lamps is a block of assumed size, not a chosen part.

### By ring size, ring B

Bore = 16.51 mm at US size 6, plus 0.8128 mm per size. The board takes 28 mm of arc: 27.7 mm calculated from the part list at 52 % filling. That is very dense for a flexible board, and only a real layout can prove it. If the board needs 3 mm more, sizes 6 to 8 take a smaller cell.

| US size | Bore, mm | Arc left for the cell, mm | Listed cell | mAh |
|---|---|---|---|---|
| 6 | 16.5 | 28.5 | GRP140428 | 9.4 |
| 7 | 17.3 | 31.0 | GRP140430 | 10.4 |
| 8 | 18.1 | 33.6 | GRP140432 | 11.5 |
| 9 | 18.9 | 36.1 | GRP140432 | 11.5 |
| 10 | 19.8 | 38.7 | GRP140432 | 11.5 |
| 11 | 20.6 | 41.2 | GRP140432 | 11.5 |
| 12 | 21.4 | 43.8 | GRP140432 | 11.5 |
| 13 | 22.2 | 46.3 | GRP140432 | 11.5 |

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/sizes-dark.svg">
  <img alt="Calculated days of the thin ring: size 6 4 to 7, size 7 4 to 8, sizes 8 to 13 4 to 8" src="pictures/sizes-light.svg">
</picture>

A cell made for size 10 could hold about 15 mAh. That is a straight line through four listed cells. Nobody sells it.

## 5. Cell

Supplier: [Grepow](https://www.grepow.com/wearables/smart-ring.html), curved lithium cells for rings. Dimensions and capacity are published. **Price, minimum order, stock and matching ring size are not.** One question to the supplier settles these, before any drawing:

1. Do you sell 5 to 20 pieces of GRP1607030 and GRP140432? Price and lead time?
2. Which inner radius does each have, and with which tolerance?
3. How thick is it at the end of its life?
4. Is there a protection circuit and a temperature sensor?
5. Can you send the UN 38.3 and IEC 62133 reports for this exact model?

If the answer to 1 is no, ring A starts with a small round-corner cell in a thicker housing, only to measure current.

## 6. Energy

The model, all inputs and every table are in [battery](battery.md). In short, for the rich plan:

| Part | Day average, expected | High case |
|---|---|---|
| Always on: processor, charger, protection, motion, radio | 71 uW | 90 uW |
| Hand still, infrared, 11.9 h | 50 uW | 97 uW |
| Hand still, red and infrared, 2.1 h | 18 uW | 34 uW |
| Half an hour of sport | 17 uW | 35 uW |
| Keeping raw data | 10 uW | 21 uW |
| Moving, green, 30 s every 5 min | 9 uW | 17 uW |

**Check against the real world:** Oura publishes 6 to 9 days, and two teardowns report 10.2 and 10.5 mAh. That makes 49 to 73 uA. Our expected case, 49 uA, is at the low end of that. Our high case, 82 uA, is above it.

Three ways to 12 days in ring B, best first:

1. **Less current while asleep.** 40 % of the total is always on. A protection chip at 1 uA instead of 4 adds half a day.
2. **Less LED current.** The driver asks for just enough light to keep the noise of the chip at 3 % of the pulse. The model assumes that this takes 19 mA of infrared in flashes of 29 us at the photodiode 60 degrees away. If the photodiode at 30 degrees is good enough on a still hand, a tenth of the red and infrared light is enough: 11 days, 6 in the high case. Only a finger can tell.
3. **A wider band.** At 7.6 x 2.35 mm a listed cell of 21 mAh gives 16 days, 9 in the high case. Width buys far more than thickness.

Light runs at 25 Hz. In our simulation the beat-to-beat error is 1.3 ms, against 1.2 ms at 50 Hz (root mean square, artificial pulse with 3 % noise). Real fingers must confirm it.

The numbers include keeping raw data and sending it on the charger. Sending it from the cell every day would cost about one day.

## 7. Memory

One minute takes 16 bytes: heart rate, confidence, RMSSD, temperature, red-infrared ratio, movement, battery and flags. In frames of one hour, 250 days take 5.9 MB of the 32 MB. See the [recording format](record-format.md).

The rest is for raw data: about 7 MB a day in the rich plan, so 3.9 days next to the minutes. Raw data leaves on the charger, and the oldest is overwritten first. The firmware packs it without loss.

The chip is divided into 512 blocks of 64 KB: 94 for minutes, 418 for raw data. Each part is written in a circle, so a block for raw data is erased about once in 4 days. The datasheet allows 100,000 times. A power cut costs the frame that is being written, and nothing older. Every write is read back, and a worn block is left out. All of this is tested on a simulated chip only.

## 8. Antenna

A metal ring blocks radio waves and a finger absorbs them. Two ways:

| Way | For | Against |
|---|---|---|
| Printed or ceramic antenna under a gap in the metal | Easy to try, used in ring A with a plastic shell | A gap in the metal of ring B weakens the shell and shows |
| The titanium shell is the antenna | No gap | Needs a feed contact of very low resistance, and tuning on a real hand |

The open project [Onion-Ring](https://github.com/oniondas/Onion-Ring) simulated the second way: -8 to -11 dB in total, with a feed of about 3 ohm, where a contact of 1 ohm already costs about 1 dB. That is a simulation of another ring, not a result for this one. Plan: ring A uses a plastic shell and a chip antenna. A titanium dummy with the same board is measured next to it before ring B is drawn.

**Gate:** 24 hours on a hand, phone in the pocket on the other side, no minute lost.

## 9. Charging

- Two gold contact pads on the finger side, and a cradle with spring pins. No coil: at 6 mm width it would take thickness and bring heat.
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/cradle-dark.webp">
  <img alt="The ring on its cradle. A post fills the bore" src="pictures/cradle-light.webp">
</picture>

- The cradle holds the ring with a **mechanical clip, no magnet**. See [patents](patents.md).
- The BQ25180 has a safety timer, a temperature input and a lower limit for the cell voltage. Its defaults are not right for a cell of 11.5 mAh: the firmware must set the charge current (5 mA is the smallest) and the voltage of the chosen cell before charging starts.
- Contact pads must carry no voltage while worn. This is a bench test, because sweat and gold corrode when current flows.
- At 5 mA, 11.5 mAh need about 2.5 to 3 hours. Oura publishes 80 minutes.

## 10. Sealing

| Step | Goal | Test |
|---|---|---|
| Ring A | Sweat and splash. Taken off for washing | 10 minutes in a damp chamber, then a current check |
| Ring B, first units | Hand washing | 30 minutes under 1 m of water, IPX7 |
| Later | Swimming | Pressure test by a laboratory |

Ring B is filled with clear resin under vacuum. A filled ring cannot be opened, so the cell cannot be replaced. That is a real cost for an open project and is one more reason for ring A.

## 11. Battery safety on a finger

In September 2025 a ring from a large maker swelled on a finger and had to be removed in a hospital, according to press reports. A ring cannot be dropped like a phone, so this comes before every other goal.

1. **Room to swell outwards.** Between the cell and the outer wall, 8 % of the cell thickness stays free. The inner wall must be the stiffer one, so that the bore never shrinks.
2. **Protection in hardware:** over-current, over-charge, deep discharge, next to the cell. Software is never the only barrier.
3. **Temperature sensor at the cell.** No charging below 0 or above 45 °C, or outside the narrower limits of the cell.
4. **Never charge on the finger.** The cradle makes it impossible by its shape.
5. **Warn early.** The app compares each full charge with the first ones. A sudden loss of capacity means: take the ring off, stop using it.
6. **A way off.** The ring must break under the cutter that emergency rooms use for titanium. Test on dummies, with the cell in place, because a cutter that hits a cell can start a fire.
7. **Bake and squeeze tests** on ten finished dummies before anyone sleeps with a ring.

No ring with a cell goes on a finger before a second, qualified person has checked points 1 to 7.

## 12. Light and skin

- LED current is limited in the plan (`max_ma`), and the driver never goes above it (simulated).
- The LED supply is off by default and a hardware watchdog cuts it.
- Exposure is calculated against IEC 62471 at the highest setting before a person wears it.
- Skin side: materials with a skin-contact data sheet, no nickel at the surface.

## 13. Bench equipment, for a decision

Nothing has been bought. Prices are snapshots from shop pages, before tax and shipping.

| Item | Price | Delay | Why |
|---|---|---|---|
| nRF54L15-DK | 39 USD | In stock at several DigiKey sites, one page showed 0 | Runs the real firmware. **First** |
| MAX86140EVSYS, MAX86141 board | about 140 to 160 USD | Mouser 6 in stock | First real test of the light driver. **First** |
| STEVAL-MKI238A, LIS2DUX12 board | about 16 USD | In stock at ST | First real test of the motion driver. **First** |
| Power Profiler Kit II | 89 to 97 USD | RS UK had 58, Avnet 28 weeks | Measures the microamperes this project depends on. **First** |
| Polar H10 chest strap | about 90 to 105 USD | In stock | Reference for R3 and R4 |
| TMP119 board | price not found | not found | A bare chip on an adapter does the same |
| SensWear kit | price not found, the shop page refuses automatic reading | not found | A ready ring platform with the same processor. Useful for wearing tests, too thick and hungry for our size |
| Curved cells | on request | on request | Section 5 |

The four items marked **First** cost about 285 to 310 USD.

## 14. Cost of the rings, assumption

No quote has been asked for. Rough order of magnitude for 5 rings of type A:

| Item | For 5 rings |
|---|---|
| Chips with a known price, 5 sets and one spare | about 145 USD |
| LEDs, crystals, small parts | 50 to 100 USD, assumption |
| Flexible board with 0.3 mm pitch, assembled | 600 to 2,000 USD, assumption. This is the item to quote first |
| Cells | unknown |
| Printed shells and cradle | 50 to 150 USD, assumption |

Ring B adds titanium shells, resin moulds and one tool set **per size**.

## 15. Order of work and gates

| Step | Gate to the next step |
|---|---|
| 1. Drivers, plan, format, simulated ring | Done, on simulated chips only |
| 2. Kits on a desk | Every line of [first bench steps](testing.md#first-steps-on-the-bench) answered |
| 3. Finger on the kit, no battery | LED current for a clean pulse on 5 fingers. New numbers in `ringcalc` |
| 4. Lawyer | Written advice on [patents](patents.md), before anything is manufactured |
| 5. Cell supplier and board factory | Written answers on cells, 0.3 mm pitch and bending radius |
| 6. Ring A, one size | Average current measured for 7 days on a table. Safety list of section 11 |
| 7. Ring A on 5 informed adults | R3, R4 and R5 |
| 8. Titanium dummy | Antenna gate of section 8 |
| 9. Ring B | Only if the measured current gives 7 days or more in the cell of the chosen size |

If step 6 shows 60 uA or more, ring B becomes a choice: less than 7 days at 6.09 mm, or 13 days in a band of 7.6 mm.

## 16. Risks

| Risk | What it would do | Action |
|---|---|---|
| The cell is not sold in small numbers | No ring A in this shape | Ask first, section 5 |
| Patents | No manufacture or sale in some countries | Lawyer, step 4 |
| Expected power is too optimistic | 4 days instead of 8 | Step 3 and 6 |
| Processor sleeps with more current than the datasheet says. Nordic lists a fault of this kind | Battery life | Apply the workaround, measure |
| 0.3 mm pitch on a bent flexible board | Broken joints | Stiffener under each chip, bend only between them |
| MAX86141 stock is low | No boards | Buy with the first order, or use the MAX86140 with one input |
| The 256 Mbit memory cannot be bought | 1 to 2 days of raw data instead of 4 | Ask early, plan B in section 3 |
| Photodiodes 4.8 mm long on a curved surface | Air gap, weak signal | Try smaller diodes in step 3 |
| Ring turns on the finger | Lost signal | Compare palm side and back in step 7 |

## Sources

Targets, open projects and press sources are in [research](research.md). Datasheets:

- nRF54L15: <https://www.nordicsemi.com/Products/nRF54L15>, sleep current fault: <https://docs.nordicsemi.com/r/bundle/errata_nrf54l15_rev1/page/err/nrf54l15/rev1/latest/anomaly_l15_31.html>
- MAX86141: <https://www.farnell.com/datasheets/2580845.pdf>
- LIS2DUX12, DS14071 rev 9: <https://www.st.com/en/mems-and-sensors/lis2dux12.html>
- TMP119, SNIS236: <https://www.ti.com/lit/ds/symlink/tmp119.pdf>
- BQ25180: <https://www.ti.com/lit/ds/symlink/bq25180.pdf>
- AT25SL2561C, R10DS0427EU0200: <https://www.renesas.com/en/products/at25sl2561c>
- TPS62840: <https://www.ti.com/lit/ds/symlink/tps62840.pdf>
- TPS63900: <https://www.ti.com/lit/ds/symlink/tps63900.pdf>
- Cells: <https://www.grepow.com/wearables/smart-ring.html> and <https://grepow.com/shaped-battery/curved-battery.html>
- Swollen ring, September 2025: reports by 9to5Google, Android Authority and Engadget

Bench prices: [DigiKey, nRF54L15-DK](https://www.digikey.com/en/product-highlight/n/nordic-semi/nrf54l15-wireless-soc-development-kit), [Mouser, MAX86140EVSYS](https://www.mouser.com/c/embedded-solutions/engineering-tools/sensor-development-tools/multiple-function-sensor-development-tools/?q=8614), [ST, STEVAL-MKI238A](https://estore.st.com/en/products/evaluation-tools/product-evaluation-tools/mems-motion-sensor-eval-boards/steval-mki238a.html), [RS, Power Profiler Kit II](https://uk.rs-online.com/web/p/development-kits/2119949), [Avnet, Power Profiler Kit II](https://www.avnet.com/americas/product/nordic-semiconductor/nrf-ppk2/evolve-52912042), [Scheels, Polar H10](https://www.scheels.com/p/polar-h10-heart-rate-sensor/25882-92061851).
