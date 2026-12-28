#include "at25sl_sim.h"
#include "check.h"
#include "send.h"

enum { MINUTES = 1, RAW = 2 };
static at25sl_t chip;
static store_t minutes = {.chip = &chip, .first = 0, .blocks = 3, .area = MINUTES}, raw = {.chip = &chip, .first = 3, .blocks = 4, .area = RAW};
static send_t tx;
static uint8_t frame[RECORD_MAX], pack[600], held[12 * AT25SL_BLOCK];
static uint64_t pos;   /* what the phone has got */
static size_t have;
static uint32_t next;

static void fresh(void) {
    nsim_new(), nor.erase_s = 0.01, nor.page_s = 0.0001, chip = (at25sl_t){.bus = {nsim_xfer, nsim_sleep, 0}}, next = 0, pos = 0, have = 0;
    send_area_t a[2] = {{&minutes, false}, {&raw, true}};
    CHECK(store_open(&minutes, 11) == 0 && store_open(&raw, 22) == 0 && send_init(&tx, a, 2), "start");
}
static void add(store_t *s, int frames) {
    static char text[65];
    for (int i = 0; i < frames; i++) {
        for (int k = 0; k < 64; k++) text[k] = (char)('a' + rnd() % 26);
        record_minute_t m[120] = {{0}};
        size_t len = i % 2 ? record_info(frame, sizeof frame, next, 0, 0, text) : record_minutes(frame, sizeof frame, next, 0, m, 120);
        CHECK(len && store_append(s, frame, len) == 0, "append");
        next++;
    }
}
static void ask(int area, uint32_t born, uint64_t from, bool secure) {
    uint8_t m[12] = {2, (uint8_t)area};
    for (int i = 0; i < 4; i++) m[2 + i] = (uint8_t)(born >> 8 * i);
    for (int i = 0; i < 6; i++) m[6 + i] = (uint8_t)(from >> 8 * i);
    send_request(&tx, m, sizeof m, secure);
}
static uint64_t at(const uint8_t *p) {
    uint64_t v = 0;
    for (int i = 6; i--;) v = v << 8 | p[i];
    return v;
}
/* The phone. Loses one message in `lose`. Gives the reason of the end, or -1 when nothing comes, -2 when a message was lost */
static int phone(int area, size_t cap, int lose, bool charging, int most) {
    size_t len;
    while (most-- && (len = send_next(&tx, pack, cap, charging, 0))) {
        CHECK(len <= cap && len >= 8 && pack[1] == area, "a message of %zu", len);
        if (lose && rnd() % lose == 0) return -2;
        if (pack[0] == 0x84) return len == 9 ? pack[8] : -3;
        if (pack[0] == 0x83) { pos = at(pack + 2); continue; }
        CHECK(pack[0] == 0x82 && at(pack + 2) == pos, "in order");
        memcpy(held + have, pack + 8, len - 8), have += len - 8, pos += len - 8;
    }
    return -1;
}
static int frames_in(uint32_t *first, uint32_t *last) {
    size_t p = 0;
    record_t r;
    int count = 0;
    while (record_next(held, have, &p, &r)) {
        if (!count++) *first = r.seq;
        *last = r.seq;
    }
    return count;
}
int main(void) {
    uint32_t a = 0, b = 0;
    for (size_t cap = 64; cap <= 512; cap += 37) { /* messages of any size, all data, also when many of them are lost */
        fresh(), add(&raw, 150);
        ask(RAW, 22, 0, true);
        int e, again = 0;
        while ((e = phone(RAW, cap, cap % 2 ? 90 : 0, true, 1 << 30)) == -2) {
            if (pack[0] == 0x84) break;
            again++, ask(RAW, 22, pos, true);
        }
        CHECK((e == 0 || e == -2) && pos == raw.end && have == raw.end && (cap % 2 == 0 || again > 3), "%d, lost %d times", e, again);
        CHECK(frames_in(&a, &b) == 150 && a == 0 && b == 149 && nor.asleep && !nor.wrong, "every frame, then the chip sleeps");
        CHECK(send_next(&tx, pack, cap, true, 0) == 0, "and silence");
        add(&raw, 3), ask(RAW, 22, pos, true); /* later: only what is new */
        have = 0;
        CHECK(phone(RAW, cap, 0, true, 1 << 30) == 0 && frames_in(&a, &b) == 3 && a == 150, "only the new frames");
    }
    /* Raw data needs the charger, minutes do not */
    fresh(), add(&raw, 50), add(&minutes, 50), ask(RAW, 22, 0, true);
    CHECK(phone(RAW, 100, 0, false, 9) == SEND_NO_CHARGER && have == 0 && nor.asleep, "raw data waits for the charger");
    ask(RAW, 22, 0, true);
    CHECK(phone(RAW, 100, 0, true, 9) == -1 && have > 0, "on the charger");
    uint64_t before = pos;
    CHECK(phone(RAW, 100, 0, false, 9) == SEND_NO_CHARGER && pos == before && at(pack + 2) == before && nor.asleep, "off the charger: stops, and says where");
    pos = have = 0, ask(MINUTES, 11, 0, true);
    CHECK(phone(MINUTES, 100, 0, false, 1 << 30) == SEND_ALL && frames_in(&a, &b) == 50, "minutes go at any time");
    /* New data while sending, more than the area holds: the phone hears of the jump */
    fresh(), add(&raw, 200), ask(RAW, 22, 0, true);
    CHECK(phone(RAW, 244, 0, true, 5) == -1, "five messages");
    add(&raw, 300);
    before = pos;
    CHECK(send_next(&tx, pack, 244, true, 0) == 8 && pack[0] == 0x83 && at(pack + 2) == raw.low && raw.low > before, "a jump to the oldest data");
    pos = raw.low, have = 0;
    CHECK(phone(RAW, 244, 0, true, 1 << 30) == 0 && frames_in(&a, &b) > 100 && b == 499, "then all the rest");
    /* What the ring holds */
    static const uint8_t what = 1, stop = 3;
    send_request(&tx, &what, 1, true);
    size_t len = send_next(&tx, pack, 64, true, 0x0102030405060708);
    CHECK(len == 46 && pack[0] == 0x81 && pack[1] == 1 && pack[2] == 1 && pack[3] == 2 && pack[4] == 8 && pack[11] == 1, "state");
    CHECK(pack[12] == MINUTES && pack[13] == 11 && pack[29] == RAW && pack[30] == 22 && at(pack + 34) == raw.low && at(pack + 40) == raw.end && at(pack + 23) == minutes.end, "both areas");
    /* Ask for the state while data flows: both arrive */
    ask(RAW, 22, raw.low, true), pos = raw.low, have = 0;
    phone(RAW, 200, 0, true, 3), send_request(&tx, &what, 1, true);
    CHECK(send_next(&tx, pack, 200, true, 0) == 46 && phone(RAW, 200, 0, true, 1 << 30) == 0, "state in between");
    /* Refusals */
    ask(RAW, 22, raw.low, false);
    CHECK(send_next(&tx, pack, 200, true, 0) == 9 && pack[0] == 0x84 && pack[8] == SEND_NOT_SECURE && !send_next(&tx, pack, 200, true, 0), "an open connection gets nothing");
    send_request(&tx, &what, 1, false);
    CHECK(send_next(&tx, pack, 200, true, 0) == 9 && pack[8] == SEND_NOT_SECURE, "not even the state");
    ask(RAW, 22, raw.low, true), pos = raw.low, phone(RAW, 200, 0, true, 2), send_request(&tx, &what, 1, false);
    CHECK(send_next(&tx, pack, 200, true, 0) == 9 && nor.asleep && !send_next(&tx, pack, 200, true, 0), "a connection that is no longer secure stops the data");
    ask(RAW, 23, raw.low, true);
    CHECK(phone(RAW, 200, 0, true, 5) == SEND_OTHER_MEMORY, "wiped since the last time");
    ask(RAW, 22, raw.end + 1, true);
    CHECK(phone(RAW, 200, 0, true, 5) == SEND_OTHER_MEMORY, "more than there is");
    ask(9, 22, 0, true);
    CHECK(phone(9, 200, 0, true, 5) == SEND_BAD_REQUEST, "no such area");
    ask(RAW, 22, raw.low, true), pos = raw.low, phone(RAW, 200, 0, true, 2), send_request(&tx, &stop, 1, true);
    CHECK(nor.asleep && phone(RAW, 200, 0, true, 5) == SEND_STOPPED, "stop");
    send_request(&tx, &stop, 1, true);
    CHECK(!send_next(&tx, pack, 200, true, 0), "stop without a start");
    ask(RAW, 22, raw.low, true), pos = raw.low, phone(RAW, 200, 0, true, 2), send_reset(&tx);
    CHECK(nor.asleep && !send_next(&tx, pack, 200, true, 0), "connection gone");
    ask(RAW, 22, raw.low, true), pos = raw.low, nor.fail_in = 3;
    CHECK(phone(RAW, 200, 0, true, 9) == SEND_FAILED, "a memory that fails");
    ask(RAW, 22, pos, true);
    CHECK(phone(RAW, 200, 0, true, 1 << 30) == 0, "and goes on when asked again");
    send_request(&tx, &what, 1, true);
    CHECK(!send_next(&tx, pack, 63, true, 0) && send_next(&tx, pack, 64, true, 0) == 46, "too little room");
    for (int i = 0; i < 20000; i++) { /* nonsense from the radio */
        uint8_t junk[20];
        size_t size = (size_t)rnd() % sizeof junk;
        for (size_t k = 0; k < size; k++) junk[k] = (uint8_t)(rnd() % (k < 2 ? 5 : 256));
        uint8_t *exact = malloc(size + !size);
        memcpy(exact, junk, size), send_request(&tx, exact, size, true), free(exact);
        len = send_next(&tx, pack, 64, true, 0);
        CHECK(len <= 64 && (size == 12 || size == 1 || (len == 9 && pack[8] == SEND_BAD_REQUEST)), "nonsense of %zu bytes", size);
        send_reset(&tx);
    }
    store_t third = {.area = 3}, fourth = {.area = 4};
    send_area_t twice[2] = {{&raw, true}, {&raw, true}}, four[4] = {{&raw, true}, {&minutes, true}, {&third, true}, {&fourth, true}};
    CHECK(!send_init(&tx, twice, 2) && !send_init(&tx, four, 4) && send_init(&tx, four, 3) && !send_init(&tx, four, 0), "areas");
    CHECK(!nor.wrong, "%ld orders at a wrong moment", nor.wrong);
    return check_done();
}
