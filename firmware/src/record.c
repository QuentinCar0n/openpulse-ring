#include "record.h"
#include <string.h>

enum { HEAD = 18 };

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
uint32_t record_crc32(const uint8_t *data, size_t len) { /* four bits at a time: small table, fast enough */
    static const uint32_t t[16] = {0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
                                   0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C};
    uint32_t c = 0xFFFFFFFF;
    for (size_t i = 0; i < len; i++) {
        c = c >> 4 ^ t[(c ^ data[i]) & 15];
        c = c >> 4 ^ t[(c ^ data[i] >> 4) & 15];
    }
    return ~c;
}
static bool room(size_t cap, size_t len) { return len <= RECORD_MAX_PAYLOAD && cap >= RECORD_OVERHEAD + len; }
static size_t seal(uint8_t *out, record_type_t type, uint32_t seq, int64_t time_us, size_t len) { /* payload is already in place */
    out[0] = 'O', out[1] = 'P', out[2] = RECORD_VERSION, out[3] = (uint8_t)type;
    le(out + 4, len, 2);
    le(out + 6, seq, 4);
    le(out + 10, (uint64_t)time_us, 8);
    le(out + HEAD + len, record_crc32(out, HEAD + len), 4);
    return RECORD_OVERHEAD + len;
}

size_t record_info(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, uint16_t board, const char *firmware) {
    size_t n = strlen(firmware);
    if (n > 64 || !room(cap, 2 + n))
        return 0;
    le(out + HEAD, board, 2);
    memcpy(out + HEAD + 2, firmware, n);
    return seal(out, RECORD_INFO, seq, time_us, 2 + n);
}
size_t record_plan(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, const max86141_plan_t *p, int chips) {
    if (p->slots < 1 || p->slots > MAX86141_SLOTS || chips < 1 || chips > 2 || !room(cap, 3 + 2u * p->slots))
        return 0;
    uint8_t *b = out + HEAD;
    *b++ = (uint8_t)max86141_hz(p->rate);
    *b++ = (uint8_t)chips;
    *b++ = p->slots;
    for (int s = 0; s < p->slots; s++)
        *b++ = p->slot[s].chip, *b++ = (uint8_t)p->slot[s].led;
    return seal(out, RECORD_PLAN, seq, time_us, 3 + 2u * p->slots);
}
size_t record_light(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, const max86141_round_t *r, int count, int slots, int chips) {
    if (count < 1 || count > 255 || slots < 1 || slots > MAX86141_SLOTS || chips < 1 || chips > 2)
        return 0;
    size_t len = 13 + (size_t)count * (1 + (size_t)(slots * chips * MAX86141_CH) * 3);
    if (!room(cap, len))
        return 0;
    uint8_t *b = out + HEAD;
    le(b, r[0].n, 4);
    b[4] = (uint8_t)count, b[5] = (uint8_t)slots, b[6] = (uint8_t)chips;
    memcpy(b + 7, r[0].pa, 6);
    b += 13;
    for (int i = 0; i < count; i++) {
        if (r[i].n != r[0].n + (uint32_t)i || memcmp(r[i].pa, r[0].pa, sizeof r[0].pa))
            return 0;
        *b++ = (uint8_t)(r[i].settling | r[i].clipped << 1);
        for (int s = 0; s < slots; s++)
            for (int c = 0; c < chips; c++)
                for (int ch = 0; ch < MAX86141_CH; ch++, b += 3)
                    le(b, r[i].light[s][c][ch], 3);
    }
    return seal(out, RECORD_LIGHT, seq, time_us, len);
}
size_t record_motion(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, const lis2dux12_sample_t *s, int count,
                     lis2dux12_rate_t rate, lis2dux12_range_t range) {
    if (count < 1 || count > 255 || !room(cap, 7 + 6u * (unsigned)count))
        return 0;
    uint8_t *b = out + HEAD;
    le(b, s[0].n, 4);
    b[4] = (uint8_t)count, b[5] = (uint8_t)lis2dux12_hz(rate), b[6] = (uint8_t)(2 << range);
    b += 7;
    for (int i = 0; i < count; i++) {
        if (s[i].n != s[0].n + (uint32_t)i)
            return 0;
        for (int a = 0; a < 3; a++, b += 2)
            le(b, (uint16_t)s[i].xyz[a], 2);
    }
    return seal(out, RECORD_MOTION, seq, time_us, 7 + 6u * (unsigned)count);
}
static size_t small(uint8_t *out, size_t cap, record_type_t type, uint32_t seq, int64_t time_us, uint64_t v, int bytes) {
    if (!room(cap, (size_t)bytes))
        return 0;
    le(out + HEAD, v, bytes);
    return seal(out, type, seq, time_us, (size_t)bytes);
}
static bool field(uint8_t *p, int32_t v, int32_t low, int32_t high) {
    if (v == RECORD_NOTHING) {
        le(p, 0x8000, 2);
        return true;
    }
    le(p, (uint16_t)v, 2);
    return v >= low && v <= high;
}
size_t record_minutes(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, const record_minute_t *m, int count) {
    if (count < 1 || count > RECORD_MINUTES_MAX || !room(cap, 1 + 16u * (unsigned)count))
        return 0;
    uint8_t *b = out + HEAD;
    *b++ = (uint8_t)count;
    for (int i = 0; i < count; i++, m++, b += 16) {
        if (!(field(b, m->bpm_tenths, 0, 3000) && field(b + 2, m->confidence, 0, 100) && field(b + 4, m->rmssd_tenths, 0, 6000) &&
              field(b + 6, m->centi_celsius, -4000, 10000) && field(b + 8, m->ratio_thousandths, 0, 5000) &&
              field(b + 10, m->motion_mg, 0, 32000) && field(b + 12, m->battery, 0, 100)))
            return 0;
        b[14] = m->flags, b[15] = 0;
    }
    return seal(out, RECORD_MINUTES, seq, time_us, 1 + 16u * (unsigned)count);
}
size_t record_temperature(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, int16_t centi_celsius) {
    return small(out, cap, RECORD_TEMPERATURE, seq, time_us, (uint16_t)centi_celsius, 2);
}
size_t record_event(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, uint8_t code) {
    return small(out, cap, RECORD_EVENT, seq, time_us, code, 1);
}
size_t record_gap(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, record_gap_t source) {
    return small(out, cap, RECORD_GAP, seq, time_us, (uint64_t)source, 1);
}

bool record_next(const uint8_t *buf, size_t len, size_t *pos, record_t *out) {
    size_t open = len; /* first place where a frame may have been cut off by the end of the data */
    for (size_t p = *pos; p < len; p++) {
        const uint8_t *b = buf + p;
        size_t left = len - p;
        if (b[0] != 'O' || (left > 1 && b[1] != 'P') || (left > 2 && b[2] != RECORD_VERSION))
            continue;
        size_t n = left >= 6 ? (size_t)un(b + 4, 2) : 0;
        if (n > RECORD_MAX_PAYLOAD)
            continue;
        if (left < RECORD_OVERHEAD + n) {
            open = p < open ? p : open;
            continue; /* a damaged length can point past the end: good frames may still follow */
        }
        if (record_crc32(b, HEAD + n) != (uint32_t)un(b + HEAD + n, 4))
            continue;
        *out = (record_t){.type = b[3], .seq = (uint32_t)un(b + 6, 4), .time_us = (int64_t)un(b + 10, 8), .payload = b + HEAD, .len = n};
        *pos = p + RECORD_OVERHEAD + n;
        return true;
    }
    *pos = open < *pos ? *pos : open;
    return false;
}
