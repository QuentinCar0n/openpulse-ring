/* Reads packed columns, written from docs/record-format.md and not from record.c. Only for tests */
#pragma once
#include <stddef.h>
#include <stdint.h>
typedef struct { const uint8_t *p; size_t bit, end; int bad; } unpack_t;
static uint32_t take_bits(unpack_t *u, int n) {
    uint32_t v = 0;
    for (; n--; u->bit++) {
        if (u->bit >= u->end) { u->bad = 1; return 0; }
        v = v << 1 | (u->p[u->bit / 8] >> (7 - u->bit % 8) & 1);
    }
    return v;
}
static void unpack_column(unpack_t *u, int32_t *x, int n, int width) {
    int order = (int)take_bits(u, 2), i = 0;
    int32_t base = (int32_t)take_bits(u, width);
    if (order) x[i++] = base;
    for (int k = 0, in_chunk = 0; i < n && !u->bad; i++, in_chunk = (in_chunk + 1) % 32) {
        if (!in_chunk) k = (int)take_bits(u, 5);
        if (k == 31) { x[i] = (int32_t)take_bits(u, width); continue; }
        uint32_t q = 0;
        while (!u->bad && take_bits(u, 1)) q++;
        q = q << k | take_bits(u, k);
        int32_t e = q & 1 ? -(int32_t)(q / 2) - 1 : (int32_t)(q / 2);
        int o = order < i ? order : i;
        x[i] = e + (!order ? base : o == 1 ? x[i - 1] : o == 2 ? 2 * x[i - 1] - x[i - 2] : 3 * x[i - 1] - 3 * x[i - 2] + x[i - 3]);
    }
}
