/* The one thing the I2C drivers need from the board */
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef struct {
    /* Writes tx, then reads rx after a repeated start when rx_n is not 0. addr is 7 bits. 0 = every byte was acknowledged */
    int (*xfer)(void *ctx, uint8_t addr, const uint8_t *tx, size_t tx_n, uint8_t *rx, size_t rx_n);
    void (*sleep_ms)(void *ctx, int ms);
    void *ctx;
} i2c_bus_t;
