#include "record.h"
#include "check.h"
#include <stdlib.h>
#include <string.h>
static uint8_t file[60000], copy[60000];
int main(void) {
    CHECK(record_crc32((const uint8_t *)"123456789", 9) == 0xCBF43926, "standard test value of CRC-32");
    max86141_round_t r[20];
    memset(r, 0, sizeof r);
    for (int i = 0; i < 20; i++) {
        r[i].n = 1000 + (uint32_t)i, r[i].settling = i == 3, r[i].clipped = i == 4, r[i].pa[1][2] = 77;
        for (int s = 0; s < 6; s++) for (int c = 0; c < 2; c++) for (int h = 0; h < 2; h++) r[i].light[s][c][h] = 0x7FFFF - (uint32_t)(i * 1000 + s * 100 + c * 10 + h);
    }
    lis2dux12_sample_t s[32];
    for (int i = 0; i < 32; i++) s[i] = (lis2dux12_sample_t){(uint32_t)i, {(int16_t)(i - 16), -32768, 32767}};
    max86141_plan_t p = {.rate = MAX86141_100HZ, .flash = MAX86141_59US, .slots = 3, .slot = {{0, MAX86141_LED1}, {1, MAX86141_LED1}, {0, MAX86141_DARK}}};
    /* write one of each */
    size_t n = 0, at[9];
    uint32_t q = 0;
#define ADD(x)                                            \
    do {                                                  \
        at[q] = n;                                        \
        size_t k_ = (x);                                  \
        CHECK(k_ > 0 && k_ <= RECORD_MAX, "frame %u", q); \
        n += k_, q++;                                     \
    } while (0)
    uint8_t *o = file;
    ADD(record_info(o + n, sizeof file - n, q, 5, 3, "0.1.0"));
    ADD(record_plan(o + n, sizeof file - n, q, 6, &p, 2));
    ADD(record_light(o + n, sizeof file - n, q, 7, r, 20, 6, 2));
    ADD(record_motion(o + n, sizeof file - n, q, 8, s, 32, LIS2DUX12_50HZ, LIS2DUX12_8G));
    ADD(record_temperature(o + n, sizeof file - n, q, 9, -1234));
    ADD(record_event(o + n, sizeof file - n, q, 10, 1));
    ADD(record_gap(o + n, sizeof file - n, q, -11, RECORD_GAP_LIGHT));
    record_minute_t q8[2] = {{725, 91, 384, 3312, 640, 12, 80, RECORD_WORN | RECORD_RESTING},
                             {RECORD_NOTHING, RECORD_NOTHING, RECORD_NOTHING, -500, RECORD_NOTHING, 32000, 0, 0}};
    ADD(record_minutes(o + n, sizeof file - n, q, 12, q8, 2));
    at[8] = n;
    /* and read them back */
    size_t pos = 0;
    record_t f;
    for (uint32_t i = 0; i < 8; i++) {
        CHECK(record_next(file, n, &pos, &f) && f.seq == i && f.type == i + 1 && f.time_us == (i == 6 ? -11 : 5 + (int64_t)i) && pos == at[i + 1], "frame %u", i);
        if (f.type == RECORD_LIGHT) {
            const uint8_t *b = f.payload + 13 + 4 * 73 + 1 + (5 * 4 + 3) * 3; /* round 4, last path */
            CHECK((b[0] | b[1] << 8 | b[2] << 16) == (int)r[4].light[5][1][1] && f.payload[12] == 77, "light value");
            CHECK(f.payload[13 + 3 * 73] == 1 && f.payload[13 + 4 * 73] == 2, "marks");
        }
        if (f.type == RECORD_PLAN) CHECK(f.len == 10 && f.payload[0] == 100 && f.payload[9] == 59, "plan with the length of its flashes");
        if (f.type == RECORD_MOTION) CHECK(f.payload[6] == 8 && f.payload[7] == 0xF0 && f.payload[8] == 0xFF && f.payload[10] == 0x80, "motion value");
        if (f.type == RECORD_TEMPERATURE) CHECK((int16_t)(f.payload[0] | f.payload[1] << 8) == -1234, "temperature");
        if (f.type == RECORD_MINUTES) {
#define AT(k) (int16_t)(f.payload[1 + (k)] | f.payload[2 + (k)] << 8)
            CHECK(f.len == 33 && f.payload[0] == 2 && AT(0) == 725 && AT(2) == 91 && AT(4) == 384 && AT(6) == 3312 && AT(8) == 640 && AT(10) == 12 && AT(12) == 80 && f.payload[15] == 3, "minute");
            CHECK(AT(16) == -32768 && AT(18) == -32768 && AT(20) == -32768 && AT(22) == -500 && AT(24) == -32768 && AT(26) == 32000 && AT(28) == 0, "minute without values");
        }
    }
    CHECK(!record_next(file, n, &pos, &f) && pos == n, "end");
    for (size_t cap = 30; cap < 34; cap++) { /* a plan of three slots takes 32 bytes */
        uint8_t *tight = malloc(cap);
        CHECK(record_plan(tight, cap, 0, 0, &p, 2) == (cap < 32 ? 0 : 32), "plan in %zu", cap);
        free(tight);
    }
    /* writers refuse what does not fit, and never write past the buffer: the checkers would stop the test */
    size_t need = record_light(copy, sizeof copy, 0, 0, r, 20, 6, 2);
    for (size_t cap = 0; cap < need; cap += 7) {
        uint8_t *small = malloc(cap ? cap : 1);
        CHECK(!record_light(small, cap, 0, 0, r, 20, 6, 2), "cap %zu", cap);
        if (cap < 23) CHECK(!record_event(small, cap, 0, 0, 1) && !record_info(small, cap, 0, 0, 1, "x") && !record_plan(small, cap, 0, 0, &p, 1), "small");
        if (cap < 200) CHECK(!record_motion(small, cap, 0, 0, s, 32, LIS2DUX12_50HZ, LIS2DUX12_2G), "motion");
        free(small);
    }
    CHECK(!record_light(copy, sizeof copy, 0, 0, r, 0, 6, 2) && !record_light(copy, sizeof copy, 0, 0, r, 20, 7, 2) && !record_light(copy, sizeof copy, 0, 0, r, 20, 6, 3), "bad sizes");
    r[7].pa[0][0]++;
    CHECK(!record_light(copy, sizeof copy, 0, 0, r, 20, 6, 2), "two currents in one block");
    r[7].pa[0][0]--, r[7].n++;
    CHECK(!record_light(copy, sizeof copy, 0, 0, r, 20, 6, 2), "a hole inside a block");
    s[9].n++;
    CHECK(!record_motion(copy, sizeof copy, 0, 0, s, 32, LIS2DUX12_50HZ, LIS2DUX12_2G), "a hole inside a block");
    /* a minute with a value out of range is refused as a whole */
    for (int k = 0; k < 7; k++)
        for (int side = 0; side < 2; side++) {
            static const int32_t low[7] = {0, 0, 0, -4000, 0, 0, 0}, high[7] = {3000, 100, 6000, 10000, 5000, 32000, 100};
            record_minute_t x = q8[0];
            int32_t *v[7] = {&x.bpm_tenths, &x.confidence, &x.rmssd_tenths, &x.centi_celsius, &x.ratio_thousandths, &x.motion_mg, &x.battery};
            *v[k] = side ? high[k] : low[k];
            CHECK(record_minutes(copy, sizeof copy, 0, 0, &x, 1), "field %d at its limit", k);
            *v[k] += side ? 1 : -1;
            CHECK(!record_minutes(copy, sizeof copy, 0, 0, &x, 1), "field %d beyond its limit", k);
        }
    static record_minute_t many[121];
    CHECK(record_minutes(copy, sizeof copy, 0, 0, many, 120) == 22 + 1 + 120 * 16 && !record_minutes(copy, sizeof copy, 0, 0, many, 121) && !record_minutes(copy, sizeof copy, 0, 0, many, 0), "number of minutes");
    CHECK(!record_minutes(copy, 22 + 32, 0, 0, q8, 2) && record_minutes(copy, 22 + 33, 0, 0, q8, 2), "room");
    /* 250 days, one frame an hour, in 64 Mbit */
    CHECK((record_minutes(copy, sizeof copy, 0, 0, many, 60)) * 24 * 250 < 8 * 1024 * 1024, "250 days fit");
    /* one flipped bit anywhere: that frame is gone, all others stay, nothing false comes out */
    for (size_t bit = 0; bit < n * 8; bit++) {
        memcpy(copy, file, n);
        copy[bit / 8] ^= (uint8_t)(1 << bit % 8);
        int seen = 0;
        for (pos = 0; record_next(copy, n, &pos, &f); seen++) {
            CHECK(f.seq < 8 && f.type == f.seq + 1, "bit %zu made a false frame", bit);
        }
        CHECK(seen == 7, "bit %zu: %d frames left", bit, seen);
    }
    /* a power cut at any byte: whole frames before it are safe, and the rest can be added later */
    for (size_t cut = 0; cut <= n; cut++) {
        uint8_t *part = malloc(cut ? cut : 1); /* exact size, so that reading past the end is caught */
        memcpy(part, file, cut);
        int seen = 0, whole = 0;
        for (pos = 0; record_next(part, cut, &pos, &f);) seen++;
        free(part);
        while (whole < 8 && at[whole + 1] <= cut) whole++;
        CHECK(seen == whole, "cut at %zu", cut);
        CHECK(pos <= cut && pos == (cut == n ? n : at[whole]), "cut at %zu: go on from %zu", cut, pos);
        while (record_next(file, n, &pos, &f)) seen++;
        CHECK(seen == 8, "cut at %zu: all there after the rest came", cut);
    }
    /* noise with many false beginnings */
    rnd_seed(1);
    for (int k = 0; k < 3000; k++) {
        size_t len = (size_t)(rnd() % 3000);
        uint8_t *x = malloc(len + 1);
        for (size_t i = 0; i < len; i++) x[i] = (uint8_t)(rnd() % 3 ? rnd() : "OP\1"[rnd() % 3]);
        int seen = 0;
        for (pos = 0; record_next(x, len, &pos, &f);) seen++;
        CHECK(seen == 0 && pos <= len, "noise %d", k);
        free(x);
    }
    return check_done();
}
