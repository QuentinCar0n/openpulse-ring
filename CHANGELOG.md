# Changelog

## Unreleased

- **Packed raw data**, frame types 9 and 10. Every value comes back exactly. On artificial signals light at rest takes 7.4 bits a value instead of 24
- The simulated ring runs at 25 Hz like the rich plan, writes packed frames, and leaves out motion while nothing moves
- The battery page now names what the light driver does not do yet: short flashes and little light
- **Battery calculation corrected.** The protection chip was missing, the motion chip was counted too low in the saving plan, and infrared by day was missing
- New default plan, `duty_rich`, in place of `duty_full`: more light while the hand is still, and raw data is kept. 10 days in the thin ring, 6 in the high case, calculated.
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
