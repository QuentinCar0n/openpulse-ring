#include "duty.h"
#include <string.h>

enum { CHECK_EVERY = 60, WAKE_AFTER = 60, LOW = 15, EMPTY = 5 };

const duty_plan_t duty_rich = {300, 30, 60, 60, 600, 90, 600};
const duty_plan_t duty_normal = {300, 30, 60, 60, 1200, 60, 600};
const duty_plan_t duty_saver = {900, 30, 600, 300, 600, 0, 600}; /* five minutes on, five off */

bool duty_init(duty_t *d, const duty_plan_t *p) {
    memset(d, 0, sizeof *d);
    d->plan = *p;
    return p->day_every_s && p->rest_every_s && p->oxygen_every_s && p->day_window_s <= p->day_every_s && p->rest_window_s <= p->rest_every_s &&
           p->oxygen_window_s <= p->oxygen_every_s;
}
static bool in_window(uint32_t *at, uint16_t every, uint16_t window) {
    bool on = *at < window;
    *at = (*at + 1) % every;
    return on;
}
duty_mode_t duty_second(duty_t *d, const duty_input_t *in) {
    const duty_plan_t *p = in->battery <= LOW ? &duty_saver : &d->plan;
    d->moved |= in->moving;
    d->still = in->moving ? 0 : d->still + 1;
    /* A sleeper turns over now and then. Only movement that adds up to a minute, with quiet seconds taken off, ends the rest */
    d->awake = in->moving ? d->awake + 1 : d->awake - (d->awake > 0);
    if (!d->resting && d->still >= p->rest_after_s)
        d->resting = true, d->awake = 0, d->rest_at = d->oxygen_at = 0;
    if (d->resting && d->awake >= WAKE_AFTER)
        d->resting = false, d->day_at = 0;

    if (in->charging || in->battery <= EMPTY)
        return DUTY_DARK;
    if (!in->worn) { /* a ring on a table never moves, so it never lights up */
        bool look = d->check_at == 0 && d->moved;
        d->check_at = look ? CHECK_EVERY - 1 : d->check_at - (d->check_at > 0);
        d->moved = d->moved && !look;
        d->day_at = d->rest_at = d->oxygen_at = 0;
        return look ? DUTY_WEAR_CHECK : DUTY_DARK;
    }
    if (in->sport)
        return DUTY_SPORT;
    if (!d->resting)
        return in_window(&d->day_at, p->day_every_s, p->day_window_s) ? DUTY_DAY : DUTY_DARK;
    bool oxygen = in_window(&d->oxygen_at, p->oxygen_every_s, p->oxygen_window_s), rest = in_window(&d->rest_at, p->rest_every_s, p->rest_window_s);
    return oxygen ? DUTY_OXYGEN : rest ? DUTY_REST : DUTY_DARK;
}
