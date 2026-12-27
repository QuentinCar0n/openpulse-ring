/* A stand-in for the LIS2DUX12 at register level, written from the datasheet. It proves the driver's logic, not the chip. */
#pragma once
#include "lis2dux12.h"
#include <math.h>
#include <string.h>
static struct {
    uint8_t r[128];
    uint8_t fifo[128][7];
    int rd, n;
    bool over, deep;                /* deep: asleep, answers nothing */
    double t, next, irq_t, awake_at; /* seconds */
    double fast;                    /* error of the chip's clock, 0.01 = 1 % fast */
    void (*g)(double t, double g[3]);
    int id, stuck_reg, fail_in, wrong_frames, late, foreign; /* foreign: words of another kind to slip in */
    bool dead, never_ready;
    uint8_t dead_as;
} m;
static void msim_clear(void) {
    memset(m.r, 0, sizeof m.r);
    m.r[0x0F] = (uint8_t)m.id, m.r[0x10] = 0x10;
    m.n = m.rd = 0, m.over = false;
}
static void msim_power(void) { msim_clear(), m.deep = true, m.awake_at = 0; }
static double msim_hz(void) {
    static const double hz[16] = {0, 1.6, 3, 25, 6, 12.5, 25, 50, 100, 200, 400, 800};
    return m.deep ? 0 : hz[m.r[0x14] >> 4] * (1 + m.fast);
}
static void msim_run(double sec) {
    double end = m.t + sec;
    while (msim_hz() > 0 && m.next <= end) {
        m.t = m.next;
        m.next += 1 / msim_hz();
        if ((m.r[0x15] & 7) != 6)
            continue;
        double g[3];
        m.g(m.t, g);
        if (m.n == 128)
            m.rd = (m.rd + 1) % 128, m.n--, m.over = true;
        uint8_t *b = m.fifo[(m.rd + m.n++) % 128];
        b[0] = (uint8_t)((m.foreign || !(m.r[0x16] & 0x80) ? 3 : 2) << 3);
        m.foreign -= m.foreign > 0;
        for (int a = 0; a < 3; a++) {
            double v = g[a] * 1000 / (0.061 * (1 << (m.r[0x14] & 3)));
            int16_t s = v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)lround(v);
            b[1 + 2 * a] = (uint8_t)s, b[2 + 2 * a] = (uint8_t)((uint16_t)s >> 8);
        }
        if (m.n == (m.r[0x16] & 127) && m.r[0x11] & 0x20)
            m.irq_t = m.t;
    }
    m.t = end;
}
static int msim_xfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t n) {
    (void)ctx;
    if (m.fail_in && !--m.fail_in)
        return -1;
    if (m.dead) {
        memset(rx, m.dead_as, n);
        return 0;
    }
    int a = tx[0] & 0x7F;
    bool read = tx[0] & 0x80;
    memset(rx, 0, n);
    if (m.awake_at > 0 && m.t >= m.awake_at)
        m.deep = false, m.awake_at = 0;
    if (m.deep) {
        if (!read && a == 0x3E && tx[1] & 1)
            m.awake_at = m.t + 0.0249;
        else
            m.wrong_frames += m.awake_at > 0; /* nobody may talk while it wakes up */
        return 0;
    }
    if (!read) {
        m.wrong_frames += n != 2;
        if (a == m.stuck_reg || a == 0x3E)
            return 0;
        if (a == 0x3D && tx[1] & 1) {
            msim_power();
            return 0;
        }
        if (a == 0x10 && tx[1] & 0x20) {
            msim_clear();
            m.r[0x10] |= m.never_ready ? 0x20 : 0;
            return 0;
        }
        m.late += msim_hz() > 0 && a != 0x14 && a != 0x15; /* settings must not change while it measures */
        if (a == 0x15 && tx[1] & 7 && !(m.r[0x13] & 8))
            return 0; /* the FIFO has to be enabled first */
        bool was = msim_hz() > 0;
        m.r[a] = tx[1];
        if (a == 0x14 && !was && msim_hz() > 0)
            m.next = m.t + 1 / msim_hz();
        if (a == 0x15 && !(tx[1] & 7))
            m.n = m.rd = 0, m.over = false;
        return 0;
    }
    if (a == 0x40) {
        m.wrong_frames += (n - 1) % 7 != 0;
        for (size_t k = 1; k + 6 < n; k += 7)
            if (m.n)
                memcpy(rx + k, m.fifo[m.rd], 7), m.rd = (m.rd + 1) % 128, m.n--;
        return 0;
    }
    m.r[0x26] = (uint8_t)((m.over ? 0x40 : 0) | (m.n >= (m.r[0x16] & 127) ? 0x80 : 0)), m.r[0x27] = (uint8_t)m.n;
    for (size_t k = 1; k < n; k++)
        rx[k] = m.r[(a + (int)k - 1) & 127];
    return 0;
}
static void msim_sleep(void *ctx, int ms) {
    (void)ctx;
    msim_run(ms * 1e-3);
}
