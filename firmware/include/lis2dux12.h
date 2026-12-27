/* LIS2DUX12 accelerometer through its FIFO. Plain C, no OS calls, no allocation.
 * Written from the public datasheet DS14071 rev 9. Never run on a real chip.
 * It draws 6.5 uA at 50 Hz where a chip with a gyroscope needs more than twice that, which is why the ring uses it. */
#pragma once
#include "spi_bus.h"
#include <stdbool.h>

#define LIS2DUX12_QUEUE 128 /* samples held between poll and take. Power of two */

enum {
    LIS2DUX12_OK = 0,
    LIS2DUX12_NONE = -1,       /* no sample waiting */
    LIS2DUX12_BUS = -2,        /* SPI failed, or a register did not keep its value */
    LIS2DUX12_WRONG_CHIP = -3, /* also when it does not wake up */
    LIS2DUX12_BAD_PLAN = -4,
    LIS2DUX12_LOST = -5        /* samples were lost. Recording has started again at sample 0: treat it as a gap */
};
typedef enum { LIS2DUX12_25HZ_ULTRALOW = 3, LIS2DUX12_25HZ = 6, LIS2DUX12_50HZ = 7, LIS2DUX12_100HZ = 8 } lis2dux12_rate_t;
typedef enum { LIS2DUX12_2G = 0, LIS2DUX12_4G = 1, LIS2DUX12_8G = 2, LIS2DUX12_16G = 3 } lis2dux12_range_t;

typedef struct {
    uint32_t n;     /* sample number since the last start */
    int16_t xyz[3]; /* raw. Multiply by lis2dux12_mg() */
} lis2dux12_sample_t;

typedef struct {
    spi_bus_t bus; /* byte 0 = register, with 0x80 added for a read */
    lis2dux12_rate_t rate;
    lis2dux12_range_t range;
    bool running;
    int16_t v[LIS2DUX12_QUEUE][3];
    uint32_t head, tail; /* samples written, taken */
    uint32_t gaps;       /* times that samples were lost */
    uint32_t resets;     /* times that the chip had lost its settings */
} lis2dux12_t;

/* Fill in d->bus first. Wakes the chip from deep power-down, which takes 25 ms, and leaves it configured but not measuring */
int lis2dux12_init(lis2dux12_t *d);
int lis2dux12_start(lis2dux12_t *d, lis2dux12_rate_t rate, lis2dux12_range_t range);
int lis2dux12_stop(lis2dux12_t *d);
/* 12 nA, all settings lost. For a ring on the shelf. lis2dux12_init() brings it back */
int lis2dux12_off(lis2dux12_t *d);
/* Call on the INT1 interrupt, or at least every lis2dux12_poll_ms() */
int lis2dux12_poll(lis2dux12_t *d);
int lis2dux12_poll_ms(const lis2dux12_t *d);
int lis2dux12_take(lis2dux12_t *d, lis2dux12_sample_t *s);
/* The sample that the next interrupt will announce. Read it before poll and pair it with the time of the interrupt */
uint32_t lis2dux12_irq_sample(const lis2dux12_t *d);
float lis2dux12_mg(lis2dux12_range_t range); /* thousandths of g per step */
float lis2dux12_hz(lis2dux12_rate_t rate);
