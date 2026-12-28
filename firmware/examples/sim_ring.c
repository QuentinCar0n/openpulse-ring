/* A whole ring on your computer: simulated light, motion and temperature chips, each with its own slightly wrong clock.
 * Shows how the parts fit together in real firmware. The recording goes into a simulated memory chip, from there to a simulated phone, and
 * the phone writes the file for tools/.
 *
 * The story, with a plan that is shortened to fit in eight minutes: 10 s on the charger, two minutes of an active person, then rest.
 * The heart beats about 48 times a minute, with a known change from beat to beat. After 300 s the light chip loses power. */
#include "at25sl_sim.h"
#include "beats.h"
#include "clockfit.h"
#include "duty.h"
#include "heart.h"
#include "lis2dux12_sim.h"
#include "max86141_sim.h"
#include "oxygen.h"
#include "pulse.h"
#include "record.h"
#include "send.h"
#include "store.h"
#include "tmp119_sim.h"
#include <stdio.h>
#include <stdlib.h>

enum { GREEN = 0, RED = 1, INFRARED = 2, SECONDS = 480, MOTION_BLOCK = 200 };
/* 32 MB in blocks of 64 KB: 250 days of minutes take 91, and one more is always being erased. The rest is for raw data */
enum { AREA_MINUTES = 1, AREA_RAW = 2, BLOCKS_MINUTES = 94, BLOCKS_RAW = 512 - BLOCKS_MINUTES };
static at25sl_t memory;
static store_t minutes_kept = {.chip = &memory, .first = 0, .blocks = BLOCKS_MINUTES, .area = AREA_MINUTES};
static store_t raw_kept = {.chip = &memory, .first = BLOCKS_MINUTES, .blocks = BLOCKS_RAW, .area = AREA_RAW};
static uint32_t seq;
static uint8_t frame[RECORD_MAX];
static max86141_t light;
static lis2dux12_t motion;
static tmp119_t skin;
static clockfit_t light_clock, motion_clock;
static max86141_plan_t plan;
static record_light_pack_t held; /* light that waits for its frame: up to 10 seconds */
static heart_t heart;
static float first[BEATS_SAMPLES], second[BEATS_SAMPLES]; /* the window that is being measured, per colour */
static int got;
static pulse_t pulse;
static float g_now[3] = {0, 0, 1};
static duty_mode_t mode = DUTY_DARK;
/* How much light? As much as keeps the noise of the chip at this part of the pulse. Beats need 3 %. The red ratio averages a whole
 * minute: 6 % shifts it by about 1 % in simulation. The size of the pulse is a guess until the first good window has measured it. */
static const float allowed_noise[3] = {0.03f, 0.06f, 0.03f};
static float pulse_size[3] = {0.02f, 0.005f, 0.01f};
static double flash_ma[3];
static long flashes[3];
static float light_for(int colour) { return max86141_need(plan.flash, pulse_size[colour], allowed_noise[colour]); }
static record_minute_t minute;
static double now;

static void need(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "failed at %.3f s: %s\n", now, what);
        exit(1);
    }
}
static double blood(double t) { return heart_blood(&heart, t); }
static void hand(double t, double g[3]) { /* busy until 130 s, then still */
    double a = t < 130 ? 0.05 * sin(2 * M_PI * 0.37 * t) * (sin(2 * M_PI * 0.05 * t) > 0) : 0;
    g[0] = a, g[1] = 0.5 * a, g[2] = 1;
}
static int64_t us(double t) { return (int64_t)(t * 1e6); }
static void save(size_t n) {
    need(n > 0 && store_append(&raw_kept, frame, n) == 0, "write"); /* in real firmware: from a thread of its own, because an erase takes time */
    seq++;
}
static void save_light(void) {
    int64_t t;
    if (!held.count)
        return;
    if (!clockfit_time(&light_clock, held.first, &t)) /* a window that ends before the first interrupt: the end is known */
        t = us(now - held.count / (double)max86141_hz(plan.rate));
    save(record_light_packed(frame, sizeof frame, seq, t, &held));
    held.count = 0;
}
static void clear_minute(void) {
    minute = (record_minute_t){RECORD_NOTHING, RECORD_NOTHING, RECORD_NOTHING, RECORD_NOTHING, RECORD_NOTHING, 0, 80, 0};
}
/* What the window that just ended says */
static void judge(duty_mode_t was) {
    float hz = max86141_hz(plan.rate), bpm, sure;
    if (was == DUTY_DAY && pulse_read(&pulse, &bpm, &sure))
        minute.bpm_tenths = (int32_t)(10 * bpm + 0.5f), minute.confidence = (int32_t)(100 * sure);
    if (was == DUTY_REST || was == DUTY_OXYGEN) {
        static float at[BEATS_MAX];
        hrv_t v;
        const float *infrared = was == DUTY_REST ? first : second;
        int found = beats_find(infrared, got, hz, at, BEATS_MAX);
        bool seen = false;
        if (beats_hrv(at, found, &v) && v.kept > 0.8f)
            minute.bpm_tenths = (int32_t)(10 * v.bpm + 0.5f), minute.confidence = (int32_t)(100 * v.kept), minute.rmssd_tenths = (int32_t)(10 * v.rmssd_ms + 0.5f), seen = true;
        if (seen) {
            float size = beats_share(infrared, got, hz, at, found);
            pulse_size[INFRARED] = size < 0.002f ? 0.002f : size > 0.03f ? 0.03f : size;
            need(max86141_aim(&light, MAX86141_LED3, light_for(INFRARED)) == 0, "aim"); /* the next max86141_agc() follows */
        }
        oxygen_t o;
        if (was == DUTY_OXYGEN && oxygen_ratio(first, second, got, hz, &o) && o.quality > 0.9f)
            minute.ratio_thousandths = (int32_t)(1000 * o.ratio + 0.5f), pulse_size[RED] = o.ratio * pulse_size[INFRARED];
    }
    got = 0;
}
static void read_light(int64_t irq_us) {
    if (irq_us)
        clockfit_add(&light_clock, max86141_irq_round(&light), irq_us);
    int e = max86141_poll(&light);
    if (e == MAX86141_LOST) {
        save_light();
        save(record_gap(frame, sizeof frame, seq, us(now), RECORD_GAP_LIGHT));
        clockfit_init(&light_clock, (double)max86141_hz(plan.rate), .05);
        got = 0;
        return;
    }
    need(e == 0, "light poll");
    max86141_round_t r;
    while (max86141_take(&light, &r) == 0) {
        if (!record_light_add(&held, &r)) { /* full, or another LED current */
            save_light();
            need(record_light_add(&held, &r), "light round");
        }
        if (r.settling || r.clipped || got == BEATS_SAMPLES) { /* only an unbroken window counts */
            got = 0;
            continue;
        }
        float x[2] = {0};
        for (int s = 0; s < plan.slots; s++) { /* green: the near photodiode, 30 degrees away. Red and infrared: the far one, 60 degrees */
            int l = plan.slot[s].led - 1;
            const uint32_t *v = r.light[s][0];
            x[s] = (float)(plan.far[l] == (v[0] < v[1]) ? v[0] : v[1]) / max86141_ma(r.pa[0][l]);
            flash_ma[l] += (double)max86141_ma(r.pa[0][l]), flashes[l]++;
        }
        first[got] = x[0], second[got] = x[1], got++;
        if (mode == DUTY_DAY)
            pulse_push(&pulse, x, g_now);
    }
    need(max86141_agc(&light) >= 0, "light current");
}
static void change(duty_mode_t to) {
    static float known_ma[3] = {15, 18, 18}; /* the last good currents: the next window starts right */
    if (mode != DUTY_DARK) {
        read_light(0);
        for (int l = 0; l < 3; l++)
            known_ma[l] = light.pa[0][l] ? max86141_ma(light.pa[0][l]) : known_ma[l];
        save_light();
        need(max86141_stop(&light) == 0, "light stop");
        judge(mode);
    }
    mode = to;
    if (to == DUTY_DARK)
        return;
    plan = (max86141_plan_t){.rate = MAX86141_25HZ, .slots = 1, .slot = {{0, MAX86141_LED1}},
        .start_ma = {known_ma[0], known_ma[1], known_ma[2]}, .max_ma = {40, 40, 40}, .diode_pf = {50, 50},
        .flash = MAX86141_117US, .far = {[RED] = true, [INFRARED] = true}}; /* green: long, because short flashes would need more current than its supply can push */
    if (to == DUTY_REST)
        plan.slot[0].led = MAX86141_LED3, plan.flash = max86141_flash(pulse_size[INFRARED], allowed_noise[INFRARED]);
    if (to == DUTY_OXYGEN)
        {
        plan.slots = 2, plan.slot[0].led = MAX86141_LED2, plan.slot[1].led = MAX86141_LED3;
        max86141_flash_t a = max86141_flash(pulse_size[INFRARED], allowed_noise[INFRARED]), b = max86141_flash(pulse_size[RED], allowed_noise[RED]);
        plan.flash = a > b ? a : b; /* one length for both */
    }
    for (int l = 0; l < 3; l++)
        plan.light_na[l] = light_for(l);
    need(max86141_start(&light, &plan) == 0 && record_light_begin(&held, plan.slots, 1), "light start");
    clockfit_init(&light_clock, (double)max86141_hz(plan.rate), .05);
    pulse_init(&pulse, 1);
    save(record_plan(frame, sizeof frame, seq, us(now), &plan, 1));
}
/* Raw movement is kept only when something moved in this block or in the one before */
static lis2dux12_sample_t waiting[MOTION_BLOCK];
static int waits;
static bool moved_now;
static void save_motion(void) {
    static bool before = true;
    int64_t t;
    if (waits && (moved_now || before)) {
        if (!clockfit_time(&motion_clock, waiting[0].n, &t))
            t = us(now - waits / (double)lis2dux12_hz(motion.rate));
        save(record_motion_packed(frame, sizeof frame, seq, t, waiting, waits, motion.rate, motion.range));
    }
    before = moved_now, moved_now = false, waits = 0;
}
/* Mean change of the acceleration since the last call, in mg */
static float read_motion(int64_t irq_us) {
    if (irq_us)
        clockfit_add(&motion_clock, lis2dux12_irq_sample(&motion), irq_us);
    need(lis2dux12_poll(&motion) == 0, "motion poll");
    static lis2dux12_sample_t before;
    lis2dux12_sample_t s;
    int n = 0;
    float sum = 0;
    for (; lis2dux12_take(&motion, &s) == 0; n++) {
        for (int a = 0; a < 3; a++) {
            sum += before.xyz[2] ? fabsf((float)(s.xyz[a] - before.xyz[a])) * lis2dux12_mg(motion.range) : 0;
            g_now[a] = s.xyz[a] * lis2dux12_mg(motion.range) / 1000;
        }
        before = waiting[waits++] = s;
        moved_now |= sum > (float)(n + 1);
        if (waits == MOTION_BLOCK)
            save_motion();
    }
    float mean = n ? sum / (float)n : 0;
    return mean;
}
/* The phone asks for one area from the beginning, and keeps every good frame */
static size_t fetch(send_t *tx, const store_t *from, FILE *file, FILE *messages) {
    static uint8_t stream[4 * AT25SL_BLOCK];
    uint8_t ask[12] = {2, from->area}, msg[244]; /* 244 bytes fit into one Bluetooth packet */
    for (int i = 0; i < 4; i++)
        ask[2 + i] = (uint8_t)(from->born >> 8 * i);
    size_t have = 0, len, at = 0, before;
    send_request(tx, ask, sizeof ask, true);
    while ((len = send_next(tx, msg, sizeof msg, true, us(now)))) {
        uint8_t size[2] = {(uint8_t)len, (uint8_t)(len >> 8)};
        need(!messages || (fwrite(size, 1, 2, messages) == 2 && fwrite(msg, 1, len, messages) == len), "message file");
        need(msg[0] != 0x84 || msg[8] == SEND_ALL, "everything sent");
        if (msg[0] == 0x82) {
            need(have + len - 8 <= sizeof stream, "room on the phone");
            memcpy(stream + have, msg + 8, len - 8), have += len - 8;
        }
    }
    record_t r;
    while (record_next(stream, have, &at, &r)) {
        before = RECORD_OVERHEAD + r.len;
        need(fwrite(stream + at - before, 1, before, file) == before, "file");
    }
    return have;
}
int main(int argc, char **argv) {
    FILE *file = argc > 1 ? fopen(argv[1], "wb") : NULL, *messages = argc > 2 ? fopen(argv[2], "wb") : NULL;
    need(file && (argc < 3 || messages), "usage: sim_ring FILE [MESSAGES]");
    rnd_seed(12);
    heart_make(&heart, 1.25, 0.03, 0.012);
    w.id = 0x25, w.stuck_reg = -1, w.blood = blood, w.pulse = 0.01, w.depth[RED] = 0.6; /* red pulses at 0.6 of infrared */
    for (int l = 0; l < 3; l++)
        for (int c = 0; c < 2; c++)
            w.gain[0][l][0][c] = l == GREEN ? (c ? 1 : 10) : (c ? 40 : 400); /* nA per mA, as tools/ringcalc assumes for the input that counts */
    w.noisy = true;
    w.cap[0] = w.cap[1] = w.cap[2] = 40;
    sim_power(0);
    m.id = 0x47, m.stuck_reg = -1, m.g = hand, m.fast = 0.012;
    msim_power();
    k9.id = 0x2117, k9.celsius = 33.4;
    tsim_power();

    light.chip[0].bus = (spi_bus_t){sim_xfer, sim_sleep, 0};
    motion.bus = (spi_bus_t){msim_xfer, msim_sleep, 0};
    skin = (tmp119_t){.bus = {tsim_xfer, tsim_sleep, 0}, .addr = 0x48};
    need(max86141_init(&light, 1) == 0, "light chip");
    need(lis2dux12_init(&motion) == 0 && lis2dux12_start(&motion, LIS2DUX12_25HZ, LIS2DUX12_8G) == 0, "motion chip");
    need(tmp119_init(&skin) == 0, "temperature chip");
    nsim_new();
    memory.bus = (spi_bus_t){nsim_xfer, nsim_sleep, 0};
    need(store_open(&minutes_kept, 0x4D494E) == 0 && store_open(&raw_kept, 0x524157) == 0, "memory chip"); /* real firmware: random numbers */
    clockfit_init(&motion_clock, 25, .05);
    save(record_info(frame, sizeof frame, seq, 0, 0, "simulated ring"));

    static const duty_plan_t shortened = {.day_every_s = 60, .day_window_s = 30, .rest_every_s = 60, .rest_window_s = 60,
        .oxygen_every_s = 180, .oxygen_window_s = 60, .rest_after_s = 30};
    static duty_t duty;
    need(duty_init(&duty, &shortened), "plan");
    clear_minute();
    static record_minute_t minutes[SECONDS / 60];
    long lit[6] = {0};
    float moved = 0;
    double light_irq = 0, motion_irq = 0;
    int64_t motion_us = 0;
    int waited = 0;
    for (int ms = 1; ms <= SECONDS * 1000; ms++) { /* one turn = 1 ms on the clock of the processor */
        now = ms * 1e-3 + 0.1;
        if (now > w.t) sim_run(now - w.t);
        if (now > m.t) msim_run(now - m.t);
        k9.t = now;
        if (ms == 300000)
            sim_power(0);
        /* An interrupt notes the time and wakes the processor. For light there is also a timer, in case the interrupt never comes */
        if (mode != DUTY_DARK && (w.irq_t != light_irq || ++waited > 2 * max86141_poll_ms(&light)))
            read_light(w.irq_t != light_irq ? us(now) : 0), waited = 0;
        light_irq = w.irq_t;
        if (m.irq_t != motion_irq)
            motion_irq = m.irq_t, motion_us = us(now);
        if (ms % 60000 == 59000)
            need(tmp119_begin(&skin) == 0, "temperature");
        if (ms % 60000 == 59000 + TMP119_MS) {
            int16_t c;
            need(tmp119_read(&skin, &c) == 0, "temperature value");
            minute.centi_celsius = c;
            save(record_temperature(frame, sizeof frame, seq, us(now), c));
        }
        if (ms % 1000)
            continue;
        static float change_mg;
        if (ms % 2000 == 0) /* every second second, so that the buffer reaches the mark where the chip gives its interrupt */
            change_mg = read_motion(motion_us), motion_us = 0;
        moved += change_mg / 60;
        duty_input_t in = {.worn = true, .moving = change_mg > 1, .charging = ms <= 10000, .battery = 80};
        minute.flags |= (uint8_t)(RECORD_WORN | (duty.resting ? RECORD_RESTING : 0) | (in.charging ? RECORD_CHARGING : 0));
        duty_mode_t next = duty_second(&duty, &in);
        bool full = mode == DUTY_REST && got >= 60 * (int)max86141_hz(plan.rate) - 60;
        if (next != mode)
            change(next);
        else if (full) /* rest has no pause: judge minute by minute, without switching anything */
            judge(mode);
        lit[mode]++;
        if (ms % 60000 == 0) {
            minute.motion_mg = (int32_t)(moved + 0.5f), moved = 0;
            minutes[ms / 60000 - 1] = minute;
            printf("minute %d: %s", ms / 60000, minute.flags & RECORD_RESTING ? "rest  " : "active");
            if (minute.bpm_tenths != RECORD_NOTHING) printf("  %.1f bpm (%d %%)", minute.bpm_tenths / 10.0, (int)minute.confidence);
            if (minute.rmssd_tenths != RECORD_NOTHING) printf("  RMSSD %.1f ms", minute.rmssd_tenths / 10.0);
            if (minute.ratio_thousandths != RECORD_NOTHING) printf("  red/infrared %.3f", minute.ratio_thousandths / 1000.0);
            printf("  %.2f C\n", minute.centi_celsius / 100.0);
            clear_minute();
        }
    }
    change(DUTY_DARK);
    save_motion();
    size_t hour = record_minutes(frame, sizeof frame, 0, 0, minutes, SECONDS / 60); /* the frames of each area have their own numbers */
    need(hour && store_append(&minutes_kept, frame, hour) == 0, "minutes");
    need(lis2dux12_off(&motion) == 0, "end");
    /* Back on the charger, next to the phone */
    static send_t tx;
    send_area_t areas[2] = {{&minutes_kept, false}, {&raw_kept, true}};
    need(send_init(&tx, areas, 2), "areas");
    size_t raw_bytes = fetch(&tx, &raw_kept, file, messages), minute_bytes = fetch(&tx, &minutes_kept, file, messages);
    need(fclose(file) == 0 && (!messages || fclose(messages) == 0), "files");
    need(!nor.wrong && nor.asleep, "the memory chip sleeps");

    int rates = 0, changes = 0, ratios = 0;
    double truth = heart_rmssd_ms(&heart, SECONDS), rate = heart_bpm(&heart, SECONDS);
    for (int i = 0; i < SECONDS / 60; i++) {
        const record_minute_t *q = &minutes[i];
        need(q->centi_celsius == 3340, "temperature of 33.40");
        if (q->bpm_tenths != RECORD_NOTHING) rates++, need(fabs(q->bpm_tenths / 10.0 - rate) < 2.5, "heart rate");
        if (q->rmssd_tenths != RECORD_NOTHING) changes++, need(fabs(q->rmssd_tenths / 10.0 - truth) < 12, "change from beat to beat");
        if (q->ratio_thousandths != RECORD_NOTHING) ratios++, need(abs(q->ratio_thousandths - 600) < 25, "ratio of 0.6");
    }
    need(fabs(clockfit_hz(&motion_clock) / 25.3 - 1) < 1e-3, "the clock of the motion chip runs 1.2 % fast");
    printf("true: %.1f bpm, RMSSD %.1f ms over the whole time, red/infrared 0.600\n", rate, truth);
    printf("%zu bytes of raw data and %zu of minutes, from the memory chip to the phone\n", raw_bytes, minute_bytes);
    printf("%u frames. Seconds with light: green %ld, infrared %ld, red and infrared %ld, dark %ld\n", seq, lit[DUTY_DAY], lit[DUTY_REST], lit[DUTY_OXYGEN], lit[DUTY_DARK]);
    static const char *names[3] = {"green", "red", "infrared"};
    static const double planned[3] = {14.8, 15.4, 18.6}; /* tools/ringcalc, for a red pulse of 0.6 % */
    for (int l = 0; l < 3; l++) {
        double ma = flash_ma[l] / (double)flashes[l];
        printf("%s: pulse %.2f %%, %.1f mA on average\n", names[l], 100 * (double)pulse_size[l], ma);
        need(ma > 0.75 * planned[l] && ma < 1.25 * planned[l], "the current that the battery calculation counts on");
    }
    need(rates >= 6 && changes >= 4 && ratios >= 2, "enough values");
    need(light.gaps == 1 && light.resets == 1 && motion.gaps == 0 && !w.over && !w.wrong_frames && !m.wrong_frames && !k9.wrong_frames, "exactly one gap, from the planned loss of power");
    return 0;
}
