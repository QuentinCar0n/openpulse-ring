/* Simple heart rate from many light paths, for a live view and as the bar that a trained model has to beat.
 * It looks for a rhythm shared by the paths and doubts itself when the wrist moves in the same rhythm. It does not remove
 * movement noise, and nobody has tested it on people. Not a medical device. */
#pragma once
#include <stdbool.h>

#define PULSE_HZ 25
#define PULSE_WINDOW 200 /* 8 s */
#define PULSE_PATHS 16

typedef struct {
    float light[PULSE_PATHS][PULSE_WINDOW], motion[PULSE_WINDOW];
    int paths, next, count;
} pulse_t;

/* paths: 1 to PULSE_PATHS. False otherwise */
bool pulse_init(pulse_t *p, int paths);
/* 25 times a second. light: one value per path, divided by the LED current when that changes. g: acceleration on three axes in g.
 * False when a value is not a number: the window then starts over */
bool pulse_push(pulse_t *p, const float *light, const float g[3]);
/* False while the window is filling, or without any rhythm. confidence: 0 to 1. Show nothing below about 0.5 */
bool pulse_read(const pulse_t *p, float *bpm, float *confidence);
