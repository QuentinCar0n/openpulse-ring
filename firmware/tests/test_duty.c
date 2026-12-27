#include "duty.h"
#include "check.h"
#include <stdlib.h>
#include <string.h>
static duty_t d;
static long in[6];
static void count(int seconds, duty_input_t i, int move_every) {
    memset(in, 0, sizeof in);
    for (int s = 0; s < seconds; s++) {
        i.moving = move_every && s % move_every == 0;
        in[duty_second(&d, &i)]++;
    }
}
static long lit(void) { return in[DUTY_DAY] + in[DUTY_REST] + in[DUTY_OXYGEN] + in[DUTY_SPORT] + in[DUTY_WEAR_CHECK]; }
int main(void) {
    const duty_input_t worn = {.worn = true, .battery = 80};
    /* hours a day as in tools/ringcalc: day 15.5 h, sport 0.5 h, night 8 h with a turn every 9 minutes */
    static const struct { const duty_plan_t *p; long day, rest, oxygen; } want[] = {
        {&duty_full, 186 * 30, 25920, 2880}, {&duty_normal, 186 * 30, 27360, 1440}, {&duty_saver, 62 * 30, 14400, 0}};
    for (int k = 0; k < 3; k++) {
        CHECK(duty_init(&d, want[k].p), "init");
        duty_input_t sport = worn;
        sport.sport = true;
        count(1800, sport, 1);
        CHECK(in[DUTY_SPORT] == 1800, "sport without a break");
        count(55800, worn, 5);
        CHECK(in[DUTY_DAY] == want[k].day && lit() == in[DUTY_DAY], "plan %d day: %ld", k, in[DUTY_DAY]);
        count(28800 + 600, worn, 0);
        CHECK(labs(in[DUTY_REST] - want[k].rest) <= 30 && labs(in[DUTY_OXYGEN] - want[k].oxygen) <= 60, "plan %d night: %ld %ld", k, in[DUTY_REST], in[DUTY_OXYGEN]);
        CHECK(in[DUTY_DAY] <= 60, "day light at night: %ld", in[DUTY_DAY]);
        count(28800, worn, 540);
        CHECK(!in[DUTY_DAY], "turning over does not end the night");
        count(70, worn, 1), count(300, worn, 5);
        CHECK(!in[DUTY_REST] && in[DUTY_DAY] > 0, "getting up does");
    }
    /* dark means dark */
    for (int k = 0; k < 2; k++) {
        duty_init(&d, &duty_full);
        duty_input_t i = {.worn = true, .sport = true, .charging = k == 0, .battery = k == 0 ? 80 : 5};
        count(5000, i, 7);
        CHECK(!lit(), k ? "empty battery" : "on the charger");
    }
    /* low battery: the saving plan takes over by itself */
    duty_init(&d, &duty_full);
    duty_input_t low = worn;
    low.battery = 15;
    count(9000, low, 5);
    CHECK(in[DUTY_DAY] == 300, "low battery: %ld", in[DUTY_DAY]);
    /* on a table: dark for ever. In a pocket: one look a minute at most */
    duty_init(&d, &duty_full);
    duty_input_t off = {.battery = 80, .sport = true};
    count(100000, off, 0);
    CHECK(!lit(), "on a table");
    count(6000, off, 3);
    CHECK(in[DUTY_WEAR_CHECK] == 100 && lit() == 100, "in a pocket: %ld", in[DUTY_WEAR_CHECK]);
    count(5000, off, 0);
    CHECK(lit() <= 1, "back on the table: %ld", lit());
    /* wrong plans */
    duty_plan_t p = duty_full;
    p.day_every_s = 20;
    CHECK(!duty_init(&d, &p), "window longer than period");
    p = duty_full, p.rest_window_s = 61;
    CHECK(!duty_init(&d, &p), "rest window");
    p = duty_full, p.oxygen_window_s = 601;
    CHECK(!duty_init(&d, &p), "oxygen window");
    p = duty_saver, p.oxygen_every_s = 0;
    CHECK(!duty_init(&d, &p), "period 0");
    return check_done();
}
