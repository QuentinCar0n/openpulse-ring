/* Decides, once a second, what the light sensor does. In a ring the light takes most of the battery, so this is the battery life.
 * tools/ringcalc calculates with the same numbers. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    DUTY_DARK,       /* no light */
    DUTY_WEAR_CHECK, /* a short look: is there a finger? */
    DUTY_DAY,        /* green */
    DUTY_REST,       /* infrared, for the time between beats. By day too, when the hand is still */
    DUTY_OXYGEN,     /* red and infrared, raw data */
    DUTY_SPORT       /* green without a break */
} duty_mode_t;

typedef struct {
    uint16_t day_every_s, day_window_s;
    uint16_t rest_every_s, rest_window_s;     /* equal = without a break */
    uint16_t oxygen_every_s, oxygen_window_s; /* only at rest. Window 0 = never */
    uint16_t rest_after_s;                    /* so long without movement means rest */
} duty_plan_t;

extern const duty_plan_t duty_rich, duty_normal, duty_saver;

typedef struct {
    bool worn;       /* from the last light seen. While false, only short looks happen */
    bool moving;     /* in this second */
    bool charging;   /* on the charger: no light, whatever else is true */
    bool sport;      /* asked for by the person */
    uint8_t battery; /* percent */
} duty_input_t;

typedef struct {
    duty_plan_t plan;
    uint32_t still, awake;      /* seconds without movement. Movement that adds up while at rest */
    uint32_t day_at, rest_at;   /* seconds into the present period */
    uint32_t oxygen_at, check_at;
    bool resting, moved;
} duty_t;

/* False when a window is longer than its period, or a period is 0 */
bool duty_init(duty_t *d, const duty_plan_t *p);
/* Exactly once a second */
duty_mode_t duty_second(duty_t *d, const duty_input_t *in);
