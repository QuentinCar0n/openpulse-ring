#include "beats.h"
#include "check.h"
#include "heart.h"
#include <stdlib.h>
static float x[BEATS_SAMPLES + 1], at[BEATS_MAX];
static heart_t h;
/* noise: root mean square, against a pulse of 1 */
static int make(double hz, double seconds, double noise) {
    int n = (int)(hz * seconds);
    for (int i = 0; i < n; i++) {
        double t = i / hz;
        x[i] = (float)(50000 * (1 - 0.01 * heart_blood(&h, t) - 0.01 * noise * heart_gauss() + 0.02 * sin(2 * M_PI * 0.2 * t)));
    }
    return n;
}
int main(void) {
    hrv_t v;
    rnd_seed(4);
    /* known beats come back, at every sampling rate */
    printf("simulated: error of RMSSD in ms, typical (root mean square) and largest, 40 minutes each\n");
    static const double rates[] = {25, 50, 100}, limit_clean[] = {0.6, 0.3, 0.3}, limit_noisy[] = {1.6, 1.6, 3.6};
    for (int k = 0; k < 3; k++)
        for (int noisy = 0; noisy < 2; noisy++) {
            double worst = 0, squares = 0;
            for (int run = 0; run < 40; run++) {
                heart_make(&h, 0.7 + 0.015 * run, 0.01 + 0.001 * run, 0.005 + 0.001 * (run % 7));
                int n = make(rates[k], 60, noisy ? 0.03 : 0), found = beats_find(x, n, (float)rates[k], at, BEATS_MAX);
                CHECK(beats_hrv(at, found, &v), "%g Hz run %d: %d beats", rates[k], run, found);
                CHECK(fabs((double)v.bpm - heart_bpm(&h, 60)) < 0.5 && v.kept > 0.9f, "%g Hz run %d: rate %.2f kept %.2f", rates[k], run, (double)v.bpm, (double)v.kept);
                for (int i = 2; i + 2 < found; i++) { /* always the same place on the wave */
                    double near = 9;
                    for (int j = 0; j < h.n; j++) near = fmin(near, fabs((double)at[i] - h.at[j] - 0.145));
                    CHECK(near < 0.03, "%g Hz run %d: beat %d is %.3f s off", rates[k], run, i, near);
                }
                double e = fabs((double)v.rmssd_ms - heart_rmssd_ms(&h, 59.7));
                squares += e * e, worst = fmax(worst, e);
            }
            printf("  %3.0f Hz, noise %d %% of the pulse: %.2f, %.2f\n", rates[k], noisy ? 3 : 0, sqrt(squares / 40), worst);
            CHECK(sqrt(squares / 40) < (noisy ? limit_noisy : limit_clean)[k], "%g Hz: RMSSD", rates[k]);
        }
    /* a steady heart has almost no variation, whatever the rate does to the timing */
    heart_make(&h, 0.913, 0, 0);
    int n = make(50, 60, 0), found = beats_find(x, n, 50, at, BEATS_MAX);
    CHECK(beats_hrv(at, found, &v) && v.rmssd_ms < 1.5f && fabsf(v.bpm - 65.72f) < 0.1f, "steady: %.2f ms %.2f", (double)v.rmssd_ms, (double)v.bpm);
    /* a missing and an extra beat are left out, not averaged in */
    for (int extra = 0; extra < 2; extra++) {
        float y[70];
        int c = 0;
        for (int i = 0; i < 60; i++) {
            if (!extra && i == 30) continue;
            y[c++] = 0.9f * (float)i;
            if (extra && i == 30) y[c++] = 0.9f * 30.4f;
        }
        CHECK(beats_hrv(y, c, &v) && v.rmssd_ms < 0.1f && fabsf(v.bpm - 66.67f) < 0.1f && v.kept < 1 && v.kept > 0.9f, "%s beat: %.2f ms kept %.2f", extra ? "extra" : "missing", (double)v.rmssd_ms, (double)v.kept);
    }
    /* a small wave just before the beat, as in some fingers: the beat is timed, not the small wave */
    n = 3000;
    for (int i = 0; i < n; i++) {
        double p = fmod(i / 50.0, 0.9);
        x[i] = (float)(50000 - 400 * exp(-pow((p - 0.20) / 0.05, 2)) - 500 * exp(-pow((p - 0.42) / 0.06, 2)));
    }
    found = beats_find(x, n, 50, at, BEATS_MAX);
    CHECK(found == 66 || found == 67, "double wave: %d beats", found);
    for (int i = 0; i < found; i++) CHECK(fabs(fmod((double)at[i], 0.9) - 0.375) < 0.03, "double wave: beat %d at %.3f", i, fmod((double)at[i], 0.9));
    /* size of the pulse: known, with noise and with slow breathing, at every sampling rate */
    for (int k = 0; k < 3; k++)
        for (int run = 0; run < 12; run++) {
            double hz_ = rates[k], size = 0.003 * pow(10, run / 11.0), noise = run % 2 ? 0.05 : 0;
            heart_make(&h, 0.7 + 0.03 * run, 0.03, 0.01);
            int m = (int)(60 * hz_);
            for (int i = 0; i < m; i++)
                x[i] = (float)(20000 * (1 - size * heart_blood(&h, i / hz_) - size * noise * heart_gauss() + 0.01 * sin(2 * M_PI * 0.2 * i / hz_)));
            int b = beats_find(x, m, (float)hz_, at, BEATS_MAX);
            float share = beats_share(x, m, (float)hz_, at, b);
            CHECK(fabs((double)share / size - 1) < 0.17, "%g Hz: pulse of %.2f %%, found %.2f", hz_, 100 * size, 100 * (double)share);
        }
    CHECK(beats_share(x, 3000, 50, at, 2) == 0 && beats_share(x, 3000, 50, at, 0) == 0 && beats_share(x, 3000, 50, at, -1) == 0, "no beats, no size");
    { /* beats at both ends: nothing outside the window is read */
        static const float when[5] = {0, 0.01f, 1, 1.9f, 1.97f};
        float *tight = malloc(100 * sizeof *tight), *ends = malloc(sizeof when); /* exact sizes: the checkers see every step too far */
        for (int i = 0; i < 5; i++) ends[i] = when[i];
        for (int i = 0; i < 100; i++) tight[i] = 1000 - (float)(i % 50);
        CHECK(fabsf(beats_share(tight, 100, 50, ends, 5) - 0.0115f) < 0.012f, "ends");
        for (int i = 0; i < 100; i++) tight[i] = 0;
        CHECK(beats_share(tight, 100, 50, ends, 5) == 0, "dark");
        for (int i = 0; i < 100; i++) tight[i] = -1 - (float)(i % 50);
        CHECK(beats_share(tight, 100, 50, ends, 5) == 0, "less than dark");
        float *inside = malloc(3 * sizeof *inside); /* the last beat is far from the end of the light, so only the end of the list stops the search */
        inside[0] = 0.3f, inside[1] = 0.9f, inside[2] = 1.4f;
        for (int i = 0; i < 100; i++) tight[i] = 1000 - (float)(i % 50);
        CHECK(beats_share(tight, 100, 50, inside, 3) > 0, "three beats");
        free(inside);
        free(tight);
        free(ends);
    }
    /* light that changes once is not a heart */
    for (int i = 0; i < n; i++) x[i] = i < 1500 ? 50000 : 40000;
    CHECK(beats_find(x, n, 50, at, BEATS_MAX) == 0, "one step");
    /* every third beat is missing: too few real neighbours. Beats that come too fast are not beats */
    float *exact = malloc(41 * sizeof *exact); /* exact sizes, so that reading past the end is caught */
    for (int i = 0; i < 41; i++) exact[i] = 0.9f * (float)(i + i / 3);
    CHECK(!beats_hrv(exact, 41, &v), "too few neighbours");
    for (int i = 0; i < 41; i++) exact[i] = 0.2f * (float)i;
    CHECK(!beats_hrv(exact, 41, &v) && v.intervals == 0, "300 a minute");
    for (int i = 0; i < 41; i++) exact[i] = 0.9f * (float)i;
    CHECK(beats_hrv(exact, 41, &v) && v.intervals == 40 && v.kept == 1, "all good");
    free(exact);
    exact = malloc(3 * sizeof *exact);
    exact[0] = 0, exact[1] = 1, exact[2] = 2;
    CHECK(!beats_hrv(exact, 3, &v), "three beats");
    free(exact);
    /* no pulse: noise alone must not look like a clean heart */
    int fooled = 0;
    for (int run = 0; run < 200; run++) {
        for (int i = 0; i < 3000; i++) x[i] = (float)(50000 + 500 * heart_random());
        found = beats_find(x, 3000, 50, at, BEATS_MAX);
        fooled += beats_hrv(at, found, &v) && v.kept > 0.8f;
    }
    CHECK(fooled == 0, "noise taken for a heart %d times", fooled);
    for (int i = 0; i < 3000; i++) x[i] = 5000;
    CHECK(beats_find(x, 3000, 50, at, BEATS_MAX) == 0, "flat light");
    /* arguments */
    x[70] = NAN;
    CHECK(beats_find(x, 3000, 50, at, BEATS_MAX) == -1, "not a number");
    heart_make(&h, 0.9, 0, 0), n = make(50, 60, 0);
    CHECK(beats_find(x, n, 10, at, BEATS_MAX) == -1 && beats_find(x, n, 300, at, BEATS_MAX) == -1 && beats_find(x, n, NAN, at, BEATS_MAX) == -1 &&
          beats_find(x, 199, 50, at, BEATS_MAX) == -1 && beats_find(x, BEATS_SAMPLES + 1, 50, at, BEATS_MAX) == -1 && beats_find(x, n, 50, at, 0) == -1, "arguments");
    float *small = malloc(5 * sizeof *small); /* exact size, so that writing past the end is caught */
    CHECK(beats_find(x, n, 50, small, 5) == 5, "full list");
    free(small);
    for (int i = 0; i < 30; i++) at[i] = 0.9f * (float)i;
    CHECK(!beats_hrv(at, 21, &v) && beats_hrv(at, 22, &v), "too few beats");
    CHECK(!beats_hrv(at, 0, &v) && v.bpm == 0, "no beats");
    return check_done();
}
