/* The only thing a driver needs from your board: one SPI transfer and a sleep. */
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef struct {
    /* Pull chip select low, send and receive n bytes, release chip select. SPI mode 0, most significant bit first.
     * Return 0 when done, anything else when the transfer failed. */
    int (*xfer)(void *ctx, const uint8_t *tx, uint8_t *rx, size_t n);
    void (*sleep_ms)(void *ctx, int ms); /* sleep at least this long */
    void *ctx;                           /* handed back to both functions */
} spi_bus_t;
