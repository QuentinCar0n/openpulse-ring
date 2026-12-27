/* Recording format: a row of frames, each with its own checksum. See docs/record-format.md.
 * A power cut or a damaged block costs the frames it touches, never the ones after them. */
#pragma once
#include "lis2dux12.h"
#include "max86141.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RECORD_VERSION 1
#define RECORD_OVERHEAD 22
#define RECORD_MAX_PAYLOAD 2048
#define RECORD_MAX (RECORD_OVERHEAD + RECORD_MAX_PAYLOAD)

typedef enum { RECORD_INFO = 1, RECORD_PLAN, RECORD_LIGHT, RECORD_MOTION, RECORD_TEMPERATURE, RECORD_EVENT, RECORD_GAP, RECORD_MINUTES,
               RECORD_LIGHT_PACKED, RECORD_MOTION_PACKED } record_type_t;
typedef enum { RECORD_GAP_LIGHT = 1, RECORD_GAP_MOTION = 2, RECORD_GAP_STORAGE = 3 } record_gap_t;

/* One minute in 16 bytes, for the long memory of the ring: 250 days take 6 MB. A field without a value holds RECORD_NOTHING */
#define RECORD_NOTHING INT32_MIN
#define RECORD_MINUTES_MAX 120
enum { RECORD_WORN = 1, RECORD_RESTING = 2, RECORD_CHARGING = 4 }; /* flags */
typedef struct {
    int32_t bpm_tenths;      /* 0 to 3000 */
    int32_t confidence;      /* percent */
    int32_t rmssd_tenths;    /* tenths of a millisecond, at most 6000 */
    int32_t centi_celsius;   /* -4000 to 10000 */
    int32_t ratio_thousandths; /* red against infrared, see oxygen.h. Not an oxygen level. At most 5000 */
    int32_t motion_mg;       /* mean change of the acceleration, at most 32000 */
    int32_t battery;         /* percent */
    uint8_t flags;
} record_minute_t;

typedef struct {
    uint8_t type;    /* may be a type that this version does not know: skip it */
    uint32_t seq;
    int64_t time_us;
    const uint8_t *payload; /* inside the buffer that was searched */
    size_t len;
} record_t;

/* Writers. All return the size of the frame in out, or 0 when it does not fit or an argument is wrong; out is then unusable.
 * seq: one more for every frame of a recording, so that a reader sees what is missing. time_us: clock of the processor. */
size_t record_info(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, uint16_t board, const char *firmware);
size_t record_plan(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, const max86141_plan_t *p, int chips);
/* Rounds must follow each other and share the same LED currents. time_us is the time of the first */
size_t record_light(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, const max86141_round_t *r, int count, int slots, int chips);
size_t record_motion(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, const lis2dux12_sample_t *s, int count,
                     lis2dux12_rate_t rate, lis2dux12_range_t range);

/* Packed: every value comes back exactly, in far fewer bytes. Collect rounds, then write them as one frame:
 *   if (!record_light_add(&p, &round)) { save(record_light_packed(...)); record_light_begin(...); record_light_add(&p, &round); }
 * A frame is lost as a whole when it is damaged or when the power goes before it is written, so do not wait too long */
#define RECORD_PACK_ROUNDS 250
#define RECORD_PACK_VALUES 800
typedef struct {
    uint32_t first;
    uint8_t pa[2][3], slots, chips;
    int count;
    uint8_t marks[RECORD_PACK_ROUNDS];
    uint32_t v[RECORD_PACK_VALUES];
} record_light_pack_t;
bool record_light_begin(record_light_pack_t *p, int slots, int chips);
/* False when the round does not belong into this frame: it is full, a round is missing before this one, or a current changed */
bool record_light_add(record_light_pack_t *p, const max86141_round_t *r);
/* time_us is the time of the first round. Always fits into RECORD_MAX. 0 when it is empty or a value has more than 19 bits */
size_t record_light_packed(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, const record_light_pack_t *p);
/* At most 255 samples that follow each other. Leave out blocks in which nothing moved: the sample numbers show it */
size_t record_motion_packed(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, const lis2dux12_sample_t *s, int count,
                            lis2dux12_rate_t rate, lis2dux12_range_t range);
/* Minutes that follow each other without a hole. time_us is the start of the first. False values are refused, not cut */
size_t record_minutes(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, const record_minute_t *m, int count);
size_t record_temperature(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, int16_t centi_celsius);
size_t record_event(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, uint8_t code);
size_t record_gap(uint8_t *out, size_t cap, uint32_t seq, int64_t time_us, record_gap_t source);

/* Next good frame at or after *pos. Moves *pos behind it. False when none is left; *pos is then where an unfinished frame may
 * begin, so more data can be added there. Damaged bytes are skipped. */
bool record_next(const uint8_t *buf, size_t len, size_t *pos, record_t *out);
uint32_t record_crc32(const uint8_t *data, size_t len); /* the common CRC-32, as in zlib */
