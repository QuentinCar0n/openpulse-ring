/* Puts samples of a chip with its own clock on the clock of the processor.
 *
 * Each sensor counts samples with its own oscillator, which is off by up to a few percent and drifts with temperature. Every
 * interrupt gives one pair: "sample 1234 ended at 56.789 s". An interrupt can be noted late, never early, so the fit follows the
 * early edge of the recent pairs and ignores late ones. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define CLOCKFIT_PAIRS 48

typedef struct {
    double nominal;                /* microseconds per sample */
    double tolerance;              /* largest accepted error of the sensor clock, for example 0.05 */
    uint32_t n[CLOCKFIT_PAIRS];
    int64_t t[CLOCKFIT_PAIRS];
    int count, next;
    double slope, base;            /* time = t0 + base + slope * (sample - n0) */
    uint32_t n0;
    int64_t t0;
} clockfit_t;

/* hz: rate promised by the datasheet. Call again after every gap, because sample numbers start over. False if a value is unusable */
bool clockfit_init(clockfit_t *f, double hz, double tolerance);
/* False when the pair goes backwards or does not fit the promised rate. Such a pair is not used */
bool clockfit_add(clockfit_t *f, uint32_t sample, int64_t time_us);
/* Time at the end of a sample. False before the first pair */
bool clockfit_time(const clockfit_t *f, uint32_t sample, int64_t *time_us);
/* False for the first 8 pairs. Until then the promised rate is used and times can be tens of milliseconds off */
bool clockfit_ready(const clockfit_t *f);
double clockfit_hz(const clockfit_t *f); /* measured rate */
