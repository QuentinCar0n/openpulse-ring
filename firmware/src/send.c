#include "send.h"

enum { ASK = 1, SEND = 2, STOP = 3, STATE = 0x81, DATA = 0x82, SKIP = 0x83, END = 0x84, VERSION = 1, HEAD = 8 };

static void le(uint8_t *p, uint64_t v, int bytes) {
    for (int i = 0; i < bytes; i++)
        p[i] = (uint8_t)(v >> 8 * i);
}
static uint64_t un(const uint8_t *p, int bytes) {
    uint64_t v = 0;
    for (int i = bytes; i--;)
        v = v << 8 | p[i];
    return v;
}
static void end(send_t *s, uint8_t area, send_end_t why) { s->now = -1, s->over = true, s->over_area = area, s->why = (uint8_t)why; }

bool send_init(send_t *s, const send_area_t *areas, int count) {
    if (count < 1 || count > (int)SEND_AREAS)
        return false;
    *s = (send_t){.areas = count, .now = -1};
    for (int i = 0; i < count; i++) {
        for (int k = 0; k < i; k++)
            if (areas[k].store->area == areas[i].store->area)
                return false;
        s->area[i] = areas[i];
    }
    return true;
}
void send_reset(send_t *s) {
    if (s->now >= 0)
        (void)at25sl_sleep(s->area[s->now].store->chip);
    s->now = -1, s->state = s->over = false;
}
void send_request(send_t *s, const uint8_t *msg, size_t len, bool secure) {
    uint8_t area = len > 1 ? msg[1] : 0;
    int before = s->now;
    if (!secure)
        end(s, 0, SEND_NOT_SECURE);
    else if (len == 1 && msg[0] == ASK)
        s->state = true;
    else if (len == 1 && msg[0] == STOP) {
        if (s->now >= 0)
            end(s, s->area[s->now].store->area, SEND_STOPPED);
    } else if (len == 12 && msg[0] == SEND) {
        int i = 0;
        while (i < s->areas && s->area[i].store->area != area)
            i++;
        if (i == s->areas)
            end(s, area, SEND_BAD_REQUEST);
        else if ((uint32_t)un(msg + 2, 4) != s->area[i].store->born || un(msg + 6, 6) > s->area[i].store->end)
            end(s, area, SEND_OTHER_MEMORY);
        else
            s->now = i, s->pos = un(msg + 6, 6);
    } else
        end(s, area, SEND_BAD_REQUEST);
    if (before >= 0 && s->now < 0)
        (void)at25sl_sleep(s->area[before].store->chip);
}
size_t send_next(send_t *s, uint8_t *out, size_t cap, bool charging, int64_t time_us) {
    if (cap < SEND_MIN)
        return 0;
    if (s->state) {
        s->state = false;
        out[0] = STATE, out[1] = VERSION, out[2] = charging, out[3] = (uint8_t)s->areas;
        le(out + 4, (uint64_t)time_us, 8);
        uint8_t *p = out + 12;
        for (int i = 0; i < s->areas; i++, p += 17) {
            const store_t *a = s->area[i].store;
            p[0] = a->area, le(p + 1, a->born, 4), le(p + 5, a->low, 6), le(p + 11, a->end, 6);
        }
        return (size_t)(p - out);
    }
    if (s->now >= 0) {
        store_t *a = s->area[s->now].store;
        uint64_t from = s->pos;
        int got = 0;
        out[1] = a->area;
        if (s->area[s->now].charger_only && !charging)
            end(s, a->area, SEND_NO_CHARGER);
        else if ((got = store_read(a, &s->pos, out + HEAD, cap - HEAD)) < 0)
            end(s, a->area, SEND_FAILED);
        else if (s->pos != from) { /* overwritten in the meantime, or a worn block: say so, the bytes come with the next call */
            out[0] = SKIP, le(out + 2, s->pos, 6);
            return HEAD;
        } else if (got) {
            out[0] = DATA, le(out + 2, s->pos, 6);
            s->pos += (unsigned)got;
            return HEAD + (size_t)got;
        } else
            end(s, a->area, SEND_ALL);
        (void)at25sl_sleep(a->chip);
    }
    if (s->over) {
        s->over = false;
        out[0] = END, out[1] = s->over_area, le(out + 2, s->pos, 6), out[8] = s->why;
        return 9;
    }
    return 0;
}
