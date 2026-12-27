#include "clockfit.h"
#include <string.h>

enum { ENOUGH = 8 }; /* below this many pairs the promised rate is better than a measured one */

bool clockfit_init(clockfit_t *f, double hz, double tolerance) {
    memset(f, 0, sizeof *f);
    if (!(hz > 0 && hz < 1e6 && tolerance > 0 && tolerance < 0.5))
        return false;
    f->nominal = f->slope = 1e6 / hz;
    f->tolerance = tolerance;
    return true;
}
static double off(const clockfit_t *f, int i) { /* how late pair i is against the line */
    return (double)(f->t[i] - f->t0) - f->base - f->slope * (double)(int32_t)(f->n[i] - f->n0);
}
/* Too early to measure the rate. Lean on the last two pairs only: over older ones a wrong rate adds up to a large error. */
static void base_from_last_two(clockfit_t *f, int last) {
    double before = f->count > 1 ? off(f, (last + CLOCKFIT_PAIRS - 1) % CLOCKFIT_PAIRS) : 0;
    f->base += before < 0 ? before : 0;
}
static void fit(clockfit_t *f) {
    int last = (f->next + CLOCKFIT_PAIRS - 1) % CLOCKFIT_PAIRS;
    f->n0 = f->n[last];
    f->t0 = f->t[last];
    f->base = 0;
    if (f->count < ENOUGH) {
        f->slope = f->nominal;
        base_from_last_two(f, last);
        return;
    }
    bool use[CLOCKFIT_PAIRS];
    for (int i = 0; i < f->count; i++)
        use[i] = true;
    for (int round = 0; round < 5; round++) {
        double sn = 0, st = 0, snn = 0, snt = 0, k = 0;
        for (int i = 0; i < f->count; i++)
            if (use[i]) {
                double n = (double)(int32_t)(f->n[i] - f->n0), t = (double)(f->t[i] - f->t0);
                sn += n, st += t, snn += n * n, snt += n * t, k++;
            }
        double det = k * snn - sn * sn;
        if (k < 3 || det <= 0)
            break;
        double slope = (k * snt - sn * st) / det, low = f->nominal * (1 - f->tolerance), high = f->nominal * (1 + f->tolerance);
        f->slope = slope < low ? low : slope > high ? high : slope;
        f->base = (st - f->slope * sn) / k;
        double mean = 0;
        for (int i = 0; i < f->count; i++)
            if (use[i])
                mean += off(f, i) > 0 ? off(f, i) : 0;
        mean /= k;
        for (int i = 0; i < f->count; i++) /* drop the late ones and look again */
            use[i] = use[i] && off(f, i) <= mean;
    }
}
bool clockfit_add(clockfit_t *f, uint32_t sample, int64_t time_us) {
    if (!(f->nominal > 0))
        return false;
    if (f->count) {
        int last = (f->next + CLOCKFIT_PAIRS - 1) % CLOCKFIT_PAIRS;
        int64_t dt = time_us - f->t[last];
        int32_t dn = (int32_t)(sample - f->n[last]);
        /* the last pair may itself be late, which makes this step look short: allow one second for that */
        if (dn <= 0 || dt <= 0 || (double)dt + 1e6 < dn * f->nominal * (1 - f->tolerance))
            return false;
    }
    f->n[f->next] = sample;
    f->t[f->next] = time_us;
    f->next = (f->next + 1) % CLOCKFIT_PAIRS;
    f->count += f->count < CLOCKFIT_PAIRS;
    fit(f);
    return true;
}
bool clockfit_time(const clockfit_t *f, uint32_t sample, int64_t *time_us) {
    if (!f->count)
        return false;
    *time_us = f->t0 + (int64_t)(f->base + f->slope * (double)(int32_t)(sample - f->n0));
    return true;
}
bool clockfit_ready(const clockfit_t *f) { return f->count >= ENOUGH; }
double clockfit_hz(const clockfit_t *f) { return f->slope > 0 ? 1e6 / f->slope : 0; }
