#include "at25sl.h"
#include <string.h>

enum { READ = 0x13, PROGRAM = 0x12, ERASE = 0xDC, /* these three always take an address of four bytes, whatever mode the chip is in */
       STATUS1 = 0x05, STATUS2 = 0x35, STATUS3 = 0x15, WRITE_ENABLE = 0x06, ID = 0x9F, SLEEP = 0xB9, WAKE = 0xAB };
enum { BUSY = 0x01, ENABLED = 0x02, PROTECTED1 = 0x7C, PROTECTED2 = 0x40, PROTECTED3 = 0x04 };
enum { PROGRAM_MS = 8, ERASE_MS = 1000 }; /* the datasheet promises 5.5 and 800 */
#define TRY(x)             \
    do {                   \
        int e_ = (x);      \
        if (e_) return e_; \
    } while (0)

static int failed(at25sl_t *d) {
    d->unsure = true;
    return AT25SL_BUS;
}
static int xfer(at25sl_t *d, size_t n) { return d->bus.xfer(d->bus.ctx, d->tx, d->rx, n) ? failed(d) : AT25SL_OK; }
static int order(at25sl_t *d, uint8_t code) {
    d->tx[0] = code;
    return xfer(d, 1);
}
static int status(at25sl_t *d, uint8_t code, uint8_t *v) {
    d->tx[0] = code, d->tx[1] = 0;
    TRY(xfer(d, 2));
    *v = d->rx[1];
    return AT25SL_OK;
}
static void address(at25sl_t *d, uint8_t code, uint32_t a) {
    d->tx[0] = code;
    for (int i = 0; i < 4; i++)
        d->tx[1 + i] = (uint8_t)(a >> (24 - 8 * i));
}
/* An erase goes on when a transfer fails or the processor restarts, and until its end the chip ignores everything else, also a read */
static int wake(at25sl_t *d) {
    uint8_t v;
    if (d->awake && !d->unsure)
        return AT25SL_OK;
    TRY(order(d, WAKE));
    d->bus.sleep_ms(d->bus.ctx, 1); /* takes 20 us */
    for (int ms = 0; d->unsure; ms += 10) {
        TRY(status(d, STATUS1, &v));
        if (!(v & BUSY))
            d->unsure = false;
        else if (ms >= ERASE_MS)
            return AT25SL_BUS;
        else
            d->bus.sleep_ms(d->bus.ctx, 10);
    }
    d->awake = true;
    return AT25SL_OK;
}
static int ready(at25sl_t *d, int most_ms, int step_ms) {
    uint8_t v;
    for (int ms = 0;; ms += step_ms) {
        TRY(status(d, STATUS1, &v));
        if (!(v & BUSY))
            return v & ENABLED ? failed(d) : AT25SL_OK; /* still enabled: the chip did not take the order */
        if (ms >= most_ms)
            return failed(d);
        d->bus.sleep_ms(d->bus.ctx, step_ms);
    }
}
static int enable(at25sl_t *d) {
    uint8_t v;
    TRY(order(d, WRITE_ENABLE));
    TRY(status(d, STATUS1, &v));
    return (v & (BUSY | ENABLED)) == ENABLED ? AT25SL_OK : failed(d);
}

int at25sl_init(at25sl_t *d) {
    uint8_t a, b, c;
    d->unsure = true; /* after a restart of the processor nobody knows, and waking twice does no harm */
    TRY(wake(d));
    memset(d->tx, 0, 4);
    d->tx[0] = ID;
    TRY(xfer(d, 4));
    if (d->rx[1] != 0x1F || d->rx[2] != 0x6A || d->rx[3] != 0x01)
        return AT25SL_WRONG_CHIP;
    TRY(status(d, STATUS1, &a));
    TRY(status(d, STATUS2, &b));
    TRY(status(d, STATUS3, &c));
    if (a & PROTECTED1 || b & PROTECTED2 || c & PROTECTED3)
        return AT25SL_LOCKED;
    return at25sl_sleep(d);
}
int at25sl_read(at25sl_t *d, uint32_t addr, uint8_t *out, size_t n) {
    if (addr > AT25SL_BYTES || n > AT25SL_BYTES - addr)
        return AT25SL_BAD_ARG;
    TRY(wake(d));
    while (n) {
        size_t now = n < AT25SL_PAGE ? n : AT25SL_PAGE;
        address(d, READ, addr);
        memset(d->tx + 5, 0, now);
        TRY(xfer(d, 5 + now));
        memcpy(out, d->rx + 5, now);
        addr += (uint32_t)now, out += now, n -= now;
    }
    return AT25SL_OK;
}
int at25sl_write(at25sl_t *d, uint32_t addr, const uint8_t *data, size_t n) {
    if (addr > AT25SL_BYTES || n > AT25SL_BYTES - addr)
        return AT25SL_BAD_ARG;
    TRY(wake(d));
    while (n) {
        size_t left = AT25SL_PAGE - addr % AT25SL_PAGE, now = n < left ? n : left; /* past the end of a page the chip would start again at its beginning */
        TRY(enable(d));
        address(d, PROGRAM, addr);
        memcpy(d->tx + 5, data, now);
        TRY(xfer(d, 5 + now));
        TRY(ready(d, PROGRAM_MS, 1));
        address(d, READ, addr);
        memset(d->tx + 5, 0, now);
        TRY(xfer(d, 5 + now));
        if (memcmp(d->rx + 5, data, now))
            return AT25SL_BAD_WRITE;
        addr += (uint32_t)now, data += now, n -= now;
    }
    return AT25SL_OK;
}
int at25sl_erase(at25sl_t *d, uint32_t addr) {
    if (addr >= AT25SL_BYTES || addr % AT25SL_BLOCK)
        return AT25SL_BAD_ARG;
    TRY(wake(d));
    TRY(enable(d));
    address(d, ERASE, addr);
    TRY(xfer(d, 5));
    return ready(d, ERASE_MS, 10);
}
int at25sl_sleep(at25sl_t *d) {
    if (d->unsure)
        TRY(wake(d));
    TRY(order(d, SLEEP));
    d->awake = false;
    return AT25SL_OK;
}
