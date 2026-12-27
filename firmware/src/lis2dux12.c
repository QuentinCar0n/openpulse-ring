#include "lis2dux12.h"
#include <string.h>

enum { WHO_AM_I = 0x0F, CTRL1 = 0x10, CTRL2 = 0x11, CTRL3 = 0x12, CTRL4 = 0x13, CTRL5 = 0x14, FIFO_CTRL = 0x15, FIFO_WTM = 0x16,
       FIFO_STATUS1 = 0x26, SLEEP = 0x3D, EN_DEVICE_CONFIG = 0x3E, FIFO_TAG = 0x40 };
enum { READ = 0x80, ID = 0x47, SW_RESET = 0x20, IF_ADD_INC = 0x10, INT1_FIFO_TH = 0x20, BDU_FIFO_EN = 0x28, XL_ONLY = 0x80,
       CONTINUOUS = 6, OVERRUN = 0x40, TAG_ACCEL = 0x02, WORD = 7, BURST = 8, WAKE_MS = 25 };
/* The FIFO holds 128 samples. At 50 Hz the processor wakes every 0.64 s and may be about 1.9 s late */
enum { MARK = 32 };
#define TRY(x)             \
    do {                   \
        int e_ = (x);      \
        if (e_) return e_; \
    } while (0)

static int get(lis2dux12_t *d, uint8_t reg, uint8_t *v, size_t n) { /* n <= BURST words */
    uint8_t tx[1 + BURST * WORD] = {(uint8_t)(reg | READ)}, rx[1 + BURST * WORD] = {0};
    if (d->bus.xfer(d->bus.ctx, tx, rx, n + 1))
        return LIS2DUX12_BUS;
    memcpy(v, rx + 1, n);
    return LIS2DUX12_OK;
}
static int put(lis2dux12_t *d, uint8_t reg, uint8_t v) {
    uint8_t tx[2] = {reg, v}, rx[2];
    return d->bus.xfer(d->bus.ctx, tx, rx, 2) ? LIS2DUX12_BUS : LIS2DUX12_OK;
}
static int set(lis2dux12_t *d, uint8_t reg, uint8_t v) { /* write and look */
    uint8_t got;
    TRY(put(d, reg, v));
    TRY(get(d, reg, &got, 1));
    return got == v ? LIS2DUX12_OK : LIS2DUX12_BUS;
}

float lis2dux12_mg(lis2dux12_range_t range) { return 0.061f * (float)(1 << range); }
float lis2dux12_hz(lis2dux12_rate_t rate) { return rate == LIS2DUX12_100HZ ? 100 : rate == LIS2DUX12_50HZ ? 50 : 25; }
int lis2dux12_poll_ms(const lis2dux12_t *d) { return (int)(MARK * 1000 / lis2dux12_hz(d->rate)); }
uint32_t lis2dux12_irq_sample(const lis2dux12_t *d) { return d->head + MARK - 1; }

/* After power-up the chip is in deep power-down and answers nothing. Doing this to a chip that is awake changes nothing. */
static int wake(lis2dux12_t *d) {
    uint8_t v;
    TRY(put(d, EN_DEVICE_CONFIG, 1));
    d->bus.sleep_ms(d->bus.ctx, WAKE_MS);
    TRY(get(d, WHO_AM_I, &v, 1));
    return v == ID ? LIS2DUX12_OK : LIS2DUX12_WRONG_CHIP;
}
int lis2dux12_init(lis2dux12_t *d) {
    spi_bus_t bus = d->bus;
    uint8_t v;
    memset(d, 0, sizeof *d);
    d->bus = bus;
    d->rate = LIS2DUX12_50HZ;
    TRY(wake(d));
    TRY(put(d, CTRL1, SW_RESET | IF_ADD_INC));
    for (int i = 0;; i++) { /* the chip clears the bit when it is done */
        d->bus.sleep_ms(d->bus.ctx, 1);
        TRY(get(d, CTRL1, &v, 1));
        if (!(v & SW_RESET))
            break;
        if (i == 50)
            return LIS2DUX12_BUS;
    }
    return set(d, CTRL1, IF_ADD_INC);
}
static uint8_t ctrl5(const lis2dux12_t *d) { /* bandwidth: 12.5 Hz, or a quarter of the rate. Ultralow-power has no choice */
    return (uint8_t)(d->rate << 4 | (d->rate == LIS2DUX12_25HZ_ULTRALOW ? 0 : 1 << 2) | d->range);
}
static int setup(lis2dux12_t *d) {
    TRY(set(d, CTRL5, 0));
    TRY(set(d, CTRL1, IF_ADD_INC));
    TRY(set(d, CTRL3, 0)); /* low-power mode: may only change while it does not measure */
    TRY(set(d, CTRL4, BDU_FIFO_EN)); /* has to come before the FIFO mode */
    TRY(set(d, FIFO_CTRL, 0)); /* bypass: empties the FIFO */
    TRY(set(d, FIFO_WTM, XL_ONLY | MARK));
    TRY(set(d, CTRL2, INT1_FIFO_TH));
    TRY(set(d, FIFO_CTRL, CONTINUOUS));
    d->head = d->tail = 0;
    return set(d, CTRL5, ctrl5(d)); /* last: from here on samples arrive */
}
int lis2dux12_stop(lis2dux12_t *d) {
    d->running = false;
    int a = set(d, CTRL5, 0), b = set(d, FIFO_CTRL, 0);
    return a ? a : b;
}
int lis2dux12_off(lis2dux12_t *d) {
    d->running = false;
    return put(d, SLEEP, 1);
}
int lis2dux12_start(lis2dux12_t *d, lis2dux12_rate_t rate, lis2dux12_range_t range) {
    TRY(lis2dux12_stop(d));
    if ((rate != LIS2DUX12_25HZ_ULTRALOW && (rate < LIS2DUX12_25HZ || rate > LIS2DUX12_100HZ)) || (unsigned)range > LIS2DUX12_16G)
        return LIS2DUX12_BAD_PLAN;
    d->rate = rate;
    d->range = range;
    int e = setup(d);
    if (e) {
        lis2dux12_stop(d);
        return e;
    }
    d->running = true;
    return LIS2DUX12_OK;
}
static int again(lis2dux12_t *d, bool asleep) {
    d->gaps++;
    int e = asleep && wake(d) ? LIS2DUX12_BUS : setup(d);
    if (e) {
        lis2dux12_stop(d);
        return e;
    }
    return LIS2DUX12_LOST;
}
int lis2dux12_poll(lis2dux12_t *d) {
    if (!d->running)
        return LIS2DUX12_NONE;
    uint8_t on, st[2], b[BURST * WORD];
    TRY(get(d, CTRL5, &on, 1));
    if (on != ctrl5(d)) { /* it lost power and sleeps deeply, or the data line is dead */
        d->resets++;
        return again(d, true);
    }
    TRY(get(d, FIFO_STATUS1, st, 2));
    if (st[0] & OVERRUN)
        return again(d, false);
    for (int left = st[1]; left > 0;) {
        int now = left < BURST ? left : BURST;
        if (get(d, FIFO_TAG, b, (size_t)(now * WORD))) /* the chip returns to the tag by itself after each word */
            return again(d, false) == LIS2DUX12_LOST ? LIS2DUX12_LOST : LIS2DUX12_BUS; /* unknown if the words left the chip */
        for (const uint8_t *p = b; p < b + now * WORD; p += WORD) {
            if (p[0] >> 3 != TAG_ACCEL || d->head - d->tail == LIS2DUX12_QUEUE)
                return again(d, false); /* not what was asked for, or nobody took the samples */
            int16_t *v = d->v[d->head++ % LIS2DUX12_QUEUE];
            for (int a = 0; a < 3; a++)
                v[a] = (int16_t)(uint16_t)(p[1 + 2 * a] | p[2 + 2 * a] << 8);
        }
        left -= now;
    }
    return LIS2DUX12_OK;
}
int lis2dux12_take(lis2dux12_t *d, lis2dux12_sample_t *s) {
    if (!d->running || d->head == d->tail)
        return LIS2DUX12_NONE;
    s->n = d->tail;
    memcpy(s->xyz, d->v[d->tail++ % LIS2DUX12_QUEUE], sizeof s->xyz);
    return LIS2DUX12_OK;
}
