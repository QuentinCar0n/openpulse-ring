# Research: targets and open rings

State of 27 December 2026.

## Targets

| | Oura Ring 5 | Ultrahuman Ring PRO |
|---|---|---|
| Width | 6.09 mm, official | not published |
| Thickness | 2.28 mm, official, plus a sensor dome of 0.7 mm | 2.65 mm, official |
| Weight | from 2 g, official | 3.3 to 4.8 g, official |
| Battery life | 6 to 9 days, official | 12 days, or 15 and more in a saving mode, official |
| Cell | 10.2 or 10.5 mAh, two teardowns (press) | not found |
| Charging | 80 minutes, official | 2.5 hours, contacts, official |
| Light | 2 emitters with 3 LEDs, 2 photodiodes, official. 12 light paths: press only | not published in detail. Oxygen "in development", official |
| Motion | accelerometer | 6 axes, official |
| Memory | 3 days, official | 250 days, official |
| Water | 100 m, official | 100 m, official |
| Price | from 399 USD, official | 479 USD, official |

The long battery life of the second comes with a thicker and heavier ring.

## Open projects

The licence is the one we read in the files of each project on this date.

| Project | Licence | State of the hardware | Use here |
|---|---|---|---|
| [openpulse-band](https://github.com/QuentinCar0n/openpulse-band) | Apache 2.0 | none yet | **Source of part of our code**, see [NOTICE](../NOTICE) |
| [SensWear](https://github.com/Sens-Wear/hardware) | MIT | Built. Its article publishes measured currents | Reference and possible bench platform. Nothing copied |
| [Onion-Ring](https://github.com/oniondas/Onion-Ring) | CERN-OHL-P, software MIT | simulated, 8.0 x 3.2 mm | Reference for antenna and heat. Nothing copied |
| [josearruticuanda/smart-ring](https://github.com/josearruticuanda/smart-ring) | MIT | board tested according to its author, no housing | Reference |
| [stawiski/open-ring](https://github.com/stawiski/open-ring) | CC BY-NC-SA, with a ban on AI training | published | Not used |
| [NexusGPT/openring](https://github.com/NexusGPT/openring) | several, by file | "No ring has been built yet" | Voice recorder, not used |
| [OpenZilo-Hardware](https://github.com/ziloai/OpenZilo-Hardware) | CERN-OHL-W | drawings | Not used: this licence does not fit into an Apache project |
| [thuhci/OpenRing](https://github.com/thuhci/OpenRing) | MIT | mostly app and models | Models to study later |
| [atc1441/ATC_RF03_Ring](https://github.com/atc1441/ATC_RF03_Ring) | GPL 3.0 | firmware for a shop ring | Never copied here |
| Several others without a licence file | none | | Not used |

### Why not start from the SensWear board?

| | SensWear | Needed for ring B |
|---|---|---|
| Complete ring, size 10 | 13.0 x 4.58 mm, measured by us in its 3D file | 6.09 x 2.28 mm |
| Flexible board | 52.5 x 8.5 mm | about 5 mm wide |
| Current at rest, connected | 0.436 mA, measured by its authors | 0.034 mA on average, everything included |
| Light and motion running | 3.15 mA, measured by its authors | |
| Processor | same family, 6 x 6 mm package | 2.4 x 2.2 mm |

It is a good open platform with another goal. To reach our size, every large part, the connectors, the switch and the outline would change. That is a new board, so we draw our own.

## Light sampling for heart rate variability

We found no source that decides between 25 and 50 Hz for a ring. Our own simulation is in [testing](testing.md). Real fingers must decide.
