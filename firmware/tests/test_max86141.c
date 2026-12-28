#include "max86141_sim.h"
#include <stdio.h>
#include <stdlib.h>
#include "check.h"
static double beat(double t) { return 0.5 + 0.5 * sin(2 * M_PI * 1.2 * t); }
static max86141_t d;
static void fresh(int chips) {
    memset(&w, 0, sizeof w);
    w.id = 0x25, w.stuck_reg = -1, w.blood = beat, w.pulse = 0.02, w.ambient = 9000;
    for (int k = 0; k < 2; k++)
        for (int l = 0; l < 3; l++) {
            w.cap[l] = 62;
            for (int i = 0; i < 2; i++)
                for (int ch = 0; ch < 2; ch++)
                    w.gain[k][l][i][ch] = (k == i ? 260 : 90) * (ch ? 0.6 : 1) * (l + 1);
        }
    sim_power(0), sim_power(1);
    memset(&d, 0, sizeof d);
    for (int i = 0; i < 2; i++)
        d.chip[i].bus = (spi_bus_t){sim_xfer, sim_sleep, (void *)(size_t)i};
    (void)chips;
}
static max86141_plan_t sport(void) { /* green left, green right, red, infrared: 16 paths */
    return (max86141_plan_t){.rate = MAX86141_100HZ, .slots = 4,
        .slot = {{0, MAX86141_LED1}, {1, MAX86141_LED1}, {0, MAX86141_LED2}, {0, MAX86141_LED3}},
        .flash = MAX86141_117US, .light_na = {4000, 1500, 1500},
        .start_ma = {20, 10, 5}, .max_ma = {62, 40, 40}, .diode_pf = {100, 8}};
}
/* Noise of the light that the driver settles on, as a part of the pulse. Input 2 gets a tenth of the light of input 1 */
static double settled(double pulse, double wanted, double gain, bool far, float *ma, max86141_flash_t *flash) {
    fresh(1);
    w.noisy = true, w.pulse = 0;
    w.gain[0][2][0][0] = gain * 10, w.gain[0][2][0][1] = gain;
    max86141_init(&d, 1);
    max86141_plan_t p = {.rate = MAX86141_25HZ, .slots = 1, .slot = {{0, MAX86141_LED3}}, .flash = max86141_flash((float)pulse, (float)wanted),
        .far = {false, false, far}, .start_ma = {0, 0, 5}, .max_ma = {0, 0, 62}, .diode_pf = {50, 50}};
    p.light_na[2] = max86141_need(p.flash, (float)pulse, (float)wanted);
    CHECK(max86141_start(&d, &p) == 0, "start");
    max86141_round_t r;
    double n = 0, sum = 0, squares = 0;
    int moves = 0;
    for (int i = 0; i < 300; i++) {
        sim_run(1);
        CHECK(max86141_poll(&d) == 0, "poll");
        while (max86141_take(&d, &r) == 0)
            if (i >= 100 && !r.settling) {
                double v = r.light[0][0][far];
                n++, sum += v, squares += v * v;
            }
        moves += max86141_agc(&d) > 0 && i >= 100;
    }
    CHECK(!moves, "%d changes of the current on a steady finger", moves);
    *ma = max86141_ma(d.pa[0][2]), *flash = p.flash;
    return sqrt(squares / n - sum / n * (sum / n)) / (sum / n) / pulse;
}
static int drain(long *got, uint32_t *next) {
    max86141_round_t r;
    int n = 0;
    while (max86141_take(&d, &r) == MAX86141_OK) {
        CHECK(r.n == *next, "round %u, expected %u", r.n, *next);
        *next = r.n + 1;
        n++;
    }
    *got += n;
    return n;
}
int main(void) {
    max86141_round_t r;
    /* wrong part, dead bus, register that does not keep its value */
    fresh(2);
    w.id = 0x24, sim_power(0), sim_power(1);
    CHECK(max86141_init(&d, 2) == MAX86141_WRONG_CHIP, "one-channel chip must be refused");
    fresh(2);
    CHECK(max86141_init(&d, 2) == 0, "init");
    CHECK(!sim_on(&w.c[0]) && !sim_on(&w.c[1]), "asleep after init");
    CHECK(max86141_poll(&d) == MAX86141_NONE && max86141_take(&d, &r) == MAX86141_NONE, "nothing before start");
    /* plans that must be refused, and nothing may light */
    for (int k = 0; k < 16; k++) {
        max86141_plan_t p = sport();
        if (k == 0) p.slots = 0;
        if (k == 1) p.slots = 7;
        if (k == 2) p.max_ma[0] = 63;
        if (k == 3) p.start_ma[1] = 41;
        if (k == 4) p.slot[0].chip = 2;
        if (k == 5) p.diode_pf[0] = 600;
        if (k == 6) p.rate = (max86141_rate_t)5;
        if (k == 7) p.start_ma[2] = -1;
        if (k == 8) p.max_ma[0] = NAN;
        if (k == 9) p.light_na[1] = 0;
        if (k == 10) p.light_na[0] = MAX86141_MOST_NA + 1;
        if (k == 11) p.light_na[2] = NAN;
        if (k == 12) p.flash = (max86141_flash_t)0;
        if (k == 13) p.flash = (max86141_flash_t)4;
        if (k == 14) p.light_na[0] = -1;
        if (k == 15) p.max_ma[2] = 63;
        CHECK(max86141_start(&d, &p) == MAX86141_BAD_PLAN, "plan %d must be refused", k);
        sim_run(0.2);
        CHECK(!sim_on(&w.c[0]) && w.max_ma == 0, "plan %d: dark", k);
    }
    /* every path carries the light of the right LED, seen by the right input */
    for (int rate = 0; rate <= 3; rate++) {
        if (rate == 2) continue;
        for (int clock = 0; clock < 2; clock++) {
            fresh(2);
            w.pulse = 0;
            CHECK(max86141_init(&d, 2) == 0, "init");
            max86141_plan_t p = sport();
            p.rate = (max86141_rate_t)rate, p.ext_clock = clock;
            CHECK(max86141_start(&d, &p) == 0, "start");
            CHECK(w.c[0].r[0x10] == (clock ? 8 : 7) && w.c[1].r[0x10] == 6, "one master, one follower");
            CHECK(w.c[0].r[0x02] == 0x80 && w.c[1].r[0x02] == 0, "only the master interrupts");
            for (int c = 0; c < 2; c++) { /* worked out by hand from the register pages */
                const uint8_t *g = w.c[c].r;
                CHECK(g[0x15] == 0x15, "bias for 100 and 8 pF: 0x%02X", g[0x15]);
                CHECK(g[0x09] == 64 && g[0x11] == 0x2B && g[0x12] == rate << 3 && g[0x13] == 0xC0 && g[0x0D] == 4, "settings");
                CHECK(g[0x20] == (c ? 0x1A : 0xA1) && g[0x21] == (c ? 0xAA : 0x32) && g[0x22] == 0, "order of the flashes");
            }
            CHECK(!w.master_first, "the follower must wait before the master begins");
            long got = 0;
            for (int i = 0; i < 400; i++) {
                sim_run(max86141_poll_ms(&d) * 1e-3);
                CHECK(max86141_poll(&d) == 0, "poll");
                while (max86141_take(&d, &r) == 0) {
                    got++;
                    for (int s = 0; s < 4; s++)
                        for (int c = 0; c < 2; c++)
                            for (int ch = 0; ch < 2; ch++) {
                                int k = p.slot[s].chip, l = p.slot[s].led - 1;
                                double want = max86141_ma(r.pa[k][l]) * w.gain[k][l][c][ch] / 16384 * 524288;
                                CHECK(fabs(r.light[s][c][ch] - want) < 2, "slot %d chip %d input %d: %u, expected %.0f", s, c, ch, r.light[s][c][ch], want);
                            }
                    CHECK(!r.clipped && !r.settling, "clean");
                }
            }
            CHECK(labs(got - w.rounds) <= 16, "%ld rounds of %ld", got, w.rounds);
            CHECK(!w.both && !w.over && !w.dark_flash, "one LED at a time, under its limit");
            CHECK(w.lit[1][1] == 0 && w.lit[1][2] == 0, "second chip lights green only");
            CHECK(!d.gaps && !w.wrong_frames && !w.late, "%u gaps, %d bad frames, %d late writes", d.gaps, w.wrong_frames, w.late);
        }
    }
    /* the length of the flash reaches both chips, and nothing else in that register moves */
    for (int f = MAX86141_29US; f <= MAX86141_117US; f++) {
        fresh(2);
        max86141_init(&d, 2);
        max86141_plan_t p = sport();
        p.flash = (max86141_flash_t)f;
        CHECK(max86141_start(&d, &p) == 0 && w.c[0].r[0x11] == (0x28 | f) && w.c[1].r[0x11] == (0x28 | f), "flash %d: 0x%02X", f, w.c[0].r[0x11]);
    }
    CHECK(max86141_flash_us(MAX86141_29US) == 29 && max86141_flash_us(MAX86141_59US) == 59 && max86141_flash_us(MAX86141_117US) == 117, "microseconds");
    /* Light for a given noise. The right side is read from the curve on page 8 of the datasheet, away from the points in the driver */
    static const struct { max86141_flash_t f; float pulse, noise, na; } read[] = {
        {MAX86141_29US, .01f, .03f, 743}, {MAX86141_59US, .01f, .03f, 463}, {MAX86141_117US, .01f, .03f, 310}, {MAX86141_29US, .005f, .03f, 2160},
        {MAX86141_117US, .005f, .03f, 693}, {MAX86141_117US, .02f, .03f, 148}, {MAX86141_29US, .005f, .06f, 743}, {MAX86141_59US, .003f, .03f, 2731},
        {MAX86141_117US, .003f, .03f, 1516}, {MAX86141_29US, .02f, .03f, 330}, {MAX86141_29US, .003f, .03f, 9086}, {MAX86141_29US, .1f, .0355f, 54}};
    for (size_t k = 0; k < sizeof read / sizeof *read; k++) {
        float na = max86141_need(read[k].f, read[k].pulse, read[k].noise);
        CHECK(fabsf(na / read[k].na - 1) < 0.09f, "need %zu: %.0f nA, the curve says %.0f", k, (double)na, (double)read[k].na);
    }
    CHECK(max86141_need(MAX86141_29US, .0001f, .03f) == MAX86141_MOST_NA && max86141_need(MAX86141_29US, .003f, .0265f) == MAX86141_MOST_NA && max86141_need(MAX86141_117US, 1, 1) == 30, "ends of the curve");
    CHECK(max86141_need(MAX86141_29US, 0, .03f) == 0 && max86141_need(MAX86141_29US, NAN, .03f) == 0 && max86141_need(MAX86141_29US, .01f, -1) == 0 &&
          max86141_need((max86141_flash_t)0, .01f, .03f) == 0 && max86141_need((max86141_flash_t)4, .01f, .03f) == 0, "nonsense gives no light");
    CHECK(max86141_flash(.01f, .03f) == MAX86141_29US && max86141_flash(.005f, .06f) == MAX86141_29US && max86141_flash(.005f, .03f) == MAX86141_59US &&
          max86141_flash(.002f, .03f) == MAX86141_117US, "the cheapest flash: short for a strong pulse, long for a weak one");
    /* does the light that the driver settles on really give the noise that was asked for? With the noise of the chip simulated */
    static const double pulses[] = {.03, .02, .01, .005, .003};
    for (int k = 0; k < 5; k++)
        for (int far = 0; far < 2; far++) {
            float ma;
            max86141_flash_t f;
            double got = settled(pulses[k], .03, far ? 100 : 20, far, &ma, &f);
            printf("pulse %.1f %%, %s input: %3d us, %4.1f mA, noise %.1f %% of the pulse\n", 100 * pulses[k], far ? "far " : "near", max86141_flash_us(f), (double)ma, 100 * got);
            /* a pulse of 0.3 % at the far input asks for more than fits: the near input is close to its limit first */
            CHECK(got > .018 && got < (far && k == 4 ? .07 : .042), "pulse %g: noise %.3f of the pulse", pulses[k], got);
        }
    /* one chip alone, and all slot counts, with a dark slot */
    for (int chips = 1; chips <= 2; chips++)
        for (int slots = 1; slots <= 6; slots++) {
            fresh(chips);
            CHECK(max86141_init(&d, chips) == 0, "init");
            max86141_plan_t p = sport();
            p.slots = (uint8_t)slots;
            for (int s = 0; s < 6; s++)
                p.slot[s].chip = (uint8_t)(chips == 2 && s % 2), p.slot[s].led = s == 5 ? MAX86141_DARK : (max86141_led_t)(1 + s / 2);
            CHECK(max86141_start(&d, &p) == 0, "start %d chips %d slots", chips, slots);
            long got = 0;
            uint32_t next = 0;
            for (int i = 0; i < 100; i++) {
                sim_run(max86141_poll_ms(&d) * 1e-3 * (0.2 + 1.6 * (rnd() % 100) / 100)); /* a processor that comes early or late */
                CHECK(max86141_poll(&d) == 0, "%d chips %d slots: poll", chips, slots);
                while (max86141_take(&d, &r) == 0) {
                    CHECK(r.n == next++, "order");
                    got++;
                    if (slots == 6)
                        CHECK(r.light[5][0][0] == 0 && r.light[5][chips - 1][1] == 0, "dark slot");
                }
            }
            CHECK(!d.gaps && labs(got - w.rounds) <= 64, "%d chips %d slots: %ld of %ld", chips, slots, got, w.rounds);
            CHECK(!w.both && !w.wrong_frames && !w.late, "clean run");
        }
    /* a late processor, a missed trigger: reported once, then good and in step again */
    for (int k = 0; k < 40; k++) {
        fresh(2);
        max86141_init(&d, 2);
        max86141_plan_t p = sport();
        max86141_start(&d, &p);
        long got = 0;
        uint32_t next = 0;
        for (int i = 0; i < 10; i++)
            sim_run(.08), max86141_poll(&d), drain(&got, &next);
        int e = 0;
        if (k % 2) {
            sim_run(1 + .01 * k);
            e = max86141_poll(&d);
        } else
            for (int j = 0; j < 1; j++) { /* a single missed trigger is enough to put the two chips out of step */
                w.miss_trigger = true;
                sim_run(.0101 + 0.003 * (k % 7));
                e = max86141_poll(&d);
                while (max86141_take(&d, &r) == 0) {}
            }
        CHECK(e == MAX86141_LOST && d.gaps == 1, "case %d: loss reported, got %d", k, e);
        next = 0, got = 0;
        for (int i = 0; i < 20; i++) {
            sim_run(.08);
            CHECK(max86141_poll(&d) == 0, "again");
            drain(&got, &next);
        }
        CHECK(got >= 150, "case %d: %ld rounds after the gap", k, got);
        CHECK(d.gaps == 1, "one gap");
    }
    /* slow transfers: rounds end between any two of them. Nothing may be lost or put on the wrong current */
    for (int k = 0; k < 60; k++) {
        fresh(2);
        max86141_init(&d, 2);
        max86141_plan_t p = sport();
        max86141_start(&d, &p);
        w.spi_s = 0.0002 * (1 + k % 12) + 0.00001 * k;
        long good = 0;
        for (int i = 0; i < 300; i++) {
            sim_run(.03 + .001 * (k % 5));
            CHECK(max86141_poll(&d) == 0, "slow bus %d", k);
            while (max86141_take(&d, &r) == 0) {
                if (r.settling || r.clipped) continue;
                double v = r.light[0][0][0] * 16384.0 / 524288 / max86141_ma(r.pa[0][0]) / w.gain[0][0][0][0];
                CHECK(v > .979 && v < 1.001, "slow bus %d: round %u on the wrong current, %.3f", k, r.n, v);
                good++;
            }
            if (i % 60 == 59) /* the band slips */
                for (int a = 0; a < 2; a++) for (int l = 0; l < 3; l++) for (int c = 0; c < 2; c++) for (int ch = 0; ch < 2; ch++)
                    w.gain[a][l][c][ch] *= i % 120 == 59 ? 3 : 1 / 3.;
            CHECK(max86141_agc(&d) >= 0, "agc");
            if (i % 60 == 59) { /* rounds measured before the slip are not comparable: empty the buffer */
                CHECK(max86141_poll(&d) == 0, "poll after the slip");
                while (max86141_take(&d, &r) == 0) {}
            }
        }
        CHECK(good > 600 && !d.gaps, "slow bus %d: %ld good, %u gaps", k, good, d.gaps);
    }
    /* the current follows the skin, never leaves its limit, and the pulse is right once divided by the current */
    static const double skin[] = {0.02, 0.1, 0.3, 1, 3, 10, 40};
    for (size_t k = 0; k < sizeof skin / sizeof *skin; k++) {
        fresh(2);
        for (int a = 0; a < 2; a++) for (int l = 0; l < 3; l++) for (int i = 0; i < 2; i++) for (int ch = 0; ch < 2; ch++)
            w.gain[a][l][i][ch] *= skin[k];
        w.cap[1] = w.cap[2] = 40.01;
        max86141_init(&d, 2);
        max86141_plan_t p = sport();
        CHECK(max86141_start(&d, &p) == 0, "start");
        int changes = 0, last = 0;
        long checked = 0;
        for (int i = 0; i < 400; i++) {
            sim_run(.08);
            CHECK(max86141_poll(&d) == 0, "poll");
            while (max86141_take(&d, &r) == 0) {
                if (r.settling || r.clipped) continue;
                double ma = max86141_ma(r.pa[0][0]), v = r.light[0][0][0] * 16384.0 / 524288 / ma / w.gain[0][0][0][0];
                CHECK(v > 0.979 && v < 1.001, "skin %g: light per mA off, %.4f", skin[k], v);
                checked++;
            }
            int e = max86141_agc(&d);
            CHECK(e >= 0, "agc");
            if (e) changes++, last = i;
        }
        for (int l = 0; l < 3; l++) { /* as much light as asked for, unless a limit stops it */
            double na = max86141_ma(d.pa[0][l]) * w.gain[0][l][0][0], ask = p.light_na[l];
            bool most = max86141_ma(d.pa[0][l]) > p.max_ma[l] - .3f, least = d.pa[0][l] <= 2;
            CHECK((na > .78 * ask || most) && (na < 1.28 * ask || least), "skin %g, LED %d: %.0f nA, asked for %.0f", skin[k], l + 1, na, ask);
        }
        CHECK(last < 200 && changes < 12, "skin %g: still moving at step %d, %d changes", skin[k], last, changes);
        CHECK(checked > 2500, "skin %g: %ld good rounds", skin[k], checked);
        CHECK(!w.over && !w.both && !d.gaps, "skin %g: %d over the limit", skin[k], w.over);
        printf("skin %5.2f: green %.1f mA, red %.1f, infrared %.1f, after %d changes\n", skin[k], max86141_ma(d.pa[0][0]), max86141_ma(d.pa[0][1]), max86141_ma(d.pa[0][2]), changes);
    }
    /* aim at another light while it runs. The dimmer input leads when that is asked for, but the brighter one never gets too bright */
    fresh(1);
    w.pulse = 0;
    w.gain[0][2][0][0] = 400, w.gain[0][2][0][1] = 40;
    max86141_init(&d, 1);
    max86141_plan_t far = {.rate = MAX86141_25HZ, .slots = 1, .slot = {{0, MAX86141_LED3}}, .flash = MAX86141_29US, .light_na = {0, 0, 750}, .far = {false, false, true},
        .start_ma = {0, 0, 2}, .max_ma = {0, 0, 60}, .diode_pf = {50, 50}};
    CHECK(max86141_start(&d, &far) == 0, "unused LEDs need no target");
    static const struct { float ask; double low, high; } step[] = {{750, 600, 940}, {300, 240, 375}, {1000, 560, 1230}, {5000, 560, 1230}, {200, 160, 250}};
    for (int k = 0; k < 5; k++) {
        CHECK(max86141_aim(&d, MAX86141_LED3, step[k].ask) == 0, "aim");
        int late = 0;
        double bright = 0;
        for (int i = 0; i < 60; i++) {
            sim_run(1), max86141_poll(&d);
            while (max86141_take(&d, &r) == 0)
                bright = i && r.light[0][0][0] > bright ? r.light[0][0][0] : bright;
            late += max86141_agc(&d) > 0 && i > 20;
        }
        double na = max86141_ma(d.pa[0][2]) * 40.0;
        CHECK(na > step[k].low && na < step[k].high && !r.clipped && !late, "asked for %g nA at the far input, got %.0f, %d late changes", (double)step[k].ask, na, late);
        CHECK(bright <= .75 * MAX86141_FULL, "on the way to %g nA the near input reached %.0f %%", (double)step[k].ask, 100 * bright / MAX86141_FULL);
    }
    /* the near input is the limit. The light wanders a little: no changes for that. The ring slips and it gets too bright: less at once */
    fresh(1);
    w.pulse = 0;
    max86141_init(&d, 1);
    far.light_na[2] = 5000, far.start_ma[2] = 4;
    CHECK(max86141_start(&d, &far) == 0, "start");
    for (int slip = 0; slip < 2; slip++) {
        int late = 0;
        double bright = 0;
        for (int i = 0; i < 90; i++) {
            double gain = (slip ? 370 : 240) * (1 + .03 * (i % 3 - 1));
            w.gain[0][2][0][0] = gain, w.gain[0][2][0][1] = gain / 10;
            sim_run(1), max86141_poll(&d);
            while (max86141_take(&d, &r) == 0)
                bright = (!slip || i > 5) && r.light[0][0][0] > bright ? r.light[0][0][0] : bright;
            late += max86141_agc(&d) > 0 && i > 20;
        }
        CHECK(bright <= .75 * MAX86141_FULL, "slip %d: near input reached %.0f %%", slip, 100 * bright / MAX86141_FULL);
        double full = max86141_ma(d.pa[0][2]) * w.gain[0][2][0][0] / MAX86141_FULL_NA;
        CHECK(!late && full > .35 && full < .75, "slip %d: %d changes, near input at %.0f %%", slip, late, 100 * full);
    }
    CHECK(max86141_aim(&d, MAX86141_LED3, 0) == MAX86141_BAD_PLAN && max86141_aim(&d, MAX86141_DARK, 100) == MAX86141_BAD_PLAN && max86141_aim(&d, MAX86141_LED3, NAN) == MAX86141_BAD_PLAN &&
          max86141_aim(&d, (max86141_led_t)4, 100) == MAX86141_BAD_PLAN && d.plan.light_na[2] == 5000, "bad aims change nothing");
    /* the bus fails at every single transfer once: always reported or repaired, and stop always ends in the dark */
    int reported = 0;
    for (int at = 1; at < 700; at++) {
        fresh(2);
        w.fail_in = at;
        int e = max86141_init(&d, 2);
        max86141_plan_t p = sport();
        if (!e) e = max86141_start(&d, &p);
        for (int i = 0; i < 40 && !e; i++) {
            sim_run(.08);
            e = max86141_poll(&d);
            while (max86141_take(&d, &r) == 0) {}
            if (!e) e = max86141_agc(&d), e = e > 0 ? 0 : e;
        }
        reported += e < 0;
        CHECK(e < 0 || w.fail_in > 0, "failed transfer %d was swallowed", at);
        w.fail_in = 0;
        CHECK(max86141_stop(&d) == 0, "stop");
        double before = w.lit[0][0] + w.lit[1][0];
        sim_run(.3);
        CHECK(w.lit[0][0] + w.lit[1][0] == before && !sim_on(&w.c[0]) && !sim_on(&w.c[1]), "transfer %d: dark after stop", at);
    }
    printf("bus faults: %d reported\n", reported);
    for (int reg = 0x09; reg <= 0x2B; reg++) { /* a register that ignores us, where that changes something */
        fresh(2);
        CHECK(max86141_init(&d, 2) == 0, "init");
        uint8_t was = w.c[0].r[reg], was2 = w.c[1].r[reg];
        max86141_plan_t p = sport();
        w.stuck_reg = -1;
        max86141_start(&d, &p);
        bool matters = w.c[0].r[reg] != was || w.c[1].r[reg] != was2;
        fresh(2), max86141_init(&d, 2);
        w.stuck_reg = reg;
        int e = max86141_start(&d, &p);
        CHECK(!matters || e == MAX86141_BUS, "register 0x%02X ignored us and nobody noticed", reg);
    }
    /* a dip in the supply resets a chip in the middle of a recording: noticed at once, then good again with the same settings */
    for (int k = 0; k < 40; k++) {
        fresh(2);
        max86141_init(&d, 2);
        max86141_plan_t p = sport();
        max86141_start(&d, &p);
        long got = 0;
        uint32_t next = 0;
        for (int i = 0; i < 20; i++) {
            sim_run(.08), max86141_poll(&d), drain(&got, &next);
            if (k % 4 >= 2) max86141_agc(&d);
        }
        sim_run(.003 * k);
        uint8_t green = k % 4 >= 2 ? d.next_pa[0][0] : d.pa[0][0];
        sim_power(k % 2);
        sim_run(.02);
        CHECK(max86141_poll(&d) == MAX86141_LOST && d.resets == 1 && d.gaps == 1, "reset %d noticed", k);
        CHECK(w.c[0].r[0x23] == green && w.c[k % 2].r[0x15] == 0x15, "reset %d: settings are back", k);
        got = 0, next = 0;
        for (int i = 0; i < 20; i++) {
            sim_run(.08);
            CHECK(max86141_poll(&d) == 0, "after reset");
            drain(&got, &next);
        }
        CHECK(got >= 150 && d.gaps == 1, "reset %d: %ld rounds afterwards", k, got);
    }
    /* the same dip just after a current was changed: the new current must be on the chip and in the rounds */
    fresh(2);
    max86141_init(&d, 2);
    max86141_plan_t dip = sport();
    max86141_start(&d, &dip);
    int moved = 0;
    for (int i = 0; i < 40 && !moved; i++) {
        sim_run(.08), max86141_poll(&d);
        while (max86141_take(&d, &r) == 0) {}
        moved = max86141_agc(&d);
    }
    CHECK(moved == 1, "the current moves");
    sim_power(0);
    CHECK(max86141_poll(&d) == MAX86141_LOST, "dip noticed");
    sim_run(.08), max86141_poll(&d);
    for (int n = 0; max86141_take(&d, &r) == 0; n++)
        CHECK(r.pa[0][0] == w.c[0].r[0x23] && fabs(r.light[0][0][0] / 32. / (double)max86141_ma(r.pa[0][0]) / w.gain[0][0][0][0] - .99) < .012, "round %d on the wrong current", n);
    /* the data line breaks, but every transfer still "works" */
    for (int k = 0; k < 2; k++) {
        fresh(2);
        max86141_init(&d, 2);
        max86141_plan_t p = sport();
        max86141_start(&d, &p);
        sim_run(.08);
        w.dead = 1, w.dead_as = k ? 0xFF : 0;
        CHECK(max86141_poll(&d) == MAX86141_BUS && !d.running, "dead line %d", k);
        fresh(2);
        w.dead = 1, w.dead_as = k ? 0xFF : 0;
        CHECK(max86141_init(&d, 2) == MAX86141_WRONG_CHIP, "no chip there");
    }
    /* the round that an interrupt announces is the one that has just ended */
    fresh(2);
    max86141_init(&d, 2);
    max86141_plan_t q = sport();
    CHECK(max86141_poll_ms(&d) == 0 && max86141_irq_round(&d) == 0, "no plan yet, no division by zero");
    max86141_start(&d, &q);
    double t0 = w.t;
    for (int i = 0; i < 50; i++) {
        double before = w.irq_t;
        while (w.irq_t == before) sim_run(.0005);
        uint32_t n = max86141_irq_round(&d);
        sim_run(.002 * (i % 20));
        max86141_poll(&d);
        while (max86141_take(&d, &r) == 0) {}
        CHECK(fabs(w.irq_t - t0 - (n + 1) / 99.902) < .001, "interrupt %d belongs to round %u", i, n);
    }
    return check_done();
}
