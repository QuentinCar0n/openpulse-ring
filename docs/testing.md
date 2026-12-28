# Testing

```sh
cd firmware
make test     # unit tests with address and undefined-behaviour checkers
make mutate   # breaks the code on purpose, several minutes
make demo     # simulated ring
make arm      # cross-compile, needs arm-none-eabi-gcc
cd ../tools && python3 -m unittest discover -s tests
```

`python3 tools/figures.py` draws the diagrams again. A test fails if they no longer match the calculation.

## What the tests prove, and what they do not

The simulators in `firmware/tests/*_sim.h` copy the chips at register level, from the datasheets. They prove the logic of the drivers. **They do not prove that the datasheet was read correctly**: a mistake made in both driver and simulator stays hidden. Only a bench test can show it.

The heart in `tests/heart.h` is artificial and tidy. The results say nothing about accuracy on people.

## Beat-to-beat variation and sampling rate, simulated

Error of RMSSD over 40 artificial minutes with different heart rates:

| Light samples per second | No noise, typical (root mean square) / largest | Noise of 3 % of the pulse |
|---|---|---|
| 25 | 0.49 / 1.17 ms | 1.28 / 2.80 ms |
| 50 | 0.10 / 0.23 ms | 1.23 / 2.23 ms |
| 100 | 0.09 / 0.53 ms | 2.93 / 7.12 ms |

100 Hz is worse with noise because the beat finder smooths over fewer milliseconds there. The interesting line is the first: 25 Hz may be enough, and the battery calculation counts on it. Real fingers must confirm it.

**Corrected:** earlier versions of this table called a noise of 3 % at most "3 %". It is now 3 % root mean square, like everywhere else, and the errors are about twice as large.

## Light and noise, simulated

The simulated light chip has the noise that the datasheet shows. The driver chooses flash and current, then the test measures the noise at the photodiode that counts. Asked for: 3 % of the pulse.

| Pulse, part of the light | Flash | Noise at the near photodiode | Noise at the far photodiode |
|---|---|---|---|
| 3 % | 29 us | 3.3 % | 3.0 % |
| 2 % | 29 us | 2.9 % | 3.0 % |
| 1 % | 29 us | 2.9 % | 2.9 % |
| 0.5 % | 59 us | 3.3 % | 3.5 % |
| 0.3 % | 59 us | 3.1 % | **5.7 %**, because the near photodiode reaches its limit |

The far photodiode gets a tenth of the light here. That is an assumption. Skin, movement and daylight add noise that no simulation here contains.

## Memory chip, simulated

| Check | Result |
|---|---|
| The supply goes away in each of 240 transfers, also during a write and an erase | Every frame that was reported as saved is there |
| Each transfer fails once | Reported. The same frame can be written again |
| A block that loses bits, or takes nothing any more | Left out, no frame lost |
| The memory filled several times over, with restarts | The newest frames are there without a hole |
| Messages of 64 to 512 bytes, one in 90 lost | The phone gets every frame |

The test found a mistake in the first version of the driver: when a transfer failed during an erase, the next read came too early and got nonsense. The driver now waits after every failure.

## Planted faults

`tests/mutate.py` changes one place at a time and runs the tests. If they still pass, there is a hole in the tests. Add a line there when you add a check to the code. `python3 tests/mutate.py beats duty` runs only these modules.

## First steps on the bench

The datasheets leave these open, or a mistake would be costly.

| Question | How |
|---|---|
| Does 0x80 in the second byte read a MAX86141 register? | Read register 0xFF. Expect 0x25 |
| Does a slot with sequence code 0xA and `LED4_PA` = 0 stay dark? | Oscilloscope on the LED, or a photodiode |
| Does the interrupt come at the round that `max86141_irq_round()` names? | Toggle a light at a known time |
| Does the LIS2DUX12 wake up over SPI, and is the wake command harmless when it is awake? | `lis2dux12_init()` twice |
| Does it work in SPI mode 0? The text describes a clock that rests high, the timing tables give both modes | Try mode 0, then mode 3 |
| Does one read of several FIFO words return to the tag by itself? | Tap the board and look at the samples |
| Which device number does the TMP119 report, 0117h or 2117h? | Read register 0x0F. The driver accepts both |
| Does the TMP119 show 01 as its mode after a single measurement? | Read register 0x01 |
| What does a supply dip do? | Drop the supply for 10 ms. Expect one `LOST` |
| **How much current does each mode of `ringcalc` take?** | Power profiler, one mode at a time |
| **How much light reaches each photodiode, per mA?** The battery calculation assumes 10 nA for green at 30 degrees, 40 nA for red and infrared at 60 degrees | Five fingers, start with a low `max_ma`. Light divided by current is in every recording |
| **How large is the pulse at each photodiode?** Assumed: 2 % green, 0.5 % red, 1 % infrared | `beats_share()` on a still, warm hand and on a cold one |
| Does the AT25SL2561C take a second wake command while it is awake, and during an erase? | `at25sl_init()` twice, then a restart of the processor during an erase |
| Does the memory survive a real power cut? | Cut the supply a few hundred times while it writes, then compare |
| How fast does a real phone take raw data? | Seconds for 7 MB on the charger. Assumed: 80 |
| Is the noise of the chip as low as its curve says? | Steady LED on a white card, 743 nA, flash of 29 us: expect 224 pA root mean square |
| Does green still get its full current from 3.3 V at 30 mA? | Oscilloscope on the LED driver pin |

Then open a bench report, also when all is well.
