#pragma once
#include <stdint.h>
#define RND_MAX 0x7FFFFFFF
/* rand() gives other numbers on each system. This one does not, so a failure can be repeated anywhere */
static uint64_t rnd_state = 1;
static inline void rnd_seed(unsigned s) { rnd_state = s; }
static inline int rnd(void) {
    uint64_t z = rnd_state += 0x9E3779B97F4A7C15u;
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9u;
    z = (z ^ z >> 27) * 0x94D049BB133111EBu;
    return (int)(z >> 33);
}
