"""Breaks the code on purpose, one place at a time. A fault that the tests do not notice is a hole in the tests."""
import os
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
FAULTS = {
    "max86141": [
        ("0xC0)", "0x40)"), ("0x28 | p->flash", "0x2C | p->flash"), ("0x28 | p->flash", "0x2B"), ("SEQ_NO_LIGHT = 0xA", "SEQ_NO_LIGHT = 0x9"),
        ("TRY(set(c, LED4_PA, 0));", "TRY(set(c, LED4_PA, 40));"), ("i ? 6 : p->ext_clock ? 8 : 7", "i ? 2 : p->ext_clock ? 8 : 7"),
        ("(ch ? 6 : 0)", "(ch ? 5 : 0)"), ("i ? 0 : A_FULL", "A_FULL"), ("b2 << 4 | b1", "b1 << 4 | b2"),
        ("for (int i = d->chips - 1; i >= 0; i--)", "for (int i = 0; i < d->chips; i++)"),
        ("if (lost || cnt[i] > FIFO_ITEMS)", "if (cnt[i] > FIFO_ITEMS)"),
        ("if (m < n || m - n > per)", "n = m < n ? m : n; if (m - n > per)"),
        ("r->settling = d->changing && r->n >= d->settle_from;", "r->settling = false;"),
        ("(uint32_t)items_per_round(d) + 2;", "(uint32_t)items_per_round(d) - 1;"), ("want > (float)top ? top", "want > (float)top ? 255"),
        ("if (id != 0x25)", "if (0)"), ("return got == v ? MAX86141_OK : MAX86141_BUS;", "return MAX86141_OK;"),
        ("TRY(set(c, RANGE1, 0x15));", "TRY(set(c, RANGE1, 0x3F));"), ("0x04 | FLUSH", "0x04"), ("(b[0] & 7) << 16", "(b[0] & 3) << 16"),
        ("(uint8_t)(p->rate << 3)", "(uint8_t)(p->rate << 3 | 1)"), ("if (st != LP_MODE)", "if (0)"),
        ("mark_rounds(d) : 1) - 1", "mark_rounds(d) : 1)"),
        ("    memcpy(d->pa, d->next_pa, sizeof d->pa);\n    d->changing = false;\n    for", "    for"),
        ("-20 * log10f", "-10 * log10f"), ("72.4f", "76.4f"), ("{43.8f", "{53.8f"), ("na < MAX86141_MOST_NA ? na : MAX86141_MOST_NA", "na"),
        ("!(pulse > 0 && pulse <= 1) || ", ""), (" || !(noise > 0 && noise <= 1)", ""), ("if (!flash_ok(flash) || ", "if ("), ("if (cost < least)", "if (cost > least)"),
        ("if (!flash_ok(p->flash))", "if (0)"), ("!light_ok(p->light_na[p->slot[s].led - 1])", "0"), ("p->slot[s].led != MAX86141_DARK && !light_ok", "!light_ok"),
        ("own[0] < own[1] ? own[0] : own[1]", "own[0]"), ("!d->plan.far[led - 1] ? top", "1 ? top"), ("|| !light_ok(light_na))", ")"), ("if (full > 0.75f)", "if (0)"),
        ("if (got < 1 && full >= 0.35f)", "if (0)"), ("return k < most ? k : most;", "return k;"), ("got >= 0.8f && got <= 1.25f", "got >= 0.5f && got <= 2.0f"),
        ("    memset(d->aimed, 0, sizeof d->aimed);\n    if (!any)", "    if (!any)"), ("led < MAX86141_LED1 || led > MAX86141_LED3 || ", ""),
    ],
    "lis2dux12": [
        ("ID = 0x47", "ID = 0x44"), ("if (i == 50)", "if (0)"), ("0.061f", "0.122f"), ("d->head + MARK - 1", "d->head + MARK"),
        ("if (on != ctrl5(d))", "if (0)"), ("if (st[0] & OVERRUN)", "if (0)"), ("p[0] >> 3 != TAG_ACCEL || ", ""),
        (" || d->head - d->tail == LIS2DUX12_QUEUE", ""), ("p[2 + 2 * a] << 8", "p[2 + 2 * a] << 7"), ("left -= now", "left -= BURST + 1"),
        ("return got == v ? LIS2DUX12_OK : LIS2DUX12_BUS;", "return LIS2DUX12_OK;"), ("TRY(set(d, FIFO_CTRL, 0)); /* bypass", "/* bypass"),
        ("WAKE_MS = 25", "WAKE_MS = 20"), ("BDU_FIFO_EN = 0x28", "BDU_FIFO_EN = 0x20"), ("XL_ONLY | MARK", "MARK"),
        ("return again(d, true);", "return again(d, false);"), ("? 0 : 1 << 2", "? 1 << 2 : 1 << 2"), ("TRY(put(d, EN_DEVICE_CONFIG, 1));", ""),
        ("rate != LIS2DUX12_25HZ_ULTRALOW && (", "("),
        ("    TRY(set(d, CTRL5, 0));\n    TRY(set(d, CTRL1, IF_ADD_INC));", "    TRY(set(d, CTRL1, IF_ADD_INC));"),
    ],
    "tmp119": [
        ("(v & 0x0FFF) != 0x117", "v != 0x117"), ("(v & 0x0FFF) != 0x117", "0"), ("ASLEEP = 0x0400", "ASLEEP = 0x0000"),
        ("if (!(v & READY))", "if (0)"), ("if (raw == NO_RESULT)", "if (0)"), ("!(v & MODE) || ", ""), (" || (v & (KEPT & ~MODE)) != AVERAGE_8", ""),
        ("(c < 0 ? -64 : 64)", "0"),
        ("return (v & KEPT) == (ASLEEP | AVERAGE_8) ? TMP119_OK : TMP119_BUS;", "return TMP119_OK;"),
    ],
    "beats": [
        ("0.5f * (a - c) / bend", "0"), ("0.5f * top[w / 2]", "0.02f * top[w / 2]"), ("SHORTEST 0.30f", "SHORTEST 0.05f"), ("if (b > last)", "if (0)"),
        ("0.2f * x[2]", "9 * x[2]"), ("&& good(at, n, i + 1)", ""), ("!isfinite(light[i])", "0"), ("if (found == cap)", "if (0)"),
        ("from + 5 > n - 1 ? n - 6 : from", "from"), ("pairs < MIN_PAIRS", "pairs < 0"), ("n < MIN_PAIRS + 2", "0"), ("if (!(limit > 0))", "if (0)"),
        ("- drift * (float)(i - middle)", ""), ("i <= middle && x > high", "x > high && 0"), ("middle + reach > n - 2 || ", ""), ("before < 0 || middle - reach < 1 ||", ""),
        ("share[kept / 2]", "share[kept - 1]"), ("if (high > 0)", "if (1)"), ("k = 1; k + 1 < count", "k = 1; k < count"),
    ],
    "oxygen": [
        ("same > 0 ? same : 0", "1"), ("sqrtf(rr / ii)", "sqrtf(ii / rr)"), ("return same > 0;", "return true;"), ("ri / sqrtf(rr * ii)", "fabsf(ri) / sqrtf(rr * ii)"),
        ("sqrtf(ii / count) < SMALLEST || ", ""), (" || sqrtf(rr / count) < SMALLEST", ""), ("isfinite(red[i]) && ", ""), (" && ir[i] > 0", ""),
        ("n > (int)(60 * hz)", "0"), ("0.5f * hz", "3.0f * hz"), ("red[i + half + 1] - red[i - half]", "0"),
    ],
    "duty": [
        ("WAKE_AFTER = 60", "WAKE_AFTER = 5"), ("WAKE_AFTER = 60", "WAKE_AFTER = 600"), ("d->awake - (d->awake > 0)", "d->awake"),
        ("in->charging || ", ""), (" || in->battery <= EMPTY", ""), ("in->battery <= LOW ? &duty_saver : &d->plan", "&d->plan"), ("&& d->moved", ""),
        ("d->moved = d->moved && !look;", ""), ("CHECK_EVERY - 1", "CHECK_EVERY"), ("*at < window", "*at <= window"), ("bool look = d->check_at == 0", "bool look = true"),
        ("p->rest_window_s <= p->rest_every_s", "true"), ("p->oxygen_every_s && p->day_window_s", "p->day_window_s"), ("oxygen ? DUTY_OXYGEN : ", ""),
        ("d->still >= p->rest_after_s", "d->still >= 60u * p->rest_after_s"),
    ],
    "clockfit": [
        ("round < 5", "round < 1"), ("ENOUGH = 8", "ENOUGH = 48"), ("dn <= 0 || dt <= 0 ||", ""), ("(int32_t)(sample - f->n0)", "((double)sample - f->n0)"),
        ("slope < low ? low : slope > high ? high : slope", "f->nominal"), ("before < 0 ? before : 0", "0"),
        ("f->count += f->count < CLOCKFIT_PAIRS", "f->count++, f->count = f->count > 9 ? 9 : f->count"),
    ],
    "record": [
        ("un(b + HEAD + n, 4))", "un(b + HEAD + n, 4) && 0)"), ("if (left < RECORD_OVERHEAD + n)", "if (left < HEAD + n)"),
        ("cap >= RECORD_OVERHEAD + len", "cap >= HEAD + len"), ("open = p < open ? p : open;", ""),
        ("r[i].n != r[0].n + (uint32_t)i || ", ""), (" || memcmp(r[i].pa, r[0].pa, sizeof r[0].pa)", ""), ("r[i].clipped << 1", "r[i].clipped"),
        ("            continue; /* a damaged length", "            break; /* a damaged length"), ("(uint16_t)s[i].xyz[a], 2)", "(uint16_t)s[i].xyz[a], 1)"),
        ("s[i].n != s[0].n + (uint32_t)i", "0"), ("le(p, 0x8000, 2);", "le(p, 0, 2);"), ("return v >= low && v <= high;", "return v <= high;"),
        ("return v >= low && v <= high;", "return v >= low;"), ("field(b + 8, m->ratio_thousandths", "field(b + 6, m->ratio_thousandths"),
        ("b[14] = m->flags", "b[14] = 0"), ("*b = (uint8_t)max86141_flash_us(p->flash);", "*b = 0;"), ("4 + 2u * p->slots))\n", "3 + 2u * p->slots))\n"), ("1 + 16u * (unsigned)count))\n", "16u * (unsigned)count))\n"),
    ],
    "record:pack": [
        ("*at | m : *at & ~m", "*at | m : *at"), ("2 * (uint32_t)-d - 1", "2 * (uint32_t)-d"),
        ("order < i ? order : i", "order"), ("3 * (a - b)", "2 * (a - b)"), ("k = PLAIN, guess", "k = 0, guess"), ("put(b, 0, 1), put(b, e[i], k)", "put(b, e[i], k), put(b, 0, 1)"),
        ("c.base = best ? first : mean;", ""), ("ORDERS = 4", "ORDERS = 1"), ("guess > 1 ? guess - 2 : 0", "guess"),
        ("size < least)\n            least = size, best = order", "0)\n            least = size, best = order"), ("CHUNK = 32", "CHUNK = 16"),
        ("return b->bit <= b->cap ? b->bit / 8 : 0;", "return b->bit / 8;"), ("8 * (most - head)", "8 * most"), ("p->count == RECORD_PACK_ROUNDS || ", ""),
        ("(p->count + 1) * paths > RECORD_PACK_VALUES || ", ""), ("r->n != p->first + (uint32_t)p->count ||", ""), (" ||\n        memcmp(p->pa, r->pa, sizeof p->pa)", ""),
        ("p->v[i] > MAX86141_FULL", "0"), ("marked |= p->marks[i] != 0;", "marked = p->marks[i] != 0;"), ("put(&b, p->marks[i], 2)", "put(&b, p->marks[i] >> 1, 2)"),
        ("p->first = r->n, ", ""), ("a->axis] + 32768", "a->axis] + 32767"), ("count > 255 || !room(cap, 7)", "count > 256 || !room(cap, 7)"),
        ("p->count < 1 || !room(cap, 13)", "!room(cap, 13)"), ("p->count < 1 || !room(cap, 13)", "p->count < 1"),
        ("    for (int i = 0; i < count; i++)\n        if (s[i].n != s[0].n + (uint32_t)i)\n            return 0;\n    uint8_t *h", "    uint8_t *h"),
    ],
    "at25sl": [
        ("READ = 0x13", "READ = 0x03"), ("PROGRAM = 0x12", "PROGRAM = 0x02"), ("ERASE = 0xDC", "ERASE = 0xD8"), ("24 - 8 * i", "16 - 8 * i"),
        ("PROTECTED1 = 0x7C", "PROTECTED1 = 0x3C"), ("PROTECTED2 = 0x40", "PROTECTED2 = 0"), ("PROTECTED3 = 0x04", "PROTECTED3 = 0"),
        ("PROGRAM_MS = 8", "PROGRAM_MS = 2"), ("ERASE_MS = 1000", "ERASE_MS = 500"), ("    d->unsure = true;\n    return AT25SL_BUS;", "    return AT25SL_BUS;"),
        ("d->awake && !d->unsure", "d->awake"), ("d->bus.sleep_ms(d->bus.ctx, 1); /* takes 20 us */", ""), ("d->unsure; ms += 10", "0; ms += 10"),
        ("return v & ENABLED ? failed(d) : AT25SL_OK;", "return AT25SL_OK;"), ("(v & (BUSY | ENABLED)) == ENABLED", "1"),
        ("d->unsure = true; /* after a restart", "/* after a restart"), ("d->rx[1] != 0x1F || ", ""), (" || d->rx[2] != 0x6A", ""), (" || d->rx[3] != 0x01", ""),
        ("AT25SL_PAGE - addr % AT25SL_PAGE", "AT25SL_PAGE"), ("if (memcmp(d->rx + 5, data, now))", "if (0)"), ("addr >= AT25SL_BYTES || ", ""), (" || addr % AT25SL_BLOCK", ""),
        ("if (addr > AT25SL_BYTES || n > AT25SL_BYTES - addr)", "if (addr + n > AT25SL_BYTES)"), ("    d->awake = false;\n    return AT25SL_OK;", "    return AT25SL_OK;"),
        ("    if (d->unsure)\n        TRY(wake(d));\n", ""), ("return at25sl_sleep(d);", "return AT25SL_OK;"), ("TRY(enable(d));\n    address(d, ERASE", "address(d, ERASE"),
    ],
    "store": [
        ("h[3] == s->area && ", ""), (" && un(h + 12) == record_crc32(h, 12)", ""), ("(used == AT25SL_PAGE) + 1", "1"),
        ("(p + (used == AT25SL_PAGE) + 1) * AT25SL_PAGE", "p * AT25SL_PAGE + used"), ("if (s->end > (number + 1) * BLOCK)", "if (0)"), ("number > newest)", "number < newest)"), ("newest = number, s->born = b", "newest = number"),
        ("number + (uint64_t)s->blocks > newest && ", ""), ("&& number < oldest", ""), ("at25sl_init(s->chip) ? STORE_FAILED : ", ""), ("s->blocks < 2 || ", ""),
        ("(uint32_t)s->first + s->blocks > AT25SL_BYTES", "(uint32_t)s->first > AT25SL_BYTES"), ("(number + 1 - s->blocks) * BLOCK;", "(number - s->blocks) * BLOCK;"),
        ("+ (frame[len - 1] == 0xFF)", "+ 0"), ("if (s->lost) {", "if (0) {"), ("used + all > BLOCK", "used + all > BLOCK + 1"), ("used + all > BLOCK", "used + all >= BLOCK"),
        ("if (e != AT25SL_BAD_WRITE) {", "if (1) {"), ("TRIES = 4", "TRIES = 1"), ("s->end = (s->end / BLOCK + 1) * BLOCK; /* a worn", "/* a worn"),
        ("*pos > s->end || cap < 1", "cap < 1"), ("*pos > s->end || cap < 1", "*pos > s->end"), ("if (*pos < s->low)", "if (0)"), ("if (!ok || number != now || born != s->born)", "if (0)"),
        ("!ok || number != now || ", "!ok || "), ("? (now + 1) * BLOCK - *pos : s->end - *pos", "? s->end - *pos : s->end - *pos"), ("i < s->blocks && !e", "i < s->blocks - 1u && !e"),
        ("s->low = s->end = 0, s->born = born, s->checked = NOTHING, s->lost = false;\n    (void)", "s->low = s->end = 0;\n    (void)"), ("len < 1 || ", ""), (" || len > RECORD_MAX", ""),
        ("    int e = append(s, frame, len);\n    (void)at25sl_sleep(s->chip);", "    int e = append(s, frame, len);"), ("le(h + 8, s->born)", "le(h + 8, 0)"),
    ],
    "send": [
        ("if (!secure)", "if (0)"), ("s->area[s->now].charger_only && !charging", "0"), ("s->area[s->now].charger_only && !charging", "!charging"), ("areas[k].store->area == areas[i].store->area", "0"),
        ("count > (int)SEND_AREAS", "count > 9 + (int)SEND_AREAS"), ("(uint32_t)un(msg + 2, 4) != s->area[i].store->born || ", ""), (" || un(msg + 6, 6) > s->area[i].store->end", ""),
        ("i < s->areas && s->area", "s->area"), ("len == 12 && ", ""), ("if (cap < SEND_MIN)", "if (0)"),
        ("else if (s->pos != from) {", "else if (0) {"), ("s->pos += (unsigned)got;", ""), ("        s->over = false;\n        out[0]", "        out[0]"), ("out + HEAD, cap - HEAD", "out + HEAD, cap"),
        ("        (void)at25sl_sleep(a->chip);", ""), ("        (void)at25sl_sleep(s->area[before].store->chip);", "        ;"), ("        (void)at25sl_sleep(s->area[s->now].store->chip);", "        ;"),
        ("s->now = -1, s->state = s->over = false;", "s->state = s->over = false;"), ("        s->state = false;\n", ""), ("p += 17", "p += 16"), ("le(p + 5, a->low, 6)", "le(p + 5, 0, 6)"),
        ("le(out + 4, (uint64_t)time_us, 8);", ""), ("len > 1 ? msg[1] : 0", "msg[1]"), ("(got = store_read(a, &s->pos, out + HEAD, cap - HEAD)) < 0", "(got = store_read(a, &s->pos, out + HEAD, cap - HEAD)) < -9"),
    ],
    "pulse": [
        ("0.85f * best", "0.1f * best"), ("0.85f * best", "1.0f * best"), ("isfinite(light[i])", "true"), ("p->count < PULSE_WINDOW)\n        return", "0)\n        return"),
        ("1 - 0.7f * same", "1"), ("60.0f * PULSE_HZ / period", "60.0f * PULSE_HZ / beat"), ("LAG_MIN = 6", "LAG_MIN = 9"), ("LAG_MAX = 43", "LAG_MAX = 36"),
    ],
}


def noticed(module, old, new):
    with tempfile.TemporaryDirectory() as t:
        t = pathlib.Path(t)
        for f in (ROOT / "src").glob("*.c"):
            text = f.read_text()
            if f.stem == module.split(":")[0]:
                assert text.count(old) >= 1, f"{module}: not in the code any more: {old}"
                text = text.replace(old, new, 1)
            (t / f.name).write_text(text)
        cmd = [os.environ.get("CC", "cc"), "-std=c11", "-O1", "-w", "-D_DEFAULT_SOURCE", "-D_DARWIN_C_SOURCE", "-fsanitize=address,undefined",
               "-fno-sanitize-recover=all", f"-I{ROOT}/include", f"-I{ROOT}/tests", str(ROOT / f"tests/test_{module.split(':')[-1]}.c"),
               *map(str, t.glob("*.c")), "-lm", "-o", str(t / "t")]
        built = subprocess.run(cmd, capture_output=True, text=True)
        assert built.returncode == 0, built.stderr
        try:
            return subprocess.run([str(t / "t")], capture_output=True, timeout=120).returncode != 0
        except subprocess.TimeoutExpired:
            return True


missed = total = 0
for module, faults in FAULTS.items():
    if sys.argv[1:] and module.split(":")[-1] not in sys.argv[1:]:
        continue
    if noticed(module, "", ""):
        sys.exit(f"{module}: the tests fail without any planted fault, so they prove nothing")
    for old, new in faults:
        total += 1
        ok = noticed(module, old, new)
        missed += not ok
        if not ok:
            print(f"MISSED | {module} | {old.strip()[:70]!r} -> {new.strip()[:50]!r}", flush=True)
print(f"{total} faults planted, {missed} missed")
sys.exit(missed != 0)
