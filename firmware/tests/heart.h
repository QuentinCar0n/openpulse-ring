/* An artificial heart with known beat times, for tests. A real pulse is less tidy */
#pragma once
#include "rnd.h"
#include <math.h>
typedef struct {
    double at[400];
    int n;
} heart_t;
static inline double heart_random(void) { return 2.0 * rnd() / RND_MAX - 1; }
/* spread of 1, root mean square */
static inline double heart_gauss(void) {
    double t = 0;
    for (int i = 0; i < 12; i++) t += (double)rnd() / RND_MAX;
    return t - 6;
}
/* mean interval, change with breathing, change at random: seconds */
static inline void heart_make(heart_t *h, double mean, double breath, double noise) {
    double t = 0.2;
    for (h->n = 0; h->n < 400; h->n++) {
        h->at[h->n] = t;
        t += mean + breath * sin(2 * M_PI * 0.25 * t) + noise * heart_random();
    }
}
static inline double heart_rmssd_ms(const heart_t *h, double until) {
    double sum = 0;
    int k = 0;
    for (int i = 0; i + 2 < h->n && h->at[i + 2] < until; i++, k++) {
        double d = h->at[i + 2] - 2 * h->at[i + 1] + h->at[i];
        sum += d * d;
    }
    return 1000 * sqrt(sum / k);
}
static inline double heart_bpm(const heart_t *h, double until) {
    int i = 0;
    while (h->at[i + 1] < until) i++;
    return 60 * i / (h->at[i] - h->at[0]);
}
/* Blood in the finger, 0 to about 1: a quick rise after each beat, a slow way down with a second small wave */
static inline double heart_blood(const heart_t *h, double t) {
    double sum = 0;
    for (int i = 0; i < h->n && h->at[i] < t; i++) {
        double x = t - h->at[i];
        if (x < 2)
            sum += exp(-pow((x - 0.20) / 0.075, 2)) + 0.45 * exp(-pow((x - 0.42) / 0.12, 2));
    }
    return sum;
}
