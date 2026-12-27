#include "tmp119_sim.h"
#include "check.h"
static tmp119_t d;
static void fresh(void) {
    memset(&k9, 0, sizeof k9);
    k9.t = 1, k9.id = 0x2117, k9.celsius = 33.12;
    tsim_power();
    d = (tmp119_t){.bus = {tsim_xfer, tsim_sleep, 0}, .addr = 0x48};
}
int main(void) {
    int16_t c = 777;
    for (int k = 0; k < 4; k++) {
        static const uint16_t id[] = {0x0117, 0x2117, 0x0116, 0xFFFF};
        fresh(), k9.id = id[k];
        CHECK(tmp119_init(&d) == (k < 2 ? 0 : TMP119_WRONG_CHIP), "id %04X", id[k]);
    }
    fresh(), k9.gone = true;
    CHECK(tmp119_init(&d) == TMP119_BUS, "nobody there");
    fresh(), k9.stuck = true;
    CHECK(tmp119_init(&d) == TMP119_BUS, "settings do not stick");
    fresh();
    CHECK(!tmp119_init(&d) && (k9.cfg & 0x0C00) == 0x0400, "asleep after init");
    k9.t += 10, tsim_tick();
    CHECK(tmp119_read(&d, &c) == TMP119_NONE && c == 777 && !k9.conversions, "nothing without begin");
    for (double x = -40; x <= 125; x += 0.37) {
        k9.celsius = x;
        CHECK(!tmp119_begin(&d), "begin");
        CHECK(tmp119_read(&d, &c) == TMP119_NONE, "too early");
        k9.t += TMP119_MS * 1e-3;
        CHECK(!tmp119_read(&d, &c) && fabs(c / 100.0 - x) < 0.0095, "%.2f gives %d", x, c);
        CHECK(tmp119_read(&d, &c) == TMP119_NONE, "one value for one order");
    }
    CHECK(k9.conversions == 446 && !k9.wrong_frames, "one conversion for each value: %d", k9.conversions);
    /* it loses power between order and answer: no old or empty value may come out, and the next order works */
    for (int late = 0; late < 2; late++) {
        fresh(), tmp119_init(&d), tmp119_begin(&d);
        tsim_power(), k9.t += late ? 2 : 0.05, c = 777;
        CHECK(tmp119_read(&d, &c) == TMP119_BUS && c == 777, "loss of power");
        CHECK(!tmp119_begin(&d), "again");
        k9.t += .14;
        CHECK(!tmp119_read(&d, &c) && c == 3312, "good again: %d", c);
    }
    fresh(), tmp119_init(&d), tmp119_begin(&d), k9.t += .14, tsim_tick(), k9.result = 0x8000, c = 777;
    CHECK(tmp119_read(&d, &c) == TMP119_BUS && c == 777, "the value that means nothing measured");
    fresh(), tmp119_init(&d), tmp119_begin(&d), k9.t += .14, tsim_tick(), k9.cfg = 0xFFFF;
    CHECK(tmp119_read(&d, &c) == TMP119_BUS && c == 777, "a data line that is stuck high");
    for (int at = 1; at < 9; at++) {
        fresh(), k9.fail_in = at, c = 777;
        int e = tmp119_init(&d);
        if (!e) e = tmp119_begin(&d);
        k9.t += .14;
        if (!e) e = tmp119_read(&d, &c);
        CHECK(at < 8 ? e == TMP119_BUS && c == 777 : !e, "failed transfer %d", at);
        k9.fail_in = 0;
        CHECK(tmp119_read(&d, &c) == TMP119_NONE, "after a failure only a new order gives a value");
        CHECK(!tmp119_begin(&d), "begin after a failure");
        k9.t += .14;
        CHECK(!tmp119_read(&d, &c), "read after a failure");
    }
    return check_done();
}
