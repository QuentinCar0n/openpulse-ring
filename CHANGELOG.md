# Changelog

## Unreleased

- **Packed raw data**, frame types 9 and 10. Every value comes back exactly. On artificial signals infrared at rest takes 9.5 bits a value instead of 24
- The simulated ring runs at 25 Hz like the rich plan, writes packed frames, and leaves out motion while nothing moves
- **The light driver asks for just enough light.** Before, it filled 35 to 75 % of the scale. Now it keeps the noise of the chip at a chosen part of the pulse, from the curve in the datasheet: `max86141_need()`, `max86141_flash()`, `max86141_aim()`, and `beats_share()` for the size of the pulse. Plans need `flash` and `light_na` now
- Flashes of 29, 59 or 117 us, one length for a whole plan because the chip has only one. The recording says which
- **Battery life corrected again: 8 days in the thin ring, 4 in the high case, instead of 10 and 6.** The chip is noisier than we had calculated. See the battery page
- The simulated light chip has noise, and the RMSSD test uses noise of 3 % root mean square instead of 3 % at most
- **Battery calculation corrected.** The protection chip was missing, the motion chip was counted too low in the saving plan, and infrared by day was missing
- New default plan, `duty_rich`, in place of `duty_full`: more light while the hand is still, and raw data is kept.
- Two lamps at 45 degrees and photodiodes at 15 degrees, for light paths of 30 and 60 degrees. Before: one lamp, 19 degrees
- Memory of 256 Mbit instead of 64
- Model of both rings and the cradle in CadQuery, with a check that every part fits. STEP files
- The model found a mistake: two parts hit the titanium of the thin ring. It now has a pocket, see the specification
- Computer pictures, two animations and eight diagrams, for light and dark pages

## 0.1.0, 27 December 2026

First public version. Tested on simulated chips only.

- Drivers for the LIS2DUX12 motion sensor and the TMP119 temperature sensor
- Driver for the MAX86141, clock fit, recording format and simple heart rate from OpenPulse Band
- Time between beats and RMSSD, raw red-infrared ratio, measuring plan
- Minute summaries: 250 days in 64 Mbit
- Simulated ring, planted-fault tests, Python reader
- Battery and size calculation, specification, patent reading list
