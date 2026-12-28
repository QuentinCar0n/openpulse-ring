/* Keeps recording frames in the memory chip: an endless row of bytes, of which the chip holds the newest part.
 * When the area is full, the oldest block goes. A power cut costs the frame that was being written, never an older one. */
#pragma once
#include "at25sl.h"
#include "record.h"

enum {
    STORE_OK = 0,
    STORE_FAILED = -1, /* the chip does not answer or takes nothing. Not saved: try the same frame again later */
    STORE_BAD_ARG = -2
};
#define STORE_HEAD 16u      /* bytes at the start of each block, see docs/record-format.md */
#define STORE_MAX_POS 0xFFFFFFFFFFFFu

/* One area. Give minutes and raw data an area each, so that raw data can never push out minutes. Areas may share a chip but not a block.
 * A position counts all bytes since the area was wiped: block number times 65536, plus the place in the block */
typedef struct {
    at25sl_t *chip;
    uint16_t first, blocks; /* at least 2 */
    uint8_t area;           /* your number for it */
    /* set by store_open() */
    uint32_t born;          /* tells one filling of the memory from another */
    uint64_t low, end;      /* oldest position, and the one behind the newest byte */
    uint32_t checked;
    bool lost;
} store_t;

/* Fill in chip, first, blocks and area. Finds the end of the data, in about 0.1 s. born: a random number, used only when the area is empty */
int store_open(store_t *s, uint32_t born);
/* One whole frame. Now and then this erases a block and then takes 0.4 s, at most about 1 s. Leaves the chip asleep */
int store_append(store_t *s, const uint8_t *frame, size_t len);
/* Bytes from *pos on, at most cap, 0 at the end. Moves *pos ahead when the data there is gone, but not past what it returns: add the result
 * yourself. Between the frames there are block heads and unused bytes, which record_next() skips. Leaves the chip awake */
int store_read(store_t *s, uint64_t *pos, uint8_t *out, size_t cap);
/* Erases everything, for example before the ring changes hands. 0.4 s a block. Call again when it fails. born: another random number */
int store_wipe(store_t *s, uint32_t born);
