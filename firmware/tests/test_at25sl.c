#include "at25sl_sim.h"
#include "check.h"

static at25sl_t d;
static uint8_t model[AT25SL_BLOCK], back[AT25SL_BLOCK], data[3000];
static void fresh(void) {
    nsim_new();
    d = (at25sl_t){.bus = {nsim_xfer, nsim_sleep, 0}};
}
static int job(int what) {
    return what == 0 ? at25sl_init(&d) : what == 1 ? at25sl_erase(&d, 0x1FF0000) : what == 2 ? at25sl_write(&d, 0x1FF00F0, data, 700)
         : what == 3 ? at25sl_read(&d, 0x1FF0000, back, 700) : at25sl_sleep(&d);
}
int main(void) {
    for (size_t i = 0; i < sizeof data; i++) data[i] = (uint8_t)rnd();
    fresh();
    CHECK(at25sl_init(&d) == 0 && nor.asleep && !nor.wrong, "a good chip starts and sleeps");
    CHECK(at25sl_init(&d) == 0 && nor.asleep && !nor.wrong, "a second start, asleep");
    for (int i = 0; i < 3; i++) {
        fresh(), nor.id[i] ^= 0x80;
        CHECK(at25sl_init(&d) == AT25SL_WRONG_CHIP, "wrong id %d", i);
    }
    for (int i = 0; i < 2; i++) {
        fresh(), nor.gone = true, nor.line = i ? 0xFF : 0;
        CHECK(at25sl_init(&d) == (i ? AT25SL_BUS : AT25SL_WRONG_CHIP), "no chip");
        CHECK(at25sl_write(&d, 0, data, 10) == AT25SL_BUS && at25sl_erase(&d, 0) == AT25SL_BUS, "no chip takes data");
    }
    for (int i = 0; i < 24; i++) {
        bool locks = (i < 8 && i >= 2 && i < 7) || i == 14 || i == 18;
        fresh();
        *(i < 8 ? &nor.sr1 : i < 16 ? &nor.sr2 : &nor.sr3) = (uint8_t)(1 << i % 8);
        if (i > 1) CHECK(at25sl_init(&d) == (locks ? AT25SL_LOCKED : 0), "protection bit %d", i);
    }
    fresh(), nor.busy_until = 0.79; /* the processor restarted in the middle of an erase */
    CHECK(at25sl_init(&d) == 0 && nor.t >= 0.79 && !nor.wrong, "waits for the old job");

    /* Random writes against a copy, across pages, in the last block, which needs an address of four bytes */
    fresh(), at25sl_init(&d);
    const uint32_t base = AT25SL_BYTES - AT25SL_BLOCK;
    memset(nor.cell + base, 0x55, AT25SL_BLOCK), nor.cell[base - 1] = 0x12, nor.cell[base - 0x1000000] = 0x34;
    CHECK(at25sl_erase(&d, base) == 0 && nor.cell[base] == 0xFF && nor.cell[AT25SL_BYTES - 1] == 0xFF && nor.cell[base - 1] == 0x12, "erases its block only");
    nor.erase_s = 0.8, nor.page_s = 0.0055; /* the slowest chip that the datasheet allows */
    CHECK(at25sl_erase(&d, base) == 0, "a slow chip");
    memset(model, 0xFF, sizeof model);
    for (size_t at = 0; at < AT25SL_BLOCK;) {
        size_t len = 1 + (size_t)rnd() % 900, room = AT25SL_BLOCK - at;
        len = len < room ? len : room;
        memcpy(model + at, data + rnd() % 2000, len);
        CHECK(at25sl_write(&d, base + (uint32_t)at, model + at, len) == 0, "write at %zu", at);
        at += len;
    }
    CHECK(!memcmp(nor.cell + base, model, sizeof model), "the chip holds what it was given");
    CHECK(at25sl_read(&d, base, back, sizeof back) == 0 && !memcmp(back, model, sizeof back), "all in one read");
    for (int i = 0; i < 300; i++) {
        size_t at = (size_t)rnd() % AT25SL_BLOCK, len = (size_t)rnd() % 800;
        len = len < AT25SL_BLOCK - at ? len : AT25SL_BLOCK - at;
        CHECK(at25sl_read(&d, base + (uint32_t)at, back, len) == 0 && !memcmp(back, model + at, len), "read");
    }
    CHECK(nor.cell[base - 0x1000000] == 0x34 && !nor.wrong, "%ld orders at a wrong moment", nor.wrong);
    CHECK(at25sl_sleep(&d) == 0 && nor.asleep, "sleeps");
    CHECK(at25sl_read(&d, base, back, 5) == 0 && !memcmp(back, model, 5) && !nor.wrong, "wakes by itself");

    /* What must be refused or noticed */
    CHECK(at25sl_read(&d, AT25SL_BYTES - 1, back, 2) == AT25SL_BAD_ARG && at25sl_write(&d, AT25SL_BYTES - 1, data, 2) == AT25SL_BAD_ARG, "past the end");
    CHECK(at25sl_read(&d, AT25SL_BYTES + 1, back, 0) == AT25SL_BAD_ARG && at25sl_write(&d, UINT32_MAX, data, 2) == AT25SL_BAD_ARG, "far past the end");
    CHECK(at25sl_erase(&d, 256) == AT25SL_BAD_ARG && at25sl_erase(&d, AT25SL_BYTES) == AT25SL_BAD_ARG, "erase in the wrong place");
    fresh(), at25sl_init(&d), memset(nor.cell, 0, 100);
    CHECK(at25sl_write(&d, 50, data, 100) == AT25SL_BAD_WRITE, "not erased before");
    fresh(), at25sl_init(&d), nor.bad_block = 3;
    memset(data, 0xFF, 10);
    CHECK(at25sl_write(&d, 3 * AT25SL_BLOCK, data, 10) == AT25SL_BAD_WRITE, "a worn cell");
    fresh(), at25sl_init(&d), at25sl_read(&d, 0, back, 1), nor.asleep = true;
    CHECK(at25sl_write(&d, 0, data, 10) == AT25SL_BUS, "asleep without our knowledge");
    fresh(), at25sl_init(&d), at25sl_read(&d, 0, back, 1);
    nor.page_s = 100;
    double t = nor.t;
    CHECK(at25sl_write(&d, 0, data, 10) == AT25SL_BUS && nor.t - t < 0.02, "a page that never ends");
    fresh(), at25sl_init(&d), nor.erase_s = 100, t = nor.t;
    CHECK(at25sl_erase(&d, 0) == AT25SL_BUS && nor.t - t > 0.8 && nor.t - t < 1.2, "an erase that never ends");

    fresh(), at25sl_init(&d), nor.deaf = true;
    CHECK(at25sl_erase(&d, 0) == AT25SL_BUS, "an erase that never began");
    CHECK(at25sl_read(&d, 5, back, SIZE_MAX) == AT25SL_BAD_ARG && at25sl_write(&d, 5, data, SIZE_MAX) == AT25SL_BAD_ARG, "a length without end");

    /* Every transfer fails once: always reported */
    for (int what = 0; what < 5; what++) {
        fresh(), at25sl_init(&d);
        if (what == 4) at25sl_read(&d, 0, back, 1);
        long before = nor.xfers;
        CHECK(job(what) == 0, "job %d", what);
        int count = (int)(nor.xfers - before);
        CHECK(count > 0, "uses the bus");
        for (int i = 1; i <= count; i++) {
            fresh(), at25sl_init(&d);
            if (what == 4) at25sl_read(&d, 0, back, 1);
            nor.fail_in = i;
            CHECK(job(what) == AT25SL_BUS, "job %d, transfer %d", what, i);
        }
    }
    /* A transfer fails while the chip erases: the next job waits for the end instead of reading nonsense */
    for (int i = 1; i <= 6; i++) {
        fresh(), nor.cell[70000] = 0x42, at25sl_init(&d), nor.fail_in = i;
        CHECK(at25sl_erase(&d, 0) == AT25SL_BUS, "erase, transfer %d", i);
        CHECK(at25sl_read(&d, 70000, back, 1) == 0 && back[0] == 0x42 && !nor.wrong, "read after a failed erase, transfer %d", i);
        CHECK(at25sl_erase(&d, 0) == 0 && at25sl_sleep(&d) == 0 && nor.asleep, "again");
        nor.fail_in = 5;
        CHECK(at25sl_erase(&d, 0) == AT25SL_BUS && at25sl_sleep(&d) == 0 && nor.asleep && !nor.wrong, "sleeps after it");
    }
    /* The supply goes away in any transfer of a write: never "done" when the data is not there */
    for (int i = 1; i <= 25; i++)
        for (int line = 0; line < 2; line++) {
            fresh(), at25sl_init(&d), nor.cut_in = i, nor.line = line ? 0xFF : 0;
            int e = at25sl_write(&d, 100, data, 700);
            CHECK(e != 0 || !memcmp(nor.cell + 100, data, 700), "cut in transfer %d", i);
        }
    return check_done();
}
