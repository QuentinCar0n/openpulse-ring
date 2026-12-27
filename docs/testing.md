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
| 25 | 0.39 / 0.81 ms | 0.69 / 1.60 ms |
| 50 | 0.12 / 0.52 ms | 0.46 / 1.07 ms |
| 100 | 0.08 / 0.48 ms | 1.20 / 2.37 ms |

100 Hz is worse with noise because the beat finder smooths over fewer milliseconds there. The interesting line is the first: 25 Hz may be enough, and it would save almost a fifth of the battery. Real fingers must confirm it.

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
| **Which LED current gives a clean pulse?** | Five fingers, start with a low `max_ma` |

Then open a bench report, also when all is well.
