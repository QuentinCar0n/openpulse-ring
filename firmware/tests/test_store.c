#include "at25sl_sim.h"
#include "check.h"
#include "store.h"

enum { MOST = 6000 };
static at25sl_t chip;
static store_t s;
static uint8_t frame[RECORD_MAX], mem[8 * AT25SL_BLOCK];
static uint32_t next; /* sequence number of the next frame */
static struct { uint32_t seq, crc; } kept[MOST];
static int keeps;

static void restart(void) {
    nsim_power();
    chip = (at25sl_t){.bus = {nsim_xfer, nsim_sleep, 0}};
    s = (store_t){.chip = &chip, .first = s.first, .blocks = s.blocks, .area = s.area};
}
static void fresh(int first, int blocks) {
    nsim_new(), nor.erase_s = 0.01, nor.page_s = 0.0001;
    s.first = (uint16_t)first, s.blocks = (uint16_t)blocks, s.area = 7, next = 0;
    restart();
    CHECK(at25sl_init(&chip) == 0 && store_open(&s, 1234) == 0 && s.end == 0 && s.born == 1234, "an empty chip");
}
/* A frame with random content. kind 1: ends with bytes that look erased, as far as a frame can */
static size_t make(int kind, size_t most) {
    size_t len = 1 + (size_t)rnd() % (kind && most > 60 ? 60 : most);
    uint8_t *p = frame + 18;
    for (size_t i = 0; i < len; i++) p[i] = kind ? 0xFF : (uint8_t)rnd();
    frame[0] = 'O', frame[1] = 'P', frame[2] = 1, frame[3] = 99, frame[4] = (uint8_t)len, frame[5] = (uint8_t)(len >> 8);
    for (int i = 0; i < 4; i++) frame[6 + i] = (uint8_t)(next >> 8 * i);
    for (int i = 0; i < 8; i++) frame[10 + i] = 0;
    for (;;) {
        uint32_t c = record_crc32(frame, 18 + len);
        for (int i = 0; i < 4; i++) frame[18 + len + (size_t)i] = (uint8_t)(c >> 8 * i);
        if (!kind || frame[21 + len] == 0xFF) return len + 22;
        frame[10]++, frame[11] = (uint8_t)(frame[11] + !frame[10]); /* another time, until the checksum ends with 0xFF */
    }
}
/* Everything that is left, in pieces of random size */
static size_t collect(void) {
    uint64_t pos = 0;
    size_t total = 0;
    int got;
    while ((got = store_read(&s, &pos, mem + total, 1 + (size_t)rnd() % 700)) > 0)
        total += (size_t)got, pos += (uint64_t)got;
    CHECK(got == 0 && pos == s.end, "reads to the end");
    keeps = 0;
    size_t at = 0;
    record_t r;
    while (record_next(mem, total, &at, &r) && keeps < MOST)
        kept[keeps].seq = r.seq, kept[keeps++].crc = record_crc32(r.payload, r.len);
    return total;
}
/* Three blocks, nearly full: the next frames need a new one. Filled once, then copied */
static void nearly_full(void) {
    static uint8_t copy[3 * AT25SL_BLOCK];
    static uint64_t end;
    static uint32_t seq;
    fresh(3, 3);
    if (!end) {
        for (; s.end < 3 * AT25SL_BLOCK - 4500; next++) store_append(&s, frame, make(0, 2048));
        memcpy(copy, nor.cell + 3 * AT25SL_BLOCK, sizeof copy), end = s.end, seq = next;
    }
    memcpy(nor.cell + 3 * AT25SL_BLOCK, copy, sizeof copy), s.end = end, next = seq;
}
static bool in_a_row(uint32_t last) { /* the frames up to `last`, without a hole */
    for (int i = 0; i < keeps; i++)
        if (kept[i].seq != last - (uint32_t)(keeps - 1 - i)) return false;
    return keeps > 0;
}

int main(void) {
    /* Fill it several times over, with restarts in between */
    for (int blocks = 2; blocks <= 6; blocks += 2) {
        fresh(256 + blocks, blocks); /* above 16 MB */
        memset(nor.cell + (256 + blocks) * (int)AT25SL_BLOCK - 1, 0x11, 1), memset(nor.cell + (256 + 2 * blocks) * (int)AT25SL_BLOCK, 0x22, 1);
        long bytes = 0;
        for (int i = 0; i < 900; i++) {
            size_t len = make(rnd() % 20 == 0, 2048);
            CHECK(store_append(&s, frame, len) == 0 && nor.asleep, "append");
            next++, bytes += (long)len;
            if (i % 150 == 149) {
                uint64_t low = s.low, end = s.end;
                if (rnd() % 2) {
                    restart();
                    CHECK(at25sl_init(&chip) == 0 && store_open(&s, 99) == 0 && s.born == 1234 && s.low == low && s.end > end && s.end <= end + 256 + 256, "found again");
                    CHECK(nor.asleep, "asleep after open");
                }
                size_t total = collect();
                CHECK(in_a_row(next - 1), "no hole after %d frames in %d blocks", i, blocks);
                CHECK(bytes < (blocks - 1) * (long)AT25SL_BLOCK || total > (size_t)(blocks - 1) * (AT25SL_BLOCK - RECORD_MAX - 1), "holds all blocks but one");
            }
        }
        CHECK(nor.cell[(256 + blocks) * (int)AT25SL_BLOCK - 1] == 0x11 && nor.cell[(256 + 2 * blocks) * (int)AT25SL_BLOCK] == 0x22 && !nor.wrong, "stays in its area");
    }
    /* A last byte that looks erased is found again */
    fresh(0, 2);
    size_t len = make(1, 300);
    CHECK(frame[len - 1] == 0xFF && store_append(&s, frame, len) == 0, "ends like erased memory");
    uint64_t end = s.end;
    restart();
    CHECK(store_open(&s, 0) == 0 && s.end > end && end == STORE_HEAD + len + 1, "the end is behind the mark");
    for (int i = 0; i < 260; i++) { /* the end of the data at every place of a page, then a restart */
        fresh(0, 2);
        frame[0] = 1;
        for (int k = 0; k < 2; k++) CHECK(store_append(&s, frame, (size_t)(k ? i + 1 : 230)) == 0, "short pieces");
        end = s.end, restart();
        CHECK(store_open(&s, 0) == 0 && s.end % 256 == 0 && s.end > end && s.end <= end + 512, "a new page after a restart");
    }
    /* A block that is full to the last byte */
    fresh(0, 2);
    memset(frame, 1, sizeof frame);
    for (uint32_t room = AT25SL_BLOCK - STORE_HEAD; room;) {
        size_t now = room < RECORD_MAX ? room : RECORD_MAX;
        CHECK(store_append(&s, frame, now) == 0, "fill");
        room -= (uint32_t)now;
    }
    CHECK(s.end == AT25SL_BLOCK && nor.erases == 1, "not one byte wasted");
    restart(), store_open(&s, 0);
    CHECK(s.end == AT25SL_BLOCK, "a full block after a restart");
    CHECK(store_append(&s, frame, 5) == 0 && s.end == AT25SL_BLOCK + STORE_HEAD + 5, "and goes on in the next");

    for (uint32_t over = 0; over < 2; over++) { /* a frame that fits exactly, and one that is a byte too long */
        fresh(0, 2);
        for (int i = 0; i < 31; i++) store_append(&s, frame, 2048);
        uint32_t room = AT25SL_BLOCK - (uint32_t)s.end;
        CHECK(store_append(&s, frame, room + over) == 0 && s.end == (over ? AT25SL_BLOCK + STORE_HEAD + room + 1 : AT25SL_BLOCK), "the last byte of a block");
    }

    /* The supply goes away in every single transfer, also while a block is erased */
    for (int i = 1; i <= 240; i++) {
        nearly_full();
        nor.cut_in = i;
        while (!nor.dead && store_append(&s, frame, make(rnd() % 8 == 0, 2048)) == 0) next++;
        if (nor.dead && store_append(&s, frame, make(0, 100)) == 0) CHECK(0, "no supply, but it says saved");
        restart();
        CHECK(at25sl_init(&chip) == 0 && store_open(&s, 1) == 0 && s.born == 1234, "opens after a cut");
        collect();
        uint32_t last = keeps ? kept[keeps - 1].seq : 0;
        CHECK((last == next - 1 || last == next) && in_a_row(last), "cut in transfer %d: last frame %u, saved %u", i, last, next - 1);
        next = last + 1;
        for (int k = 0; k < 12; k++, next++) CHECK(store_append(&s, frame, make(0, 2048)) == 0, "goes on");
        collect();
        CHECK(in_a_row(next - 1), "and nothing is lost afterwards, cut in transfer %d", i);
    }
    /* The bus fails once: said so, and the same frame can be written again */
    for (int i = 1; i <= 100; i++) {
        nearly_full();
        nor.fail_in = i;
        for (int k = 0; k < 8; k++, next++) {
            size_t one = make(0, 2048);
            int e = store_append(&s, frame, one);
            CHECK(e == 0 || e == STORE_FAILED, "says so");
            if (e) CHECK(store_append(&s, frame, one) == 0, "second try, transfer %d", i);
        }
        CHECK(!nor.fail_in, "the failure came");
        collect();
        for (int k = 1; k < keeps; k++) CHECK(kept[k].seq == kept[k - 1].seq + 1 || kept[k].seq == kept[k - 1].seq, "no hole");
        CHECK(kept[keeps - 1].seq == next - 1, "the last one is there");
    }
    for (int i = 1; i <= 40; i++) { /* the next frame is another one: it goes behind the broken one, into the same block */
        fresh(3, 3), next = 5;
        CHECK(store_append(&s, frame, make(0, 100)) == 0, "first");
        next++, make(0, 2048), nor.fail_in = i;
        (void)store_append(&s, frame, 1500);
        nor.fail_in = 0;
        CHECK(store_append(&s, frame, make(0, 700)) == 0 && s.end < AT25SL_BLOCK, "another frame after a failure in transfer %d", i);
        collect();
        CHECK(kept[0].seq == 5 && kept[keeps - 1].seq == 6, "both there");
    }
    for (int i = 1; i <= 25; i++) { /* open and read say so too */
        fresh(3, 3), next = 5, store_append(&s, frame, make(0, 100)), restart(), nor.fail_in = i;
        int e = store_open(&s, 1);
        CHECK(nor.fail_in || e == STORE_FAILED || nor.asleep == false, "open, transfer %d", i);
        nor.fail_in = 0;
        if (e) CHECK(store_open(&s, 1) == 0, "open again");
        for (int k = 1; k <= 2; k++) {
            uint64_t pos = 0;
            s.checked = UINT32_MAX, at25sl_read(&chip, 0, mem, 1), nor.fail_in = k;
            CHECK(store_read(&s, &pos, mem, 50) == STORE_FAILED && pos == 0, "read");
        }
    }
    /* A worn block is left out, and what it held before is not read again as new */
    for (int k = 0; k < 8; k++) {
        int worn = k % 4;
        fresh(8, 4);
        for (int i = 0; i < 1500; i++, next++) {
            if (i == 200) *(k < 4 ? &nor.bad_block : &nor.dead_block) = 8 + worn;
            CHECK(store_append(&s, frame, make(0, 1000)) == 0, "goes around the worn block");
            if (i % 100 == 99) { collect(); CHECK(in_a_row(next), "worn block %d after %d", worn, i); }
        }
        uint64_t low = s.low;
        restart();
        CHECK(store_open(&s, 1) == 0 && s.low >= low, "open with a worn block");
        collect();
        CHECK(in_a_row(next - 1), "worn block %d after a restart", worn);
    }
    for (int line = 0; line < 2; line++) { /* a dead line looks like empty memory. Starting again at 0 would erase the oldest data */
        fresh(8, 4), nor.gone = true, nor.line = line ? 0xFF : 0;
        CHECK(store_append(&s, frame, 100) == STORE_FAILED && store_open(&s, 1) == STORE_FAILED, "a dead line");
    }

    /* Positions */
    fresh(0, 2);
    uint64_t pos = 0;
    CHECK(store_read(&s, &pos, mem, 100) == 0, "nothing there");
    for (int i = 0; i < 400; i++, next++) store_append(&s, frame, make(0, 1000));
    CHECK(store_read(&s, &pos, mem, 100) == 100 && pos == s.low && s.low > 0 && mem[0] == 'R', "an old position moves to the oldest data");
    pos = s.end + 1;
    CHECK(store_read(&s, &pos, mem, 100) == STORE_BAD_ARG, "a position from the future");
    pos = s.end;
    CHECK(store_read(&s, &pos, mem, 0) == STORE_BAD_ARG && store_read(&s, &pos, mem, 1) == 0, "at the end");
    CHECK(store_append(&s, frame, 0) == STORE_BAD_ARG && store_append(&s, frame, RECORD_MAX + 1) == STORE_BAD_ARG, "length");
    store_t t = {.chip = &chip, .first = 511, .blocks = 2};
    CHECK(store_open(&t, 1) == STORE_BAD_ARG, "past the end of the chip");
    t.first = 0, t.blocks = 1;
    CHECK(store_open(&t, 1) == STORE_BAD_ARG, "one block is not enough");
    /* Another area, or a copy in the wrong place, is not ours */
    t = (store_t){.chip = &chip, .first = 0, .blocks = 2, .area = 8};
    CHECK(store_open(&t, 55) == 0 && t.end == 0 && t.born == 55, "the area number counts");
    fresh(0, 3), store_append(&s, frame, 100), memcpy(nor.cell + AT25SL_BLOCK, nor.cell, 200), restart();
    CHECK(store_open(&s, 1) == 0 && s.low == 0 && s.end < 1000, "a head in the wrong place");
    fresh(0, 3), store_append(&s, frame, 100), nor.cell[5] ^= 1, restart();
    CHECK(store_open(&s, 77) == 0 && s.end == 0 && s.born == 77, "a damaged head");
    /* One damaged head in the middle costs that block, not the older ones */
    fresh(0, 5);
    for (; s.end < 4 * AT25SL_BLOCK; next++) store_append(&s, frame, make(0, 1000));
    nor.cell[2 * AT25SL_BLOCK + 4] ^= 1, restart();
    CHECK(store_open(&s, 1) == 0 && s.low == 0, "still finds the oldest");
    collect();
    CHECK(kept[0].seq == 0 && kept[keeps - 1].seq == next - 1 && keeps < (int)next, "both sides are readable");

    /* Wipe */
    fresh(4, 3);
    for (int i = 0; i < 300; i++, next++) store_append(&s, frame, make(0, 1000));
    nor.fail_in = 5;
    CHECK(store_wipe(&s, 4321) == STORE_FAILED, "a wipe that fails says so");
    CHECK(store_wipe(&s, 4321) == 0 && nor.asleep && s.end == 0 && s.low == 0 && s.born == 4321, "wiped");
    bool blank = true;
    for (size_t i = 4 * AT25SL_BLOCK; i < 7 * AT25SL_BLOCK; i++) blank &= nor.cell[i] == 0xFF;
    CHECK(blank, "nothing is left");
    CHECK(store_append(&s, frame, make(0, 10)) == 0, "usable");
    restart();
    CHECK(store_open(&s, 1) == 0 && s.born == 4321, "the new filling has a new number");
    CHECK(!nor.wrong, "%ld orders at a wrong moment", nor.wrong);
    return check_done();
}
