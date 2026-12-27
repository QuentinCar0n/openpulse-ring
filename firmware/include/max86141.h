/* MAX86141 optical front end, one chip or two in step. Plain C, no OS calls, no allocation.
 * Written from the public datasheet (Maxim, 89 pages, register map p.55 and up). Never run on a real chip.
 *
 * Two chips, each beside its own light module, see every flash at the same moment. That gives many light paths through the skin,
 * which is what separates the pulse from movement. The first chip is the master: its GPIO1 triggers the second. */
#pragma once
#include "spi_bus.h"
#include <stdbool.h>
#include <stdint.h>

#define MAX86141_SLOTS 6   /* flashes in one round */
#define MAX86141_CH 2      /* photodiode inputs per chip */
#define MAX86141_QUEUE 64  /* rounds held between read and take. Power of two */
#define MAX86141_FULL 0x7FFFF

enum {
    MAX86141_OK = 0,
    MAX86141_NONE = -1,       /* no complete round yet */
    MAX86141_BUS = -2,        /* SPI failed, or a register did not keep its value */
    MAX86141_WRONG_CHIP = -3,
    MAX86141_BAD_PLAN = -4,   /* the plan breaks a limit, or the chip cannot run it that fast */
    MAX86141_LOST = -5        /* samples were lost. Recording has started again at round 0: treat it as a gap */
};

typedef enum { MAX86141_DARK, MAX86141_LED1, MAX86141_LED2, MAX86141_LED3 } max86141_led_t;
typedef enum { MAX86141_25HZ = 0, MAX86141_50HZ = 1, MAX86141_100HZ = 3 } max86141_rate_t;

/* What happens in one round. Slot by slot: which chip lights which LED. */
typedef struct {
    max86141_rate_t rate;
    uint8_t slots;                 /* 1 to 6 */
    struct {
        uint8_t chip;              /* 0 or 1: who lights */
        max86141_led_t led;        /* DARK = nobody, measures what is left without light */
    } slot[MAX86141_SLOTS];
    float start_ma[3];             /* first current of LED1 to LED3 */
    float max_ma[3];               /* never above this. At most 62 */
    uint16_t diode_pf[MAX86141_CH]; /* photodiode capacitance, for the bias setting */
    bool ext_clock;                /* 32.768 kHz from the processor on GPIO2 of the master: light and motion share a clock */
} max86141_plan_t;

/* One round: light[slot][chip][channel], ambient light already taken out by the chip */
typedef struct {
    uint32_t n;                                              /* round number since the last start */
    uint32_t light[MAX86141_SLOTS][2][MAX86141_CH];
    uint8_t pa[2][3];                                        /* LED current codes in use, see max86141_ma() */
    bool settling;                                           /* a current changed around this round: do not use it for beats */
    bool clipped;                                            /* some path was at full scale */
} max86141_round_t;

typedef struct {
    spi_bus_t bus; /* byte 0 = register, byte 1 = 0x80 read or 0 write */
    uint32_t v[MAX86141_QUEUE][MAX86141_SLOTS][MAX86141_CH];
    uint32_t head, tail;           /* complete rounds written, taken */
    uint8_t part;                  /* items of the round being filled */
    uint32_t part_v[MAX86141_SLOTS][MAX86141_CH];
} max86141_chip_t;

typedef struct {
    max86141_chip_t chip[2];
    int chips;                     /* 1 or 2 */
    max86141_plan_t plan;
    bool running;
    uint8_t pa[2][3], next_pa[2][3];
    uint32_t settle_from, settle_to; /* rounds [from, to) are marked */
    bool changing;
    uint32_t gaps;                 /* times that samples were lost */
    uint32_t resets;               /* times that a chip had lost its settings, for example after a dip in the supply */
    uint32_t peak[2][3];           /* brightest value per LED since the last current check */
    uint32_t seen;
} max86141_t;

/* bus for one or two chips. Fill in d->chip[i].bus first. Leaves the chips dark and asleep */
int max86141_init(max86141_t *d, int chips);
int max86141_start(max86141_t *d, const max86141_plan_t *p);
int max86141_stop(max86141_t *d);
/* Call on the interrupt of the master, or at least every max86141_poll_ms(). Reads both chips. */
int max86141_poll(max86141_t *d);
int max86141_poll_ms(const max86141_t *d);
/* The round that the next interrupt of the master will announce. Read it before max86141_poll() and pair it with the time of the
 * interrupt, for clockfit_add(). */
uint32_t max86141_irq_round(const max86141_t *d);
float max86141_hz(max86141_rate_t rate);
/* Next round, oldest first. OK or NONE */
int max86141_take(max86141_t *d, max86141_round_t *r);
/* Call now and then after take(): moves LED currents so that the brightest path stays between 35 and 75 % of full scale.
 * Returns 1 when it changed something. */
int max86141_agc(max86141_t *d);
float max86141_ma(uint8_t pa);
int max86141_read(max86141_chip_t *c, uint8_t reg, uint8_t *v);
int max86141_write(max86141_chip_t *c, uint8_t reg, uint8_t v);
