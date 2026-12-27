# Recording format, version 1

The same format as [OpenPulse Band](https://github.com/QuentinCar0n/openpulse-band), plus type 8. Readers of the band skip it.

File extension: `.opb`. A recording is a row of frames. All numbers are little-endian.

## Frame

| Byte | Size | Content |
|---|---|---|
| 0 | 2 | `OP` (0x4F 0x50) |
| 2 | 1 | Version: 1 |
| 3 | 1 | Type |
| 4 | 2 | Payload length N, at most 2048 |
| 6 | 4 | Sequence number, one more for each frame |
| 10 | 8 | Time in microseconds on the processor's clock, signed |
| 18 | N | Payload |
| 18 + N | 4 | CRC-32 (as in zlib) over bytes 0 to 17 + N |

## Payloads

| Type | Name | Content |
|---|---|---|
| 1 | info | u16 board number, then the firmware version as UTF-8 |
| 2 | plan | u8 rounds per second, u8 chips, u8 slots. For each slot: u8 chip that lights, u8 LED (0 = dark) |
| 3 | light | See below |
| 4 | motion | u32 first sample, u8 count, u8 samples per second, u8 range in g. Then i16 x, y, z per sample |
| 5 | temperature | i16, hundredths of a degree Celsius |
| 6 | event | u8 code. 1 = button |
| 7 | gap | u8 source: 1 light, 2 motion, 3 storage |
| 8 | minutes | u8 count (1 to 120), then 16 bytes per minute. See below |

**Light:** u32 first round, u8 count, u8 slots, u8 chips, then six u8 LED current codes (chip 0 LED 1 to 3, chip 1 LED 1 to 3; one step is 62/255 mA). Then for each round: u8 marks (bit 0 = current was changing, bit 1 = a path was at full scale) and one u24 per path, ordered by slot, chip, input. Ambient light is already removed.

**Motion:** one step is 0.0305 mg times the range. At a range of 8 g that is 0.244 mg.

The frame time of light and motion blocks belongs to the first sample.

**Minutes:** one row for each minute, without holes. The frame time is the start of the first minute. All fields are i16. The value -32768 means that nothing was measured.

| Byte | Field | One step | Range |
|---|---|---|---|
| 0 | Heart rate | 0.1 per minute | 0 to 3000 |
| 2 | Confidence | 1 % | 0 to 100 |
| 4 | RMSSD, change from beat to beat | 0.1 ms | 0 to 6000 |
| 6 | Skin temperature | 0.01 °C | -4000 to 10000 |
| 8 | Red against infrared. **Not an oxygen level** | 0.001 | 0 to 5000 |
| 10 | Movement, mean change of acceleration | 1 mg | 0 to 32000 |
| 12 | Battery | 1 % | 0 to 100 |
| 14 | u8 flags: 1 worn, 2 resting, 4 charging | | |
| 15 | u8, always 0 | | |

One frame an hour makes 23.6 KB a day, or 5.9 MB in 250 days.

## Rules for writers

- Write `info` at the start of every recording, and `plan` whenever the light plan changes. A plan is valid until the next one.
- Round numbers start at 0 after every `plan`.
- A light block holds consecutive rounds with the same LED currents. Start a new block when a current changes.
- After a loss, write a `gap` frame. Sample numbers then start at 0 again.

## Rules for readers

- Accept a frame only when the checksum is right. Otherwise move on by **one byte** and look again: the length field may be the damaged part.
- Skip unknown types. A later writer may add some without a new version number.
- A jump in the sequence number means missing frames.
- An unfinished frame at the end is normal after a power cut.

Never guess damaged content.
