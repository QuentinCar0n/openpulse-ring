#include "max86141.h"
#include <math.h>
#include <string.h>

enum { STATUS1 = 0x00, INT_EN1 = 0x02, OVF = 0x06, COUNT = 0x07, FIFO = 0x08, FIFO_CFG1 = 0x09, FIFO_CFG2 = 0x0A, SYSTEM = 0x0D,
       SYNC = 0x10, CFG1 = 0x11, CFG2 = 0x12, CFG3 = 0x13, PD_BIAS = 0x15, SEQ1 = 0x20, LED1_PA = 0x23, LED4_PA = 0x26, RANGE1 = 0x2A,
       RANGE2 = 0x2B, PART_ID = 0xFF };
enum { RESET = 1, SHDN = 2, LP_MODE = 4, FLUSH = 0x10, A_FULL = 0x80, FIFO_ITEMS = 128 };
/* A slot in which this chip gives no light. "LED4" is LED1 behind an outside switch we do not have; its own current register stays 0.
 * DIRECT AMBIENT (9) will not do: the chip would then measure without taking the ambient light out. */
enum { SEQ_NO_LIGHT = 0xA };
#define MA_FULL 62.0f
#define TRY(x)          \
    do {                \
        int e_ = (x);   \
        if (e_) return e_; \
    } while (0)

/* Signal-to-noise ratio in dB of one flash (datasheet p.8, first chart), at these photodiode currents in nA */
static const float curve_na[] = {30, 100, 300, 1000, 3000, 10000, 30000};
static const float curve_db[3][7] = {{43.8f, 54.3f, 63.7f, 72.4f, 77.9f, 81.2f, 84.1f},  /* 29.4 us */
                                     {47.7f, 57.9f, 67.1f, 75.8f, 81.3f, 84.5f, 87.2f},  /* 58.7 us */
                                     {50.9f, 61.2f, 70.2f, 78.8f, 83.7f, 87.4f, 89.8f}}; /* 117.3 us */
static bool flash_ok(max86141_flash_t f) { return f == MAX86141_29US || f == MAX86141_59US || f == MAX86141_117US; }
int max86141_flash_us(max86141_flash_t f) { return f == MAX86141_29US ? 29 : f == MAX86141_59US ? 59 : 117; }
float max86141_need(max86141_flash_t flash, float pulse, float noise) {
    if (!flash_ok(flash) || !(pulse > 0 && pulse <= 1) || !(noise > 0 && noise <= 1))
        return 0;
    const float *db = curve_db[flash - 1];
    float want = -20 * log10f(pulse * noise);
    if (want <= db[0])
        return curve_na[0];
    for (int i = 0; i < 6; i++)
        if (want <= db[i + 1]) {
            float na = curve_na[i] * powf(curve_na[i + 1] / curve_na[i], (want - db[i]) / (db[i + 1] - db[i]));
            return na < MAX86141_MOST_NA ? na : MAX86141_MOST_NA;
        }
    return MAX86141_MOST_NA;
}
max86141_flash_t max86141_flash(float pulse, float noise) {
    static const float on_us[] = {41.9f, 71.2f, 129.8f}; /* 12 us to settle and 0.5 us are part of every flash */
    max86141_flash_t best = MAX86141_117US;
    float least = max86141_need(best, pulse, noise) * on_us[2];
    for (max86141_flash_t f = MAX86141_59US; f >= MAX86141_29US; f--) {
        float cost = max86141_need(f, pulse, noise) * on_us[f - 1];
        if (cost < least)
            least = cost, best = f;
    }
    return best;
}

float max86141_ma(uint8_t pa) { return pa * MA_FULL / 255.0f; }
static uint8_t code(float ma) { return ma <= 0 ? 0 : ma >= MA_FULL ? 255 : (uint8_t)(ma * 255.0f / MA_FULL); } /* rounds down */

int max86141_read(max86141_chip_t *c, uint8_t reg, uint8_t *v) {
    uint8_t tx[3] = {reg, 0x80, 0}, rx[3] = {0};
    if (c->bus.xfer(c->bus.ctx, tx, rx, 3))
        return MAX86141_BUS;
    *v = rx[2];
    return MAX86141_OK;
}
int max86141_write(max86141_chip_t *c, uint8_t reg, uint8_t v) {
    uint8_t tx[3] = {reg, 0, v}, rx[3];
    return c->bus.xfer(c->bus.ctx, tx, rx, 3) ? MAX86141_BUS : MAX86141_OK;
}
static int set(max86141_chip_t *c, uint8_t reg, uint8_t v) { /* write and look */
    uint8_t got;
    TRY(max86141_write(c, reg, v));
    TRY(max86141_read(c, reg, &got));
    return got == v ? MAX86141_OK : MAX86141_BUS;
}

int max86141_init(max86141_t *d, int chips) {
    spi_bus_t b[2] = {d->chip[0].bus, d->chip[1].bus};
    memset(d, 0, sizeof *d);
    d->chip[0].bus = b[0];
    d->chip[1].bus = b[1];
    if (chips != 1 && chips != 2)
        return MAX86141_BAD_PLAN;
    d->chips = chips;
    for (int i = 0; i < chips; i++) {
        max86141_chip_t *c = &d->chip[i];
        uint8_t v;
        TRY(max86141_write(c, SYSTEM, RESET));
        c->bus.sleep_ms(c->bus.ctx, 2);
        TRY(max86141_read(c, SYSTEM, &v));
        uint8_t id;
        TRY(max86141_read(c, PART_ID, &id));
        if (id != 0x25)
            return MAX86141_WRONG_CHIP;
        if (v & RESET)
            return MAX86141_BUS;
        TRY(set(c, SYSTEM, SHDN));
        TRY(max86141_read(c, STATUS1, &v)); /* clears it */
    }
    return MAX86141_OK;
}

static int bias(uint16_t pf, uint8_t *v) { /* table 15 */
    *v = pf <= 65 ? 1 : pf <= 130 ? 5 : pf <= 260 ? 6 : 7;
    return pf > 520 ? MAX86141_BAD_PLAN : MAX86141_OK;
}
static bool light_ok(float na) { return na > 0 && na <= MAX86141_MOST_NA; }
static int plan_ok(const max86141_t *d, const max86141_plan_t *p) {
    if (p->slots < 1 || p->slots > MAX86141_SLOTS)
        return MAX86141_BAD_PLAN;
    if (p->rate != MAX86141_25HZ && p->rate != MAX86141_50HZ && p->rate != MAX86141_100HZ)
        return MAX86141_BAD_PLAN;
    for (int s = 0; s < p->slots; s++)
        if (p->slot[s].chip >= d->chips || p->slot[s].led > MAX86141_LED3)
            return MAX86141_BAD_PLAN;
    if (!flash_ok(p->flash))
        return MAX86141_BAD_PLAN;
    for (int s = 0; s < p->slots; s++)
        if (p->slot[s].led != MAX86141_DARK && !light_ok(p->light_na[p->slot[s].led - 1]))
            return MAX86141_BAD_PLAN;
    for (int l = 0; l < 3; l++)
        if (!(p->max_ma[l] >= 0 && p->max_ma[l] <= MA_FULL && p->start_ma[l] >= 0 && p->start_ma[l] <= p->max_ma[l]))
            return MAX86141_BAD_PLAN;
    return MAX86141_OK;
}
static int items_per_round(const max86141_t *d) { return d->plan.slots * MAX86141_CH; }
/* Half of the buffer may fill before the interrupt: the other half is time for a busy processor */
static int mark_rounds(const max86141_t *d) { return FIFO_ITEMS / 2 / items_per_round(d); }

static int setup(max86141_t *d, int i) {
    max86141_chip_t *c = &d->chip[i];
    const max86141_plan_t *p = &d->plan;
    uint8_t b1, b2, seq[MAX86141_SLOTS] = {0};
    TRY(bias(p->diode_pf[0], &b1));
    TRY(bias(p->diode_pf[1], &b2));
    for (int s = 0; s < p->slots; s++)
        seq[s] = p->slot[s].chip == i && p->slot[s].led != MAX86141_DARK ? (uint8_t)p->slot[s].led : SEQ_NO_LIGHT;
    int mark = mark_rounds(d) * items_per_round(d);
    uint8_t sync = d->chips == 1 ? (p->ext_clock ? 1 : 0) : i ? 6 : p->ext_clock ? 8 : 7; /* exposure trigger, p.77 */
    TRY(set(c, SYSTEM, SHDN | LP_MODE));
    TRY(set(c, INT_EN1, i ? 0 : A_FULL)); /* two chips: only the master may interrupt */
    TRY(set(c, FIFO_CFG1, (uint8_t)(FIFO_ITEMS - mark)));
    TRY(set(c, FIFO_CFG2, 0x04)); /* stops when full, one interrupt each time */
    TRY(set(c, SYNC, sync));
    TRY(set(c, CFG1, (uint8_t)(0x28 | p->flash))); /* 16 uA range on both inputs */
    TRY(set(c, CFG2, (uint8_t)(p->rate << 3)));
    TRY(set(c, CFG3, 0xC0)); /* 12 us for the LED to settle */
    TRY(set(c, PD_BIAS, (uint8_t)(b2 << 4 | b1)));
    for (int s = 0; s < 3; s++)
        TRY(set(c, (uint8_t)(SEQ1 + s), (uint8_t)(seq[2 * s + 1] << 4 | seq[2 * s])));
    TRY(set(c, RANGE1, 0x15)); /* 62 mA at most */
    TRY(set(c, RANGE2, 0));
    TRY(set(c, LED4_PA, 0));
    for (int l = 0; l < 3; l++)
        TRY(set(c, (uint8_t)(LED1_PA + l), d->pa[i][l]));
    return MAX86141_OK;
}
static int go(max86141_t *d) { /* from rest. The second chip first: it must be waiting when the master begins */
    for (int i = 0; i < d->chips; i++) {
        max86141_chip_t *c = &d->chip[i];
        TRY(max86141_write(c, SYSTEM, SHDN | LP_MODE));
    }
    for (int i = d->chips - 1; i >= 0; i--) {
        max86141_chip_t *c = &d->chip[i];
        uint8_t v;
        c->head = c->tail = 0;
        c->part = 0;
        TRY(max86141_write(c, FIFO_CFG2, 0x04 | FLUSH));
        TRY(max86141_read(c, STATUS1, &v));
        TRY(set(c, SYSTEM, LP_MODE));
    }
    d->settle_from = d->settle_to = 0;
    d->seen = 0;
    memset(d->peak, 0, sizeof d->peak);
    memset(d->aimed, 0, sizeof d->aimed);
    return MAX86141_OK;
}
int max86141_stop(max86141_t *d) { /* tries every chip, also when one fails */
    int e = MAX86141_OK;
    d->running = false;
    for (int i = 0; i < d->chips; i++) {
        max86141_chip_t *c = &d->chip[i];
        for (int l = 0; l < 3; l++)
            if (max86141_write(c, (uint8_t)(LED1_PA + l), 0))
                e = MAX86141_BUS;
        if (set(c, SYSTEM, SHDN))
            e = MAX86141_BUS;
    }
    return e;
}
int max86141_start(max86141_t *d, const max86141_plan_t *p) {
    TRY(max86141_stop(d));
    TRY(plan_ok(d, p));
    d->plan = *p;
    d->changing = false;
    for (int i = 0; i < 2; i++)
        for (int l = 0; l < 3; l++)
            d->pa[i][l] = d->next_pa[i][l] = i < d->chips ? code(p->start_ma[l]) : 0;
    int e = MAX86141_OK;
    for (int i = 0; i < d->chips && !e; i++)
        e = setup(d, i);
    e = e ? e : go(d);
    for (int i = 0; i < d->chips && !e; i++) { /* the chip lowers a rate that it cannot reach, without a word */
        uint8_t v;
        e = max86141_read(&d->chip[i], CFG2, &v);
        if (!e && v >> 3 != p->rate)
            e = MAX86141_BAD_PLAN;
    }
    if (e) {
        max86141_stop(d);
        return e;
    }
    d->running = true;
    return MAX86141_OK;
}

/* One item: 5 bits of tag, 19 of light. They come in a fixed order: slot 1 of input 1, slot 1 of input 2, slot 2 of input 1... */
static bool item(max86141_t *d, max86141_chip_t *c, const uint8_t b[3]) {
    int tag = b[0] >> 3, s = c->part / 2, ch = c->part % 2;
    if (tag != 1 + s + (ch ? 6 : 0))
        return false;
    c->part_v[s][ch] = (uint32_t)(b[0] & 7) << 16 | (uint32_t)b[1] << 8 | b[2];
    if (++c->part < items_per_round(d))
        return true;
    c->part = 0;
    if (c->head - c->tail == MAX86141_QUEUE)
        return false; /* nobody took the rounds */
    memcpy(c->v[c->head++ % MAX86141_QUEUE], c->part_v, sizeof c->part_v);
    return true;
}
static int again(max86141_t *d) { /* a hole: both chips start over together, or their rounds would no longer belong to each other */
    d->gaps++;
    int e = go(d);
    if (e) {
        max86141_stop(d);
        return e;
    }
    return MAX86141_LOST;
}
/* A chip that lost power comes back with default settings: awake, no flashes, an empty buffer. Without this check that looks
 * exactly like "no new samples yet", for ever. A dead data line reads as 0x00 or 0xFF and is caught here too. */
static int again_from_reset(max86141_t *d) {
    d->resets++;
    memcpy(d->pa, d->next_pa, sizeof d->pa);
    d->changing = false;
    for (int i = 0; i < d->chips; i++) {
        int e = setup(d, i);
        if (e) {
            max86141_stop(d);
            return e;
        }
    }
    return again(d);
}
int max86141_poll(max86141_t *d) {
    if (!d->running)
        return MAX86141_NONE;
    uint8_t cnt[2] = {0}, st;
    int per = items_per_round(d);
    for (int i = 0; i < d->chips; i++) {
        TRY(max86141_read(&d->chip[i], SYSTEM, &st));
        if (st != LP_MODE)
            return again_from_reset(d);
    }
    TRY(max86141_read(&d->chip[0], STATUS1, &st)); /* releases the interrupt pin */
    for (int i = 0; i < d->chips; i++) {
        uint8_t lost;
        TRY(max86141_read(&d->chip[i], OVF, &lost)); /* reading an item clears it: look first */
        TRY(max86141_read(&d->chip[i], COUNT, &cnt[i]));
        if (lost || cnt[i] > FIFO_ITEMS)
            return again(d);
    }
    int n = cnt[0] / per * per; /* whole rounds only */
    if (d->chips == 2) {
        /* The second chip was asked later, so it can be a round ahead but never behind. Behind means that it missed a trigger, and
         * from then on its rounds would belong to the wrong moment. It gets a second look in case it finished a little later. */
        if (cnt[1] / per * per < n)
            TRY(max86141_read(&d->chip[1], COUNT, &cnt[1]));
        int m = cnt[1] / per * per;
        if (m < n || m - n > per)
            return again(d);
    }
    if (!n)
        return MAX86141_OK;
    for (int i = 0; i < d->chips; i++) {
        max86141_chip_t *c = &d->chip[i];
        uint8_t tx[2 + 3 * FIFO_ITEMS] = {FIFO, 0x80}, rx[2 + 3 * FIFO_ITEMS];
        if (c->bus.xfer(c->bus.ctx, tx, rx, 2 + 3u * (unsigned)n))
            return again(d) == MAX86141_LOST ? MAX86141_LOST : MAX86141_BUS; /* unknown how many items left the chip */
        for (int k = 0; k < n; k++)
            if (!item(d, c, rx + 2 + 3 * k))
                return again(d);
    }
    return MAX86141_OK;
}
float max86141_hz(max86141_rate_t rate) { return rate == MAX86141_25HZ ? 25 : rate == MAX86141_50HZ ? 50 : 100; }
int max86141_poll_ms(const max86141_t *d) { return d->plan.slots ? (int)((float)mark_rounds(d) * 1000 / max86141_hz(d->plan.rate)) : 0; }
uint32_t max86141_irq_round(const max86141_t *d) { return d->chip[0].head + (uint32_t)(d->plan.slots ? mark_rounds(d) : 1) - 1; }

int max86141_take(max86141_t *d, max86141_round_t *r) {
    max86141_chip_t *a = &d->chip[0], *b = &d->chip[1];
    if (!d->running || a->head == a->tail || (d->chips == 2 && b->head == b->tail))
        return MAX86141_NONE;
    memset(r, 0, sizeof *r);
    r->n = a->tail;
    if (d->changing && r->n >= d->settle_to) { /* everything older has gone out */
        memcpy(d->pa, d->next_pa, sizeof d->pa);
        d->changing = false;
    }
    r->settling = d->changing && r->n >= d->settle_from;
    memcpy(r->pa, d->pa, sizeof r->pa);
    for (int s = 0; s < d->plan.slots; s++) {
        uint32_t top = 0;
        for (int i = 0; i < d->chips; i++)
            for (int ch = 0; ch < MAX86141_CH; ch++) {
                uint32_t v = d->chip[i].v[d->chip[i].tail % MAX86141_QUEUE][s][ch];
                r->light[s][i][ch] = v;
                top = v > top ? v : top;
            }
        r->clipped |= top >= MAX86141_FULL - 64;
        int led = d->plan.slot[s].led;
        if (led != MAX86141_DARK && !r->settling) {
            uint32_t *pk = &d->peak[d->plan.slot[s].chip][led - 1];
            *pk = top > *pk ? top : *pk;
            const uint32_t *own = r->light[s][d->plan.slot[s].chip];
            uint32_t aim = !d->plan.far[led - 1] ? top : own[0] < own[1] ? own[0] : own[1];
            pk = &d->aimed[d->plan.slot[s].chip][led - 1];
            *pk = aim > *pk ? aim : *pk;
        }
    }
    a->tail++;
    if (d->chips == 2)
        b->tail++;
    d->seen += !r->settling;
    return MAX86141_OK;
}

int max86141_aim(max86141_t *d, max86141_led_t led, float light_na) {
    if (led < MAX86141_LED1 || led > MAX86141_LED3 || !light_ok(light_na))
        return MAX86141_BAD_PLAN;
    d->plan.light_na[led - 1] = light_na;
    return MAX86141_OK;
}
/* Factor for a current: 1 = leave it. full: brightest path, as a part of full scale. got: light where it counts, as a part of what is wanted */
static float correct(float full, float got) {
    if (full >= 0.98f)
        return 0.5f; /* how bright it really is, nobody knows */
    if (full > 0.75f)
        return got * 0.55f > full ? 1 / got : 0.55f / full;
    if (got >= 0.8f && got <= 1.25f)
        return 1;
    if (got < 1 && full >= 0.35f)
        return 1; /* more would leave no room for movement */
    float most = full > 0 ? 0.55f / full : 4, k = got > 0.25f ? 1 / got : 4; /* step by step: little light is a poor measure */
    return k < most ? k : most;
}
int max86141_agc(max86141_t *d) {
    if (!d->running || d->changing || (float)d->seen < max86141_hz(d->plan.rate)) /* a second of light, so a beat is inside */
        return 0;
    bool any = false, used[2][3] = {{false}};
    for (int s = 0; s < d->plan.slots; s++)
        if (d->plan.slot[s].led != MAX86141_DARK)
            used[d->plan.slot[s].chip][d->plan.slot[s].led - 1] = true;
    memcpy(d->next_pa, d->pa, sizeof d->pa);
    for (int i = 0; i < d->chips; i++)
        for (int l = 0; l < 3; l++) {
            float full = (float)d->peak[i][l] / MAX86141_FULL;
            int now = d->pa[i][l], top = code(d->plan.max_ma[l]);
            if (!used[i][l] || !top)
                continue;
            float k = correct(full, (float)d->aimed[i][l] / MAX86141_FULL * MAX86141_FULL_NA / d->plan.light_na[l]);
            if (k == 1)
                continue;
            float want = (float)now * k + (k >= 4 ? 1.5f : 0.5f); /* rounded. The extra step is the way up from 0 */
            int to = want < 1 ? 1 : want > (float)top ? top : (int)want;
            if (to == now)
                continue;
            d->next_pa[i][l] = (uint8_t)to;
            any = true;
        }
    d->seen = 0;
    memset(d->peak, 0, sizeof d->peak);
    memset(d->aimed, 0, sizeof d->aimed);
    if (!any)
        return 0;
    /* Rounds already in the chip still have the old current. Those up to the last write may have either. */
    uint8_t n;
    TRY(max86141_read(&d->chip[0], COUNT, &n));
    d->settle_from = d->chip[0].head + n / (uint32_t)items_per_round(d);
    d->changing = true;
    int e = MAX86141_OK;
    for (int i = 0; i < d->chips && !e; i++)
        for (int l = 0; l < 3 && !e; l++)
            if (d->next_pa[i][l] != d->pa[i][l])
                e = set(&d->chip[i], (uint8_t)(LED1_PA + l), d->next_pa[i][l]);
    e = e ? e : max86141_read(&d->chip[0], COUNT, &n);
    if (e) { /* the currents are unknown now: dark is the only safe answer */
        max86141_stop(d);
        return e;
    }
    d->settle_to = d->chip[0].head + n / (uint32_t)items_per_round(d) + 2;
    return 1;
}
