/* The ratio behind every oxygen reading: how strongly red light pulses compared with infrared.
 * This is NOT an oxygen level. Turning the ratio into a percentage needs a table that is measured on people, for this ring, with this
 * window and these LEDs, in a laboratory. Nobody has done that, so this code gives no percentage. Not a medical device. */
#pragma once
#include <stdbool.h>

typedef struct {
    float ratio;   /* (pulse / steady light) of red, divided by the same of infrared */
    float quality; /* 0 to 1: how much the two colours move together. Movement and noise lower it. Use nothing below about 0.9 */
} oxygen_t;

/* n samples of both colours, taken together: 4 to 60 s at 20 Hz or more. Light divided by the LED current.
 * False when a value is unusable or there is no pulse */
bool oxygen_ratio(const float *red, const float *ir, int n, float hz, oxygen_t *out);
