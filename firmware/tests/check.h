#pragma once
#include "rnd.h"
#include <stdint.h>
#include <stdio.h>
static long all, bad;
#define CHECK(c, ...)                                                 \
    do {                                                              \
        all++;                                                        \
        if (!(c) && ++bad < 30)                                       \
            printf("line %d: ", __LINE__), printf(__VA_ARGS__), puts(""); \
    } while (0)
static int check_done(void) {
    printf("%ld checks, %ld failed\n", all, bad);
    return bad != 0;
}
