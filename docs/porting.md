# Porting to your board

Add `firmware/include` to the include path and compile `firmware/src/*.c`. You need C11, `sqrtf`, `fabsf` and `qsort`.

## 1. Give the drivers a bus

```c
static int spi(void *ctx, const uint8_t *tx, uint8_t *rx, size_t n) {
    /* pull the chip select of ctx low, exchange n bytes, release it */
    return ok ? 0 : -1;
}
static int i2c(void *ctx, uint8_t addr, const uint8_t *tx, size_t tx_n, uint8_t *rx, size_t rx_n) {
    /* write tx, then read rx after a repeated start when rx_n is not 0 */
    return ok ? 0 : -1;
}
static void sleep_ms(void *ctx, int ms) { /* at least ms */ }
```

SPI mode 0, most significant bit first. The longest SPI transfer is 386 bytes.

The memory chip AT25SL2561C works in the same mode. The longest transfer of its driver is 261 bytes, and the clock may go up to 80 MHz.

| | MAX86141 | LIS2DUX12 |
|---|---|---|
| Interrupt pin | INTB, active low | INT1, active high |

## 2. Start

```c
static max86141_t light;
light.chip[0].bus = (spi_bus_t){spi, sleep_ms, &cs_light};
max86141_init(&light, 1);

static lis2dux12_t motion;
motion.bus = (spi_bus_t){spi, sleep_ms, &cs_motion};
lis2dux12_init(&motion);
lis2dux12_start(&motion, LIS2DUX12_50HZ, LIS2DUX12_8G);

static tmp119_t skin = {.bus = {i2c, sleep_ms, NULL}, .addr = 0x48};
tmp119_init(&skin);
```

Choose `max_ma` of the light plan for **your** LEDs. See [safety](safety.md).

**How much light?** Ask for what a clean pulse needs, not for a full scale. Too much light empties the battery, too little drowns the pulse in the noise of the chip:

```c
float pulse = 0.01f;                                     /* a guess at first: a beat takes 1 % of the light */
plan.flash = max86141_flash(pulse, 0.03f);               /* the cheapest flash. One length for all LEDs of a plan */
plan.light_na[2] = max86141_need(plan.flash, pulse, 0.03f); /* infrared. Noise of 3 % of the pulse */
plan.far[2] = true;                                      /* counts at the far photodiode, 60 degrees away */
/* after each good minute at rest */
pulse = beats_share(samples, n, 25, beats, found);
max86141_aim(&light, MAX86141_LED3, max86141_need(plan.flash, pulse, 0.03f));
```

`sim_ring.c` does this for all three colours, with a lower and an upper limit for `pulse`.

## 3. Once a second

```c
duty_mode_t mode = duty_second(&duty, &input);
/* when it changed: stop the light, judge the window, start the new light plan */
```

## 4. On every interrupt

In the interrupt: store the time, wake a thread. In the thread:

```c
clockfit_add(&clock, max86141_irq_round(&light), irq_time_us);  /* before poll */
int e = max86141_poll(&light);
if (e == MAX86141_LOST) { /* write a gap frame, call clockfit_init() again */ }
while (max86141_take(&light, &round) == MAX86141_OK) { /* use it */ }
max86141_agc(&light);
```

The motion driver works the same way. Use the time of the **interrupt**, not the time of the read. Also poll the light from a timer every two times `max86141_poll_ms()`: if a chip loses power, no interrupt will ever come. Do not poll more often, or the buffer never fills up to the interrupt and the clocks are never compared.

## Return values

| Value | Meaning | What to do |
|---|---|---|
| `OK` | Done | |
| `NONE` | Nothing to take, or not running | Wait |
| `LOST` | Samples are missing, recording runs again | Write a gap, reset the clock fit |
| `BUS` | Transfer failed or a setting did not stick | Try again. If it stays, call `init` and `start` |
| `WRONG_CHIP` | Unknown part number, or it does not wake up | Check wiring and part |
| `BAD_PLAN` | Setting outside the limits | Fix the plan |

A driver is not safe to call from two threads at once.

## Raw data

```c
static record_light_pack_t held;                       /* 3.5 KB */
record_light_begin(&held, plan.slots, 1);              /* after every start of the light */
if (!record_light_add(&held, &round)) {                /* full, a hole, or another LED current */
    /* write record_light_packed(...), then: */
    record_light_begin(&held, plan.slots, 1);
    record_light_add(&held, &round);
}
```

Write what is held before you stop the light, and after a `LOST`. One frame holds up to 10 seconds at 25 Hz, and that is what a power cut can cost.

## Memory chip

```c
static at25sl_t chip = {.bus = {spi, sleep_ms, &cs_memory}};
static store_t minutes = {.chip = &chip, .first = 0, .blocks = 94, .area = 1};
static store_t raw = {.chip = &chip, .first = 94, .blocks = 418, .area = 2};

if (at25sl_init(&chip) == 0) {          /* says what is wrong. store_open() only says that it failed */
    store_open(&minutes, random());
    store_open(&raw, random());         /* finds the end of the data */
}
size_t n = record_light_packed(frame, sizeof frame, seq, time_us, &held);
if (store_append(&raw, frame, n)) { /* not saved: keep the frame and try again. If it stays, write a gap */ }
```

- `store_append()` takes a few milliseconds, but up to about a second when it erases a block. **Give it a thread of its own**, with a lower priority than the light.
- It is not safe to call `store_append()` and `send_next()` at the same time. Take one lock for the whole chip.
- Write minutes once an hour, and before the ring switches off. What is not written is lost in a power cut.
- `store_wipe()` erases an area: 40 seconds for the minutes and 3 minutes for raw data, twice that on a slow chip. Do it before a ring changes hands.

## Sending

```c
static send_t tx;
send_area_t areas[2] = {{&minutes, false}, {&raw, true}};      /* raw data only on the charger */
send_init(&tx, areas, 2);

/* a message from the phone */
send_request(&tx, bytes, len, encrypted_and_known);
/* whenever the radio has room */
if ((n = send_next(&tx, out, sizeof out, charging, now_us))) { /* notify the phone with n bytes. Keep them until the radio took them */ }
/* connection gone */
send_reset(&tx);
```

`encrypted_and_known` must come from your Bluetooth stack: pair with confirmation, for example only while the ring is on its charger. Health data leaves the ring here. Messages: [record format](record-format.md#messages-between-ring-and-phone).

## Working memory

Each structure holds its own buffers, so do not put them on a small stack. `make arm` prints code size. One minute of light at 50 Hz as `float` takes 12 KB. `pulse_read()` needs about 2.5 KB of stack.
