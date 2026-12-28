/* Gives the stored data to a phone. The phone remembers how far it got and asks from there, so the ring keeps no list of phones and a
 * broken connection costs nothing. Messages: docs/record-format.md. This makes and reads messages; the radio is yours. */
#pragma once
#include "store.h"

#define SEND_MIN 64u /* smallest message that the radio must take, both ways. Large messages are much faster: 244 bytes fit one packet */
#define SEND_AREAS 3u
typedef enum { SEND_ALL = 0, SEND_NO_CHARGER, SEND_STOPPED, SEND_FAILED, SEND_OTHER_MEMORY, SEND_BAD_REQUEST, SEND_NOT_SECURE } send_end_t;

typedef struct {
    store_t *store;
    bool charger_only; /* for raw data: radio on the cell costs battery life */
} send_area_t;
typedef struct {
    send_area_t area[SEND_AREAS];
    int areas;
    /* private */
    int now; /* area that is being sent, or -1 */
    uint64_t pos;
    bool state, over;
    uint8_t over_area, why;
} send_t;

/* False when there are too many areas, or two with the same number */
bool send_init(send_t *s, const send_area_t *areas, int count);
/* A message from the phone. secure: the connection is encrypted AND the phone is a known one. Without that nothing leaves the ring */
void send_request(send_t *s, const uint8_t *msg, size_t len, bool secure);
/* The next message for the phone, or 0 when there is nothing to say. Call it whenever the radio has room, and keep the message until the radio
 * took it. cap: at least SEND_MIN. time_us: clock of the processor, so that the phone can translate the times of the frames.
 * Never call this and store_append() at the same time from two threads */
size_t send_next(send_t *s, uint8_t *out, size_t cap, bool charging, int64_t time_us);
/* The connection is gone */
void send_reset(send_t *s);
