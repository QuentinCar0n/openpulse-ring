# Architecture

```mermaid
flowchart LR
  D[duty: which light, now?] -->|plan| L[MAX86141]
  L -->|SPI| D1[max86141 driver]
  M[LIS2DUX12] -->|SPI| D2[lis2dux12 driver]
  T[TMP119] -->|I2C| D3[tmp119 driver]
  D2 -->|moving?| D
  D1 & D2 -->|interrupt + sample number| C[clockfit]
  D1 --> P[pulse, beats, oxygen]
  P & D2 & D3 -->|once a minute| R[record]
  D1 & C -->|raw data| R
  R --> S[store] --> F[(AT25SL2561C)]
  F -->|on the charger| X[send] --> Y[phone]
```

[`examples/sim_ring.c`](../firmware/examples/sim_ring.c) connects all of this in one file. Read it first.

## Rules of the code

- **Nothing is lost in silence.** A driver returns `LOST` when samples are missing, restarts, and counts again from 0. The application writes a gap frame.
- **No value is better than a wrong value.** Each result has a confidence, and empty fields stay empty in memory.
- **When in doubt, dark.** If the light driver no longer knows the LED currents, it switches the chip off.
- **Write, then look.** Each setting is read back.
- **The board stays outside.** Drivers know one bus function and one sleep function.
- **No allocation, no globals.** All state is in structures that the caller owns.

## The plan is the battery

`duty_second()` runs once a second and returns one of six modes.

| Mode | Light | When |
|---|---|---|
| `DARK` | none | Charging, battery at 5 % or less, or between windows |
| `WEAR_CHECK` | a short look | Not worn, and moved since the last look. At most once a minute |
| `DAY` | green, 25 Hz | 30 s every 5 minutes |
| `REST` | infrared, 25 Hz | After 10 minutes without movement, day or night |
| `OXYGEN` | red and infrared, 25 Hz | At rest, 90 s every 10 minutes, or 60 s every 20 |
| `SPORT` | green without a break | When the person asks for it |

Turning over in bed does not end the rest. Movement has to add up to about a minute. At 15 % battery the saving plan takes over.

The application decides from the light whether a finger is there, because the limit depends on window and LEDs. It then sets `worn`.

[`ringcalc`](../tools/ringcalc) uses the same windows. A test compares both, so that the calculated battery life belongs to the real firmware plan.

## Heart rate and beats

`pulse` looks for a rhythm in 8 seconds of light. `beats` finds the steepest moment of each beat, places it between two samples with a curve through three points, and drops intervals that do not look like their neighbours. A missed beat is left out, not averaged in.

## Red and infrared

`oxygen` returns the ratio that every oximeter starts from. Turning it into a percentage needs a calibration on people for this exact ring. We have none, so there is no percentage anywhere.

## Memory and sending

`store` writes frames into a circle of blocks and finds the end again after a power cut. Minutes and raw data have an area each. `send` turns the memory into messages. The phone says how far it got, so a broken connection costs nothing and the ring keeps no list. Raw data leaves only on the charger, and nothing leaves without a secure connection.

## Loss of power, clocks, LED current

These parts come from OpenPulse Band. At every poll a driver reads back a register that differs from its default, so a chip that was reset is noticed. `clockfit` puts samples on the clock of the processor from the time of each interrupt. `max86141_agc()` keeps the light between 35 and 75 % of full scale and marks rounds around a change as `settling`. Start each window with the last good current, as the example does: this saves the first seconds.
