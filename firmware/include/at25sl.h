/* AT25SL2561C, 32 MB of flash memory. Every write is read back, and the chip sleeps deeply between two jobs.
 * Written from the public datasheet R10DS0427EU0200 Rev.02.00. Never run on a real chip. */
#pragma once
#include "spi_bus.h"
#include <stdbool.h>

enum {
    AT25SL_OK = 0,
    AT25SL_BUS = -1,        /* SPI failed, or the chip does not finish */
    AT25SL_WRONG_CHIP = -2,
    AT25SL_LOCKED = -3,     /* a write protection is switched on. It stays without power: only a tool can take it off */
    AT25SL_BAD_WRITE = -4,  /* the chip now holds something else than it was given */
    AT25SL_BAD_ARG = -5
};
#define AT25SL_BYTES 0x2000000u
#define AT25SL_BLOCK 65536u /* the smallest part that this driver erases */
#define AT25SL_PAGE 256u

typedef struct {
    spi_bus_t bus;
    bool awake, unsure; /* unsure: something failed, so a job may still be running */
    uint8_t tx[AT25SL_PAGE + 5], rx[AT25SL_PAGE + 5];
} at25sl_t;

/* Fill in d->bus first. Waits for a job that was running when the processor restarted. Leaves the chip asleep */
int at25sl_init(at25sl_t *d);
/* These wake the chip by themselves. Call at25sl_sleep() after the last one: 0.6 uA instead of 11 */
int at25sl_read(at25sl_t *d, uint32_t addr, uint8_t *out, size_t n);
/* Into erased memory only. Waits up to 8 ms for each page */
int at25sl_write(at25sl_t *d, uint32_t addr, const uint8_t *data, size_t n);
/* The block that begins at addr. Typically 0.4 s, at most 0.8 s. The bus is free while this waits in sleep_ms() */
int at25sl_erase(at25sl_t *d, uint32_t addr);
int at25sl_sleep(at25sl_t *d);
