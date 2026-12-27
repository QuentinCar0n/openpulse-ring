#include "clockfit.h"
#include "check.h"
#include <math.h>
#include <stdlib.h>
int main(void) {
    clockfit_t f;
    int64_t t;
    CHECK(!clockfit_init(&f, 0, .05) && !clockfit_init(&f, NAN, .05) && !clockfit_init(&f, 100, 0) && !clockfit_init(&f, 100, .6), "unusable values");
    CHECK(!clockfit_add(&f, 1, 1), "no use before a good init");
    CHECK(clockfit_init(&f, 100, .05) && !clockfit_time(&f, 1, &t), "no time before the first pair");
    CHECK(clockfit_add(&f, 10, 1000000) && clockfit_time(&f, 20, &t) && t == 1100000, "one pair: promised rate");
    CHECK(!clockfit_add(&f, 10, 1100000) && !clockfit_add(&f, 9, 1200000) && !clockfit_add(&f, 20, 900000), "backwards");
    CHECK(!clockfit_add(&f, 5000, 1200000), "far too many samples for that time");
    CHECK(clockfit_add(&f, 20, 1100000), "a refused pair does no harm");
    clockfit_init(&f, 100, .05);
    clockfit_add(&f, 10, 1000000), clockfit_add(&f, 20, 1120000);
    CHECK(clockfit_time(&f, 20, &t) && t == 1100000, "the second pair was noted 20 ms late: trust the first");
    /* 8 hours. Clock wrong by up to 4 %, wandering with temperature. Interrupts noted late: a little always, a lot sometimes */
    double worst = 0, early = 0;
    for (int seed = 0; seed < 12; seed++) {
        rnd_seed((unsigned)seed);
        double hz = seed % 2 ? 60 : 100, err = (seed - 6) * 0.0065, now = 1e6 * seed;
        int step = seed % 2 ? 32 : 8;
        uint32_t n = seed == 5 ? 0xFFFFF000u : 0; /* the counter may wrap */
        clockfit_init(&f, hz, .05);
        for (int i = 0; now < 8 * 3600e6; i++) {
            double slope = 1e6 / (hz * (1 + err + 0.0005 * sin(now / 1200e6)));
            if (i % 100 == 99) { /* the processor slept through some interrupts */
                n += (uint32_t)(step * 20), now += slope * step * 20;
                continue;
            }
            n += (uint32_t)step, now += slope * step;
            double late = rnd() % 200 + (rnd() % 10 == 0 ? rnd() % 30000 : 0);
            CHECK(clockfit_add(&f, n, (int64_t)(now + late)), "pair refused");
            clockfit_time(&f, n - 4, &t);
            double off = fabs((double)t - (now - 4 * slope)) / 1000;
            double *max = clockfit_ready(&f) ? &worst : &early;
            *max = off > *max ? off : *max;
            CHECK(clockfit_ready(&f) == (i >= 7), "ready after 8 pairs");
        }
        CHECK(fabs(clockfit_hz(&f) / (hz * (1 + err)) - 1) < .002, "seed %d: rate %.3f", seed, clockfit_hz(&f));
    }
    printf("largest error over 8 hours: %.2f ms, in the first 8 pairs: %.1f ms\n", worst, early);
    CHECK(early < 20, "start");
    CHECK(worst < 5, "light and motion each within 5 ms, so within 10 ms of each other");
    return check_done();
}
