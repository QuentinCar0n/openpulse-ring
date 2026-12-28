#include "store.h"
#include <string.h>

enum { TRIES = 4 }; /* so many blocks may be worn out one after the other */
#define BLOCK ((uint64_t)AT25SL_BLOCK)
#define NOTHING UINT32_MAX

static void le(uint8_t *p, uint32_t v) {
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> 8 * i);
}
static uint32_t un(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t place(const store_t *s, uint64_t number) { return (s->first + (uint32_t)(number % s->blocks)) * AT25SL_BLOCK; }

/* The head of the block at this place of the area. *ok is false when there is none, or a damaged one */
static int head(store_t *s, uint32_t index, uint32_t *number, uint32_t *born, bool *ok) {
    uint8_t h[STORE_HEAD];
    if (at25sl_read(s->chip, place(s, index), h, sizeof h))
        return STORE_FAILED;
    *number = un(h + 4), *born = un(h + 8);
    *ok = h[0] == 'R' && h[1] == 'S' && h[2] == 1 && h[3] == s->area && un(h + 12) == record_crc32(h, 12);
    return STORE_OK;
}
/* The end of block `number`: behind the last byte that is not erased, and then a new page. A page in which a write was cut off may hold
 * cells that are neither 0 nor 1 */
static int find_end(store_t *s, uint64_t number) {
    uint8_t page[AT25SL_PAGE];
    for (uint32_t p = AT25SL_BLOCK / AT25SL_PAGE; p--;) {
        if (at25sl_read(s->chip, place(s, number) + p * AT25SL_PAGE, page, sizeof page))
            return STORE_FAILED;
        uint32_t used = AT25SL_PAGE;
        while (used && page[used - 1] == 0xFF)
            used--;
        if (used) {
            s->end = number * BLOCK + (p + (used == AT25SL_PAGE) + 1) * AT25SL_PAGE;
            if (s->end > (number + 1) * BLOCK)
                s->end = (number + 1) * BLOCK;
            return STORE_OK;
        }
    }
    s->end = number * BLOCK + STORE_HEAD;
    return STORE_OK;
}
static int open_area(store_t *s, uint32_t born) {
    uint32_t number, b, newest = 0;
    bool ok, any = false;
    s->born = born, s->low = s->end = 0, s->checked = NOTHING, s->lost = false;
    for (uint32_t i = 0; i < s->blocks; i++) {
        if (head(s, i, &number, &b, &ok))
            return STORE_FAILED;
        if (ok && (!any || number > newest))
            newest = number, s->born = b, any = true;
    }
    if (!any)
        return STORE_OK;
    uint32_t oldest = newest;
    for (uint32_t i = 0; i < s->blocks; i++) {
        if (head(s, i, &number, &b, &ok))
            return STORE_FAILED;
        if (ok && b == s->born && number + (uint64_t)s->blocks > newest && number < oldest)
            oldest = number;
    }
    s->low = oldest * BLOCK;
    return find_end(s, newest);
}
int store_open(store_t *s, uint32_t born) {
    if (s->blocks < 2 || (uint32_t)s->first + s->blocks > AT25SL_BYTES / AT25SL_BLOCK)
        return STORE_BAD_ARG;
    /* A chip that does not answer looks like an empty one, and starting at 0 again would erase data: ask for its name first */
    int e = at25sl_init(s->chip) ? STORE_FAILED : open_area(s, born);
    s->lost = e != STORE_OK;
    (void)at25sl_sleep(s->chip); /* if this fails the chip stays awake, which costs 11 uA until the next call */
    return e;
}
/* s->end is at the start of a block: make that block ready */
static int new_block(store_t *s) {
    uint64_t number = s->end / BLOCK;
    uint8_t h[STORE_HEAD] = {'R', 'S', 1, s->area};
    if (number + 1 >= s->blocks && s->low < (number + 1 - s->blocks) * BLOCK)
        s->low = (number + 1 - s->blocks) * BLOCK;
    int e = at25sl_erase(s->chip, place(s, number));
    if (e)
        return e;
    le(h + 4, (uint32_t)number), le(h + 8, s->born), le(h + 12, record_crc32(h, 12));
    e = at25sl_write(s->chip, place(s, number), h, sizeof h);
    if (!e)
        s->end += STORE_HEAD;
    return e;
}
static int append(store_t *s, const uint8_t *frame, size_t len) {
    static const uint8_t mark = 0;
    size_t all = len + (frame[len - 1] == 0xFF); /* a last byte of 0xFF looks erased: a zero behind it shows where the data ends */
    if (s->lost) { /* the last write stopped somewhere */
        if (s->end % BLOCK && find_end(s, s->end / BLOCK))
            return STORE_FAILED;
        s->lost = false;
    }
    for (int i = 0; i < TRIES; i++) {
        uint64_t used = s->end % BLOCK;
        if (used && used + all > BLOCK)
            s->end += BLOCK - used;
        int e = s->end % BLOCK ? AT25SL_OK : new_block(s);
        if (!e) {
            uint32_t at = place(s, s->end / BLOCK) + (uint32_t)(s->end % BLOCK);
            e = at25sl_write(s->chip, at, frame, len);
            if (!e && all > len)
                e = at25sl_write(s->chip, at + (uint32_t)len, &mark, 1);
            if (!e) {
                s->end += all;
                return STORE_OK;
            }
        }
        if (e != AT25SL_BAD_WRITE) {
            s->lost = true;
            return STORE_FAILED;
        }
        s->end = (s->end / BLOCK + 1) * BLOCK; /* a worn block: leave it */
    }
    return STORE_FAILED;
}
int store_append(store_t *s, const uint8_t *frame, size_t len) {
    if (len < 1 || len > RECORD_MAX)
        return STORE_BAD_ARG;
    int e = append(s, frame, len);
    (void)at25sl_sleep(s->chip);
    return e;
}
int store_read(store_t *s, uint64_t *pos, uint8_t *out, size_t cap) {
    if (*pos > s->end || cap < 1)
        return STORE_BAD_ARG;
    if (*pos < s->low)
        *pos = s->low;
    while (*pos < s->end) {
        uint32_t number, born, now = (uint32_t)(*pos / BLOCK);
        bool ok;
        if (now != s->checked) {
            if (head(s, now % s->blocks, &number, &born, &ok))
                return STORE_FAILED;
            if (!ok || number != now || born != s->born) { /* a worn block that still holds something old */
                *pos = (now + 1) * BLOCK < s->end ? (now + 1) * BLOCK : s->end;
                continue;
            }
            s->checked = now;
        }
        uint64_t left = (now + 1) * BLOCK < s->end ? (now + 1) * BLOCK - *pos : s->end - *pos;
        size_t len = left < cap ? (size_t)left : cap;
        len = len < 0x4000 ? len : 0x4000;
        return at25sl_read(s->chip, place(s, now) + (uint32_t)(*pos % BLOCK), out, len) ? STORE_FAILED : (int)len;
    }
    return 0;
}
int store_wipe(store_t *s, uint32_t born) {
    int e = STORE_OK;
    for (uint32_t i = 0; i < s->blocks && !e; i++)
        e = at25sl_erase(s->chip, place(s, i)) ? STORE_FAILED : STORE_OK;
    if (e)
        s->lost = true;
    else
        s->low = s->end = 0, s->born = born, s->checked = NOTHING, s->lost = false;
    (void)at25sl_sleep(s->chip);
    return e;
}
