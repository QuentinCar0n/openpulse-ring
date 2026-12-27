#include "lis2dux12_sim.h"
#include "check.h"
static lis2dux12_t d;
static lis2dux12_sample_t s;
static void wave(double t, double g[3]) { g[0] = 0.5 * sin(t), g[1] = -0.25 * cos(3 * t), g[2] = 1; }
static void fresh(void) {
    memset(&m, 0, sizeof m), memset(&d, 0, sizeof d);
    m.id = 0x47, m.stuck_reg = -1, m.g = wave;
    msim_power();
    d.bus = (spi_bus_t){msim_xfer, msim_sleep, 0};
}
static long drain(uint32_t *next) {
    long n = 0;
    while (!lis2dux12_take(&d, &s)) {
        CHECK(s.n == (*next)++, "sample %u out of order", s.n);
        n++;
    }
    return n;
}
int main(void) {
    fresh(), m.id = 0x44, msim_power();
    CHECK(lis2dux12_init(&d) == LIS2DUX12_WRONG_CHIP, "another chip must be refused");
    for (int k = 0; k < 2; k++) {
        fresh(), m.dead = true, m.dead_as = k ? 0xFF : 0;
        CHECK(lis2dux12_init(&d) == LIS2DUX12_WRONG_CHIP, "no chip there");
    }
    fresh(), m.never_ready = true;
    CHECK(lis2dux12_init(&d) == LIS2DUX12_BUS, "a reset that never ends must not hang us");
    fresh();
    CHECK(m.deep && !lis2dux12_init(&d) && !m.deep && !m.wrong_frames, "init wakes it");
    CHECK(lis2dux12_poll(&d) == LIS2DUX12_NONE && lis2dux12_take(&d, &s) == LIS2DUX12_NONE, "nothing before start");
    for (int rate = -1; rate < 16; rate++) {
        bool ok = rate == 3 || rate == 6 || rate == 7 || rate == 8;
        CHECK(lis2dux12_start(&d, (lis2dux12_rate_t)rate, LIS2DUX12_4G) == (ok ? 0 : LIS2DUX12_BAD_PLAN) && (ok || !m.r[0x14]), "rate %d", rate);
    }
    CHECK(lis2dux12_start(&d, LIS2DUX12_50HZ, (lis2dux12_range_t)4) == LIS2DUX12_BAD_PLAN && !m.r[0x14], "bad range");
    /* a processor that restarted finds the chip still measuring */
    lis2dux12_start(&d, LIS2DUX12_50HZ, LIS2DUX12_4G), msim_run(1);
    CHECK(!lis2dux12_init(&d) && !m.r[0x14], "init on a chip that is awake");
    /* off, and back */
    CHECK(!lis2dux12_off(&d) && m.deep && !lis2dux12_init(&d) && !m.deep, "off and on");
    /* right values, right order, right interrupt, for every setting */
    static const int rates[] = {3, 6, 7, 8};
    for (int k = 0; k < 4; k++)
        for (int range = 0; range < 4; range++) {
            int rate = rates[k];
            fresh(), m.fast = 0.013;
            lis2dux12_init(&d);
            CHECK(!lis2dux12_start(&d, (lis2dux12_rate_t)rate, (lis2dux12_range_t)range), "start");
            CHECK(m.r[0x14] == (rate << 4 | (rate == 3 ? 0 : 4) | range) && m.r[0x15] == 6 && m.r[0x16] == (0x80 | 32) && m.r[0x11] == 0x20 && m.r[0x12] == 0 && m.r[0x13] == 0x28 && m.r[0x10] == 0x10, "settings");
            double t0 = m.t, hz = msim_hz();
            CHECK(fabs(hz / (double)lis2dux12_hz((lis2dux12_rate_t)rate) - 1.013) < 1e-6, "rate table");
            CHECK(lis2dux12_poll_ms(&d) == (int)(32000 / lis2dux12_hz((lis2dux12_rate_t)rate)), "time between interrupts");
            uint32_t next = 0;
            for (int i = 0; i < 100; i++) {
                double before = m.irq_t;
                while (m.irq_t == before) msim_run(.0005);
                uint32_t n = lis2dux12_irq_sample(&d);
                CHECK(fabs(m.irq_t - t0 - (n + 1) / hz) < 1e-6, "interrupt belongs to sample %u", n);
                msim_run(.005 * (i % 9));
                CHECK(!lis2dux12_poll(&d), "poll");
                while (!lis2dux12_take(&d, &s)) {
                    double g[3];
                    wave(t0 + (s.n + 1) / hz, g);
                    CHECK(s.n == next, "order");
                    next++;
                    for (int a = 0; a < 3; a++)
                        CHECK(fabs(s.xyz[a] * (double)lis2dux12_mg((lis2dux12_range_t)range) - 1000 * g[a]) < 0.3, "axis %d", a);
                }
            }
            CHECK(next >= 3200 && !d.gaps && !m.wrong_frames && !m.late, "clean run");
        }
    /* nobody takes the samples, full FIFO, words of another kind, loss of power: one gap each, then good again */
    for (int k = 0; k < 4; k++) {
        fresh();
        lis2dux12_init(&d), lis2dux12_start(&d, LIS2DUX12_50HZ, LIS2DUX12_8G);
        uint32_t next = 0;
        msim_run(1), lis2dux12_poll(&d);
        if (k) drain(&next);
        if (k == 0) msim_run(2);
        if (k == 1) msim_run(3);
        if (k == 2) m.foreign = 1, msim_run(.5);
        if (k == 3) msim_power(), msim_run(.5);
        CHECK(lis2dux12_poll(&d) == LIS2DUX12_LOST && d.gaps == 1 && d.resets == (k == 3), "case %d reported", k);
        next = 0;
        long got = 0;
        for (int i = 0; i < 20; i++) {
            msim_run(.5);
            CHECK(!lis2dux12_poll(&d), "case %d: good again", k);
            got += drain(&next);
        }
        CHECK(got >= 490 && d.gaps == 1 && !m.late, "case %d: %ld samples afterwards", k, got);
    }
    fresh(), lis2dux12_init(&d), lis2dux12_start(&d, LIS2DUX12_50HZ, LIS2DUX12_8G);
    m.dead = true, m.dead_as = 0xFF;
    CHECK(lis2dux12_poll(&d) == LIS2DUX12_BUS && !d.running, "dead data line");
    /* every transfer fails once */
    for (int at = 1; at < 200; at++) {
        fresh(), m.fail_in = at;
        int e = lis2dux12_init(&d);
        if (!e) e = lis2dux12_start(&d, LIS2DUX12_50HZ, LIS2DUX12_8G);
        for (int i = 0; i < 20 && !e; i++) {
            msim_run(.5), e = lis2dux12_poll(&d);
            while (!lis2dux12_take(&d, &s)) {}
        }
        CHECK(e < 0 || m.fail_in > 0, "failed transfer %d was swallowed", at);
        m.fail_in = 0;
        CHECK((m.deep || !lis2dux12_stop(&d)) && !m.r[0x14], "asleep after stop");
    }
    static const int regs[] = {0x11, 0x13, 0x14, 0x15, 0x16};
    for (size_t k = 0; k < sizeof regs / sizeof *regs; k++) {
        fresh(), lis2dux12_init(&d), m.stuck_reg = regs[k];
        CHECK(lis2dux12_start(&d, LIS2DUX12_50HZ, LIS2DUX12_8G) == LIS2DUX12_BUS, "register 0x%02X ignored us", regs[k]);
    }
    return check_done();
}
