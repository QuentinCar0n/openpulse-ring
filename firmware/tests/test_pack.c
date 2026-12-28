/* Packed frames: everything comes back exactly, the size is always within the limit, and how small it gets */
#include "check.h"
#include "heart.h"
#include "record.h"
#include "unpack.h"
#include <stdlib.h>
#include <string.h>
static record_light_pack_t p;
static max86141_round_t r[256];
static lis2dux12_sample_t s[256];
static uint8_t out[RECORD_MAX + 1];
static int32_t x[256];
static double gauss(void) { double t = 0; for (int i = 0; i < 12; i++) t += (double)rnd() / RND_MAX; return t - 6; }

static size_t light(int count, int slots, int chips) { /* packs r, reads it back, returns the size */
    CHECK(record_light_begin(&p, slots, chips), "begin");
    for (int i = 0; i < count; i++) CHECK(record_light_add(&p, &r[i]), "add %d", i);
    memset(out, 0xA5, sizeof out);
    size_t n = record_light_packed(out, RECORD_MAX, 7, -5, &p), pos = 0;
    CHECK(n > 0 && n <= RECORD_MAX && out[RECORD_MAX] == 0xA5, "%d rounds of %d: size %zu", count, slots * chips * 2, n);
    record_t f;
    if (!record_next(out, n, &pos, &f)) { CHECK(0, "frame"); return n; }
    const uint8_t *b = f.payload;
    CHECK(f.type == 9 && f.seq == 7 && f.time_us == -5 && pos == n && (b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24) == r[0].n && b[4] == count && b[5] == slots && b[6] == chips && !memcmp(b + 7, r[0].pa, 6), "head");
    unpack_t u = {b + 13, 0, 8 * (f.len - 13), 0};
    bool marked = take_bits(&u, 1), any = false;
    for (int i = 0; i < count; i++) {
        any |= r[i].settling || r[i].clipped;
        CHECK((marked ? take_bits(&u, 2) : 0) == (uint32_t)(r[i].settling + 2 * r[i].clipped), "marks of %d", i);
    }
    CHECK(marked == any, "marks only when needed");
    for (int a = 0; a < slots; a++) for (int c = 0; c < chips; c++) for (int h = 0; h < 2; h++) {
        unpack_column(&u, x, count, 19);
        int same = 0;
        for (int i = 0; i < count; i++) same += (uint32_t)x[i] == r[i].light[a][c][h];
        CHECK(same == count, "path %d %d %d: %d of %d", a, c, h, same, count);
    }
    CHECK(!u.bad && u.end - u.bit < 8, "nothing left over");
    while (u.bit < u.end) CHECK(!take_bits(&u, 1), "padding");
    return n;
}
static size_t motion(int count) {
    memset(out, 0xA5, sizeof out);
    size_t n = record_motion_packed(out, RECORD_MAX, 1, 2, s, count, LIS2DUX12_25HZ, LIS2DUX12_8G), pos = 0;
    record_t f;
    if (!n || !record_next(out, n, &pos, &f)) { CHECK(0, "motion frame of %d", count); return n; }
    CHECK(f.type == 10 && f.payload[0] == (s[0].n & 255) && f.payload[4] == count && f.payload[5] == 25 && f.payload[6] == 8, "motion head");
    unpack_t u = {f.payload + 7, 0, 8 * (f.len - 7), 0};
    for (int a = 0; a < 3; a++) {
        unpack_column(&u, x, count, 16);
        int same = 0;
        for (int i = 0; i < count; i++) same += x[i] - 32768 == s[i].xyz[a];
        CHECK(same == count, "axis %d: %d of %d", a, same, count);
    }
    CHECK(!u.bad && u.end - u.bit < 8, "nothing left over");
    return n;
}
static uint32_t value(int kind, int i) { /* shapes that try to break a packer */
    switch (kind) {
    case 0: return 0;
    case 1: return MAX86141_FULL;
    case 2: return i % 2 ? MAX86141_FULL : 0;
    case 3: return (uint32_t)rnd() & MAX86141_FULL;
    case 4: return i % 40 == 7 ? MAX86141_FULL : 1000;
    case 5: return (uint32_t)(i * 2000) & MAX86141_FULL;
    case 6: return (uint32_t)(i * i * 8) & MAX86141_FULL;
    case 7: return (uint32_t)rnd() >> rnd() % 31 & MAX86141_FULL;
    default: return 260000 + (uint32_t)(rnd() % 9);
    }
}
int main(void) {
    for (int i = 0; i < 256; i++) r[i].n = 4000000000u + (uint32_t)i, r[i].pa[1][2] = 9, r[i].pa[0][0] = 200, s[i].n = 70000 + (uint32_t)i;
    /* every shape, every layout, many lengths */
    for (int kind = 0; kind < 9; kind++)
        for (int slots = 1; slots <= 6; slots++)
            for (int chips = 1; chips <= 2; chips++) {
                int most = RECORD_PACK_VALUES / (2 * slots * chips);
                most = most < RECORD_PACK_ROUNDS ? most : RECORD_PACK_ROUNDS;
                for (int k = 0; k < 9; k++) {
                    int count = k == 0 ? most : k < 5 ? k : k < 8 ? 31 + k - 5 : 1 + rnd() % most;
                    for (int i = 0; i < count; i++) {
                        r[i].settling = k % 3 == 1 && rnd() % 9 == 0, r[i].clipped = k == 0 || (k % 3 == 1 && rnd() % 9 == 0);
                        for (int a = 0; a < 6; a++) for (int c = 0; c < 2; c++) for (int h = 0; h < 2; h++) r[i].light[a][c][h] = value(kind, i + 3 * h);
                    }
                    light(count, slots, chips);
                }
            }
    static const int lengths[] = {1, 2, 3, 4, 32, 33, 34, 64, 100, 255};
    for (int kind = 0; kind < 9; kind++)
        for (int k = 0; k < 10; k++) {
            for (int i = 0; i < 255; i++) for (int a = 0; a < 3; a++) s[i].xyz[a] = (int16_t)((int)(value(kind, i) >> 3) - 32768);
            motion(lengths[k]);
        }
    /* what does not belong into a block is refused, and the block stays as it was */
    for (int i = 0; i < 256; i++) r[i].settling = r[i].clipped = false;
    CHECK(!record_light_begin(&p, 0, 1) && !record_light_begin(&p, 7, 1) && !record_light_begin(&p, 1, 0) && !record_light_begin(&p, 1, 3), "layout");
    record_light_begin(&p, 1, 1);
    CHECK(!record_light_packed(out, RECORD_MAX, 0, 0, &p), "empty");
    CHECK(record_light_add(&p, &r[0]) && !record_light_add(&p, &r[2]) && !record_light_add(&p, &r[0]), "a hole");
    r[1].pa[0][1]++;
    CHECK(!record_light_add(&p, &r[1]) && p.count == 1, "another current");
    r[1].pa[0][1]--;
    for (int i = 1; i < 250; i++) CHECK(record_light_add(&p, &r[i]), "round %d", i);
    CHECK(!record_light_add(&p, &r[250]) && p.count == 250, "full");
    for (int slots = 1; slots <= 6; slots++) { /* and never more values than there is room for */
        record_light_begin(&p, slots, 2);
        int n = 0;
        while (n < 250 && record_light_add(&p, &r[n])) n++;
        CHECK(n == (800 / (4 * slots) < 250 ? 800 / (4 * slots) : 250), "%d slots: %d rounds", slots, n);
    }
    light(40, 2, 1);
    p.v[3] = MAX86141_FULL + 1;
    CHECK(!record_light_packed(out, RECORD_MAX, 0, 0, &p), "more than 19 bits");
    CHECK(!record_motion_packed(out, RECORD_MAX, 0, 0, s, 0, LIS2DUX12_25HZ, LIS2DUX12_2G) && !record_motion_packed(out, RECORD_MAX, 0, 0, s, 256, LIS2DUX12_25HZ, LIS2DUX12_2G), "count");
    s[9].n++;
    CHECK(!record_motion_packed(out, RECORD_MAX, 0, 0, s, 20, LIS2DUX12_25HZ, LIS2DUX12_2G), "a hole");
    s[9].n--;
    /* any smaller buffer: 0, and nothing is written behind it: the checkers would stop the test */
    size_t need = light(40, 2, 1), needs = record_motion_packed(out, RECORD_MAX, 0, 0, s, 40, LIS2DUX12_25HZ, LIS2DUX12_2G);
    for (size_t cap = 0; cap <= (need > needs ? need : needs); cap++) {
        uint8_t *tight = malloc(cap ? cap : 1);
        CHECK(record_light_packed(tight, cap, 0, 0, &p) == (cap >= need ? need : 0), "light in %zu", cap);
        CHECK(record_motion_packed(tight, cap, 0, 0, s, 40, LIS2DUX12_25HZ, LIS2DUX12_2G) == (cap >= needs ? needs : 0), "motion in %zu", cap);
        free(tight);
    }
    /* How small? Artificial signals, with the light that max86141_need() asks for and the noise that the datasheet shows for it. The two
     * inputs differ ten times: 30 and 60 degrees. Frame overhead is included. tools/ringcalc counts with 10, 11 and 12 bits */
    static heart_t h;
    static const struct { const char *name; double level[2], pulse, noise[2], sway, most; } l[] = {
        {"still, infrared as planned", {237800, 23780}, 0.01, {23, 7.2}, 0, 9.7}, {"still, up to 55 % of the scale", {288000, 180000}, 0.01, {27, 20}, 0, 11.3},
        {"moving, green as planned", {4740, 474}, 0.02, {2.8, 2.7}, 0.05, 7}, {"moving, infrared as planned", {237800, 23780}, 0.01, {23, 7.2}, 0.05, 11}};
    for (int k = 0; k < 4; k++) {
        size_t bytes = 0;
        for (int m = 0; m < 20; m++) {
            heart_make(&h, 0.9, 0.03, 0.02);
            for (int i = 0; i < 250; i++) for (int c = 0; c < 2; c++) {
                double t = i / 25.0, y = 1 - l[k].pulse * heart_blood(&h, t) + 0.02 * sin(2 * M_PI * 0.2 * t) + l[k].sway * sin(2 * M_PI * 1.8 * t) * sin(2 * M_PI * 0.3 * t);
                r[i].light[0][0][c] = (uint32_t)lround(l[k].level[c] * y + l[k].noise[c] * gauss());
            }
            bytes += light(250, 1, 1);
        }
        double bits = 8.0 * (double)bytes / (20 * 500);
        printf("   light, %s: %.1f bits a value\n", l[k].name, bits);
        CHECK(bits < l[k].most, "too large");
    }
    for (int k = 0; k < 2; k++) { /* noise of 1.6 mg, twice the datasheet value for the best mode. One step is 0.244 mg */
        size_t bytes = 0;
        for (int m = 0; m < 20; m++) {
            for (int i = 0; i < 250; i++) for (int a = 0; a < 3; a++)
                s[i].xyz[a] = (int16_t)lround(((a == 2) * 1000 + 1.6 * gauss() + k * (300 * sin(2 * M_PI * 1.8 * i / 25.0 + a) + 120 * sin(2 * M_PI * 3.6 * i / 25.0) + 40 * gauss())) / 0.244);
            bytes += motion(250);
        }
        double bits = 8.0 * (double)bytes / (20 * 750);
        printf("   motion, %s: %.1f bits an axis\n", k ? "walking" : "still", bits);
        CHECK(bits < (k ? 12 : 5.55), "too large");
    }
    return check_done();
}
