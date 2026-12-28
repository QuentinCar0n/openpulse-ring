/* Time between heart beats, and how much it changes from beat to beat (RMSSD), from one steady light path at rest.
 * Tested on artificial signals only. Not a medical device. */
#pragma once
#include <stdbool.h>

#define BEATS_SAMPLES 6000 /* one minute at 100 Hz */
#define BEATS_MAX 240

typedef struct {
    float bpm, rmssd_ms;
    int intervals;  /* intervals that were used */
    float kept;     /* 0 to 1: part of all intervals that was good enough to use. Show nothing below about 0.8 */
} hrv_t;

/* light: brightness, falls when blood arrives. n: up to BEATS_SAMPLES. Writes the time of each beat in seconds after the first
 * sample and returns how many it found, or -1 when an argument or a value is unusable */
int beats_find(const float *light, int n, float hz, float *at, int cap);
/* False with fewer than 20 good pairs of neighbouring intervals: about half a minute at rest */
bool beats_hrv(const float *at, int n, hrv_t *out);
/* Size of the pulse: the part of the light that a typical beat takes away, 0.01 = 1 %. Same light as for beats_find(), and the beats that
 * it found. 0 with fewer than three beats. Tells max86141_need() how much light is enough */
float beats_share(const float *light, int n, float hz, const float *at, int count);
