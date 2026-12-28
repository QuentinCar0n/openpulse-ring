/* Two stand-ins for the MAX86141 at register level, written from the datasheet. They prove the driver's logic, not the chip:
 * a misreading shared by both would not show. */
#pragma once
#include "max86141.h"
#include "rnd.h"
#include <math.h>
#include <string.h>
typedef struct {
    uint8_t r[256];
    uint8_t fifo[128][3];
    int rd, n, ovf;
    double next;
} sim_chip_t;
typedef struct {
    sim_chip_t c[2];
    double t;                       /* seconds */
    int id, stuck_reg;              /* part ID. Register that does not keep its value, or -1 */
    int fail_in;                    /* the SPI transfer that fails, counted down. 0 = none */
    bool swap_ok, miss_trigger;     /* the second chip misses the next trigger */
    double gain[2][3][2][2];        /* nA per mA: [chip that lights][LED][chip that looks][input] */
    double (*blood)(double t);      /* 0 to 1 */
    double pulse;                   /* share of the light that the blood takes away */
    double depth[3];                /* the same for one LED only, as a factor. 0 = 1 */
    bool noisy;                     /* the noise of the chip, a fit to its published curve: within 13 % from 0.03 to 10 uA */
    double ambient;                 /* nA. Only an exposure without cancelling sees it */
    /* what was seen */
    double spi_s;                   /* time that one transfer takes: rounds go on meanwhile */
    double irq_t;                   /* when the master last pulled its interrupt */
    uint8_t dead;                   /* 0 = fine, else the data line is stuck and every byte reads as dead_as */
    uint8_t dead_as;
    bool master_first;
    int both, over, wrong_frames, late, dark_flash;
    double max_ma, lit[2][3];
    double cap[3];
    long rounds;
} sim_t;
static sim_t w;
static void sim_power(int i) {
    sim_chip_t *c = &w.c[i];
    memset(c, 0, sizeof *c);
    c->next = w.t;
    c->r[0x09] = 0x3F, c->r[0x11] = 0x03, c->r[0x12] = 0x88, c->r[0x13] = 0x40, c->r[0xFF] = (uint8_t)w.id;
}
static bool sim_on(const sim_chip_t *c) { return !(c->r[0x0D] & 2); }
static double sim_hz(const sim_chip_t *c) {
    switch (c->r[0x12] >> 3) {
    case 0: return 24.995;
    case 1: return 50.027;
    case 3: return 99.902;
    default: return 1024;
    }
}
static int sim_seq(const sim_chip_t *c, int s) { return s & 1 ? c->r[0x20 + s / 2] >> 4 : c->r[0x20 + s / 2] & 15; }
static void sim_push(sim_chip_t *c, int tag, uint32_t v) {
    if (c->n == 128) {
        c->ovf += c->ovf < 127;
        return;
    }
    uint8_t *b = c->fifo[(c->rd + c->n++) % 128];
    b[0] = (uint8_t)(tag << 3 | v >> 16), b[1] = (uint8_t)(v >> 8), b[2] = (uint8_t)v;
}
static double sim_led(const sim_chip_t *c, int s, int *led) { /* mA in this slot */
    int q = sim_seq(c, s);
    *led = 0;
    if (q >= 1 && q <= 3) {
        *led = q;
        return c->r[0x22 + q] * 31.0 * (1 + (c->r[0x2A] >> 2 * (q - 1) & 3)) / 255;
    }
    if (q == 10) { /* "LED4" flashes the first driver with its own current */
        double ma = c->r[0x26] * 31.0 * (1 + (c->r[0x2B] & 3)) / 255;
        *led = ma > 0 ? 1 : 0;
        w.dark_flash += ma > 0;
        return ma;
    }
    return 0;
}
static double sim_noise(int flash, double na) { /* nA, root mean square */
    static const double rest[] = {.32, .19, .125, .084}, more[] = {.25, .147, .103, .077};
    double t = 0;
    for (int i = 0; i < 12; i++) t += (double)rnd() / RND_MAX;
    return (t - 6) * sqrt(rest[flash] * rest[flash] + more[flash] * more[flash] * pow(na / 1000, 1.6));
}
static void sim_round(void) {
    sim_chip_t *a = &w.c[0], *b = &w.c[1];
    bool two = sim_on(b) && (b->r[0x10] & 15) == 6 && ((a->r[0x10] & 15) == 7 || (a->r[0x10] & 15) == 8) && !w.miss_trigger;
    w.miss_trigger = false;
    double blood = w.pulse * w.blood(w.t), shade[3];
    for (int l = 0; l < 3; l++)
        shade[l] = 1 - blood * (w.depth[l] > 0 ? w.depth[l] : 1);
    for (int s = 0; s < 6 && sim_seq(a, s); s++) {
        int l[2] = {0, 0};
        double ma[2] = {sim_led(a, s, &l[0]), two ? sim_led(b, s, &l[1]) : 0};
        w.both += ma[0] > 0 && ma[1] > 0;
        for (int i = 0; i < 2; i++)
            if (l[i]) {
                w.lit[i][l[i] - 1] += ma[i];
                w.max_ma = ma[i] > w.max_ma ? ma[i] : w.max_ma;
                w.over += ma[i] > w.cap[l[i] - 1] + 1e-9;
            }
        for (int i = 0; i < (two ? 2 : 1); i++) {
            sim_chip_t *c = &w.c[i];
            for (int ch = 0; ch < 2; ch++) {
                double na = sim_seq(c, s) == 9 ? w.ambient : 0;
                for (int k = 0; k < 2; k++)
                    if (l[k])
                        na += ma[k] * w.gain[k][l[k] - 1][i][ch] * shade[l[k] - 1];
                na += w.noisy ? sim_noise(c->r[0x11] & 3, na) : 0;
                na = na < 0 ? 0 : na;
                double full = 4096 << (c->r[0x11] >> (ch ? 4 : 2) & 3);
                double v = na / full * 524288;
                sim_push(c, 1 + s + 6 * ch, v > 0x7FFFF ? 0x7FFFF : (uint32_t)v);
            }
        }
    }
    if (a->n == 128 - (a->r[0x09] & 127))
        w.irq_t = w.t;
    w.rounds++;
}
static void sim_run(double sec) {
    double end = w.t + sec;
    while (sim_on(&w.c[0]) && w.c[0].next <= end) {
        w.t = w.c[0].next;
        sim_round();
        w.c[0].next += 1 / sim_hz(&w.c[0]);
    }
    w.t = end;
}
static int sim_xfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t n) {
    sim_chip_t *c = &w.c[(size_t)ctx];
    sim_run(w.spi_s);
    if (w.fail_in && !--w.fail_in)
        return -1;
    if (w.dead) {
        memset(rx, w.dead_as, n);
        return 0;
    }
    if (n < 3 || (tx[1] != 0 && tx[1] != 0x80)) {
        w.wrong_frames++;
        return 0;
    }
    uint8_t a = tx[0];
    if (tx[1]) { /* read */
        if (a == 0x08) {
            w.wrong_frames += (n - 2) % 3 != 0;
            for (size_t k = 2; k + 2 < n; k += 3) {
                static const uint8_t none[3] = {0x1E << 3, 0, 0};
                memcpy(rx + k, c->n ? c->fifo[c->rd] : none, 3);
                if (c->n)
                    c->rd = (c->rd + 1) % 128, c->n--;
                c->ovf = 0;
            }
            return 0;
        }
        w.wrong_frames += n != 3;
        rx[2] = a == 0x06 ? (uint8_t)c->ovf : a == 0x07 ? (uint8_t)c->n : c->r[a];
        if (a == 0)
            c->r[0] = 0;
        return 0;
    }
    w.wrong_frames += n != 3;
    uint8_t v = tx[2];
    if (a == w.stuck_reg)
        return 0;
    bool was = sim_on(c), power = a == 0x0D || (a >= 0x23 && a <= 0x28);
    if (was && !power && a != 0x0A)
        w.late++; /* settings must not change while it records */
    if (a == 0x0D && v & 1) {
        sim_power((int)(size_t)ctx);
        return 0;
    }
    if (a == 0x0A && v & 0x10)
        c->n = c->rd = c->ovf = 0, v &= 0xEF;
    c->r[a] = v;
    if (a == 0x0D && !was && sim_on(c) && c == &w.c[0] && (c->r[0x10] & 15) >= 7 && !sim_on(&w.c[1]))
        w.master_first = true;
    if (a == 0x0D && !was && sim_on(c))
        c->next = w.t + 1 / sim_hz(c);
    return 0;
}
static void sim_sleep(void *ctx, int ms) {
    (void)ctx;
    sim_run(ms * 1e-3);
}
