/* A stand-in for the AT25SL2561C at command level, written from the datasheet. It proves the driver's logic, not the chip. */
#pragma once
#include "at25sl.h"
#include "rnd.h"
#include <stdlib.h>
#include <string.h>
static struct {
    uint8_t *cell;               /* the whole memory */
    double t, busy_until, awake_at;
    double page_s, erase_s;
    bool asleep, enabled, gone, stuck; /* gone: nobody drives the line. stuck: never ready */
    uint8_t sr1, sr2, sr3, id[3], line; /* line: what the processor reads when nobody drives it */
    int fail_in, cut_in;         /* the transfer that fails; the transfer in which the supply goes away */
    bool dead;                   /* no supply */
    long wrong, xfers, programs, erases; /* wrong: orders that the datasheet does not allow at this moment */
    int bad_block;               /* this block forgets a bit of everything. -1: none */
    int dead_block;              /* this block keeps what it holds, whatever one writes or erases. -1: none */
    bool deaf;                   /* the chip does not understand an erase */
} nor;
static void nsim_new(void) {
    uint8_t *c = nor.cell ? nor.cell : malloc(AT25SL_BYTES);
    memset(&nor, 0, sizeof nor);
    nor.cell = c, nor.id[0] = 0x1F, nor.id[1] = 0x6A, nor.id[2] = 0x01, nor.page_s = 0.0005, nor.erase_s = 0.4, nor.bad_block = nor.dead_block = -1, nor.line = 0xFF;
    memset(c, 0xFF, AT25SL_BYTES);
}
static inline void nsim_power(void) { nor.dead = nor.asleep = nor.enabled = false, nor.busy_until = nor.awake_at = 0, nor.cut_in = 0; }
static bool nsim_busy(void) { return nor.stuck || nor.t < nor.busy_until; }
static void nsim_order(const uint8_t *tx, uint8_t *rx, size_t len, bool cut) {
    uint8_t c = tx[0];
    if (nor.asleep) {
        if (c == 0xAB) nor.asleep = false, nor.awake_at = nor.t + 20e-6;
        else nor.wrong++;
        return;
    }
    if (nor.t - 1e-6 * (double)len < nor.awake_at) { nor.wrong++; return; }
    if (nsim_busy() && c != 0x05) { nor.wrong += c != 0xAB; return; }
    uint32_t a = len >= 5 ? (uint32_t)tx[1] << 24 | (uint32_t)tx[2] << 16 | (uint32_t)tx[3] << 8 | tx[4] : 0;
    switch (c) {
    case 0xAB: break;
    case 0xB9: nor.asleep = true; break;
    case 0x06: nor.enabled = true; break;
    case 0x05: for (size_t i = 1; i < len; i++) rx[i] = (uint8_t)(nor.sr1 | (nor.enabled ? 2 : 0) | (nsim_busy() ? 1 : 0)); break;
    case 0x35: for (size_t i = 1; i < len; i++) rx[i] = nor.sr2; break;
    case 0x15: for (size_t i = 1; i < len; i++) rx[i] = nor.sr3; break;
    case 0x9F: for (size_t i = 1; i < len; i++) rx[i] = nor.id[(i - 1) % 3]; break;
    case 0x13:
        for (size_t i = 5; i < len; i++) rx[i] = nor.cell[(a + i - 5) % AT25SL_BYTES];
        break;
    case 0x12: {
        if (!nor.enabled || len < 6 || a >= AT25SL_BYTES) { nor.wrong++; break; }
        size_t count = len - 5;
        nor.wrong += count > 256;
        if (cut) count = (size_t)rnd() % (count + 1);
        for (size_t i = 0; i < count; i++) {
            if ((int)(a / AT25SL_BLOCK) == nor.dead_block) break;
            uint8_t *p = &nor.cell[(a & ~255u) | ((a + i) & 255)];
            *p &= (uint8_t)(cut && i + 1 == count ? tx[5 + i] | rnd() : tx[5 + i]); /* the last byte before a cut is half written */
            if ((int)(a / AT25SL_BLOCK) == nor.bad_block) *p &= 0xFE;
        }
        nor.enabled = false, nor.programs++, nor.busy_until = nor.t + nor.page_s;
        break;
    }
    case 0xDC: {
        if (!nor.enabled || len != 5 || a >= AT25SL_BYTES) { nor.wrong++; break; }
        uint8_t *p = &nor.cell[a / AT25SL_BLOCK * AT25SL_BLOCK];
        size_t from = cut ? (size_t)rnd() % AT25SL_BLOCK : 0; /* a cut leaves the beginning of the block as it was, or half erased */
        if (nor.deaf) break;
        if ((int)(a / AT25SL_BLOCK) != nor.dead_block) memset(p + from, 0xFF, AT25SL_BLOCK - from);
        if (cut && rnd() % 2) for (size_t i = 0; i < from; i++) p[i] |= (uint8_t)rnd();
        nor.enabled = false, nor.erases++, nor.busy_until = nor.t + nor.erase_s;
        break;
    }
    default: nor.wrong++;
    }
}
static int nsim_xfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len) {
    (void)ctx;
    nor.xfers++;
    if (nor.fail_in && !--nor.fail_in)
        return -1;
    bool cut = nor.cut_in && !--nor.cut_in;
    memset(rx, nor.line, len);
    nor.t += 1e-6 * (double)len; /* 8 MHz */
    if (nor.gone || nor.dead)
        return 0;
    nsim_order(tx, rx, len, cut);
    if (cut) nor.dead = true, memset(rx, nor.line, len);
    return 0;
}
static void nsim_sleep(void *ctx, int ms) { (void)ctx, nor.t += ms * 1e-3; }
