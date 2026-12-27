/* TMP119 skin temperature, one measurement at a time and asleep in between. Also drives the TMP117, which has the same registers.
 * Written from the public datasheet SNIS236. Never run on a real chip. */
#pragma once
#include "i2c_bus.h"
#include <stdbool.h>

enum {
    TMP119_OK = 0,
    TMP119_NONE = -1,       /* not finished, or nothing was started */
    TMP119_BUS = -2,        /* I2C failed, or the chip lost its settings. Call tmp119_begin() again */
    TMP119_WRONG_CHIP = -3
};
enum { TMP119_MS = 140 };   /* 8 averages take 125 ms, and the clock of the chip is not exact */

typedef struct {
    i2c_bus_t bus;
    uint8_t addr;           /* 0x48 to 0x4B, set by the ADD0 pin */
    bool busy;
} tmp119_t;

/* Fill in d->bus and d->addr first. Leaves the chip asleep */
int tmp119_init(tmp119_t *d);
int tmp119_begin(tmp119_t *d);
/* Call at least TMP119_MS after begin. Hundredths of a degree Celsius */
int tmp119_read(tmp119_t *d, int16_t *centi);
