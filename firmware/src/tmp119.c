#include "tmp119.h"
#include <string.h>

enum { RESULT = 0x00, CONFIG = 0x01, DEVICE_ID = 0x0F };
enum { READY = 0x2000, EEPROM_BUSY = 0x1000, MODE = 0x0C00, ASLEEP = 0x0400, ONE_SHOT = 0x0C00, AVERAGE_8 = 0x0020, SOFT_RESET = 0x0002,
       KEPT = 0x0C60 }; /* mode and averages: the bits we set and can check */
enum { NO_RESULT = -32768 };
#define TRY(x)             \
    do {                   \
        int e_ = (x);      \
        if (e_) return e_; \
    } while (0)

static int get(tmp119_t *d, uint8_t reg, uint16_t *v) {
    uint8_t b[2];
    if (d->bus.xfer(d->bus.ctx, d->addr, &reg, 1, b, 2))
        return TMP119_BUS;
    *v = (uint16_t)(b[0] << 8 | b[1]);
    return TMP119_OK;
}
static int put(tmp119_t *d, uint8_t reg, uint16_t v) {
    uint8_t b[3] = {reg, (uint8_t)(v >> 8), (uint8_t)v};
    return d->bus.xfer(d->bus.ctx, d->addr, b, 3, NULL, 0) ? TMP119_BUS : TMP119_OK;
}

int tmp119_init(tmp119_t *d) {
    uint16_t v;
    d->busy = false;
    TRY(get(d, DEVICE_ID, &v));
    if ((v & 0x0FFF) != 0x117) /* the datasheet names both 0117h and 2117h: the top four bits are a revision */
        return TMP119_WRONG_CHIP;
    TRY(put(d, CONFIG, SOFT_RESET));
    d->bus.sleep_ms(d->bus.ctx, 3);
    TRY(put(d, CONFIG, ASLEEP | AVERAGE_8));
    TRY(get(d, CONFIG, &v));
    return (v & KEPT) == (ASLEEP | AVERAGE_8) ? TMP119_OK : TMP119_BUS;
}
int tmp119_begin(tmp119_t *d) {
    d->busy = false;
    TRY(put(d, CONFIG, ONE_SHOT | AVERAGE_8));
    d->busy = true;
    return TMP119_OK;
}
int tmp119_read(tmp119_t *d, int16_t *centi) {
    uint16_t v;
    if (!d->busy)
        return TMP119_NONE;
    if (get(d, CONFIG, &v)) {
        d->busy = false; /* the chip may have dropped its ready mark */
        return TMP119_BUS;
    }
    if (!(v & MODE) || (v & (KEPT & ~MODE)) != AVERAGE_8) { /* measuring without end: it lost power and forgot the order */
        d->busy = false;
        return TMP119_BUS;
    }
    if (!(v & READY))
        return TMP119_NONE;
    d->busy = false;
    TRY(get(d, RESULT, &v));
    int raw = (int16_t)v;
    if (raw == NO_RESULT)
        return TMP119_BUS;
    int c = raw * 100; /* one step is 1/128 degree */
    *centi = (int16_t)((c + (c < 0 ? -64 : 64)) / 128);
    return TMP119_OK;
}
