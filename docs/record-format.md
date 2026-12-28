# Recording format, version 1

The same format as [OpenPulse Band](https://github.com/QuentinCar0n/openpulse-band), plus types 8 to 10. Readers of the band skip them.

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
| 2 | plan | u8 rounds per second, u8 chips, u8 slots. For each slot: u8 chip that lights, u8 LED (0 = dark). Then u8 length of a flash in microseconds: 29, 59 or 117. Older recordings end before this byte |
| 3 | light | See below |
| 4 | motion | u32 first sample, u8 count, u8 samples per second, u8 range in g. Then i16 x, y, z per sample |
| 5 | temperature | i16, hundredths of a degree Celsius |
| 6 | event | u8 code. 1 = button |
| 7 | gap | u8 source: 1 light, 2 motion, 3 storage |
| 8 | minutes | u8 count (1 to 120), then 16 bytes per minute. See below |
| 9 | light, packed | The same content as type 3 in fewer bytes. See below |
| 10 | motion, packed | The same content as type 4 in fewer bytes. See below |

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

## Packed light and motion

Nothing is rounded: every value comes back exactly. Each value is guessed from the ones before it, and only the error is stored, with few bits (Rice code). Errors are small because a pulse is smooth.

**Head.** Type 9 starts with the same 13 bytes as type 3. Type 10 starts with the same 7 bytes as type 4. Then come bits, the highest bit of each byte first. The last byte is filled up with zeros.

| Order of the bits | Type 9 | Type 10 |
|---|---|---|
| 1 | 1 bit: are there marks? If so, 2 bits per round: full scale, then current was changing | |
| 2 | One column per path, in the order slot, chip, input | Three columns: x, y, z |
| Width W of a value | 19 bits | 16 bits, after adding 32768 |

**A column** of `count` values:

| Bits | Content |
|---|---|
| 2 | Order G of the guess, 0 to 3 |
| W | G = 0: the mean of the column. Otherwise: the first value, which is then not stored again |
| rest | The other values in groups of 32. The last group may be shorter |

**A group** starts with 5 bits, k. If k is 31, each value follows with W bits. Otherwise each value is an error e = value - guess:

1. u = 2e if e is 0 or more, else -2e - 1.
2. As many ones as u divided by 2^k, rounded down. Then a zero. Then the lowest k bits of u.

| Guess for the next value | From the values a, b, c before it, a is the last |
|---|---|
| G = 0 | the mean |
| G = 1 | a |
| G = 2 | 2a - b |
| G = 3 | 3a - 3b + c |

With fewer than G values before it, the guess uses as many as there are.

A writer holds at most 250 rounds and 800 values in one light frame. That always fits into 2048 bytes, even when nothing can be saved.

| Artificial signal at 25 Hz, frame included | Bits per value | Not packed |
|---|---|---|
| Infrared at rest, as bright as the battery plan asks for | 9.5 | 24 |
| Infrared at rest, up to 55 % of full scale | 11.0 | 24 |
| Green while moving | 6.6 | 24 |
| Infrared while moving | 10.9 | 24 |
| Motion, still | 5.4 | 16 |
| Motion, walking | 11.7 | 16 |

Real fingers will need more or fewer. Nobody has measured it.

## Rules for writers

- Write `info` at the start of every recording, and `plan` whenever the light plan changes. A plan is valid until the next one.
- Round numbers start at 0 after every `plan`.
- A light block holds consecutive rounds with the same LED currents. Start a new block when a current changes.
- Motion blocks in which nothing moved may be left out. The sample numbers go on, so a reader sees how much was left out.
- After a loss, write a `gap` frame. Sample numbers then start at 0 again.

## Rules for readers

- Accept a frame only when the checksum is right. Otherwise move on by **one byte** and look again: the length field may be the damaged part.
- Skip unknown types. A later writer may add some without a new version number.
- A jump in the sequence number means missing frames. A jump in the sample numbers of motion alone means that nothing moved there.
- An unfinished frame at the end is normal after a power cut.

Never guess damaged content.
