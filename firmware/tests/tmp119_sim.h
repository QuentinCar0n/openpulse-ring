/* A stand-in for the TMP119 at register level, written from the datasheet. It proves the driver's logic, not the chip. */
#pragma once
#include "tmp119.h"
#include <math.h>
#include <string.h>
static struct {
    uint16_t cfg, result, id;
    double t, ready_at, celsius; /* seconds */
    int fail_in, wrong_frames, conversions;
    bool gone, stuck;            /* no answer. Settings do not stick */
} k9;
static void tsim_power(void) { k9.cfg = 0x0220, k9.result = 0x8000, k9.ready_at = k9.t + 0.125; }
static void tsim_tick(void) {
    if (k9.ready_at > 0 && k9.t >= k9.ready_at) {
        k9.result = (uint16_t)(int16_t)lround(k9.celsius * 128);
        k9.cfg |= 0x2000, k9.conversions++;
        bool once = (k9.cfg & 0x0C00) == 0x0C00;
        if (once) k9.cfg = (uint16_t)((k9.cfg & ~0x0C00) | 0x0400);
        k9.ready_at = once ? 0 : k9.t + 1;
    }
}
static int tsim_xfer(void *ctx, uint8_t addr, const uint8_t *tx, size_t tx_n, uint8_t *rx, size_t rx_n) {
    (void)ctx;
    if (k9.gone || addr != 0x48 || (k9.fail_in && !--k9.fail_in))
        return -1;
    tsim_tick();
    if (rx_n) {
        k9.wrong_frames += tx_n != 1 || rx_n != 2;
        uint16_t v = tx[0] == 0 ? k9.result : tx[0] == 1 ? k9.cfg : tx[0] == 0x0F ? k9.id : 0;
        if (tx[0] <= 1)
            k9.cfg &= (uint16_t)~0x2000; /* reading takes the ready mark away */
        rx[0] = (uint8_t)(v >> 8), rx[1] = (uint8_t)v;
        return 0;
    }
    k9.wrong_frames += tx_n != 3 || tx[0] != 1;
    uint16_t v = (uint16_t)(tx[1] << 8 | tx[2]);
    if (v & 2)
        tsim_power();
    else if (!k9.stuck) {
        k9.cfg = v & 0x0FFC;
        k9.ready_at = (v & 0x0C00) == 0x0C00 ? k9.t + 0.125 : 0;
    }
    return 0;
}
static void tsim_sleep(void *ctx, int ms) { (void)ctx, k9.t += ms * 1e-3; }
