#include "beats.h"
#include <math.h>
#include <stdlib.h>

enum { WINDOWS = 64, MIN_PAIRS = 20 };
#define SHORTEST 0.30f /* seconds: 200 beats a minute */
#define LONGEST 2.0f   /* 30 beats a minute */

static int by_size(const void *a, const void *b) {
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}
/* How fast the light falls at sample i, over 80 ms and a little smoothed. Blood arrives quickly, so the steepest point is sharp and
 * easier to time than the top of the wave. */
static float fall(const float *x, int i, int k) {
    return 0.5f * (x[i - k] - x[i + k]) + 0.25f * (x[i - k - 1] - x[i + k - 1] + x[i - k + 1] - x[i + k + 1]);
}
int beats_find(const float *light, int n, float hz, float *at, int cap) {
    if (!(hz >= 20 && hz <= 200) || n < (int)(4 * hz) || n > BEATS_SAMPLES || cap < 1)
        return -1;
    for (int i = 0; i < n; i++)
        if (!isfinite(light[i]))
            return -1;
    int k = (int)(0.04f * hz + 0.5f);
    k = k < 1 ? 1 : k;
    /* Limit: half of a typical beat. The largest fall in each two seconds holds one beat at least, the middle one is typical */
    float top[WINDOWS];
    int step = (int)(2 * hz), w = 0;
    for (int a = 0; a + step <= n && w < WINDOWS; a += step, w++) {
        top[w] = 0;
        for (int i = a < k + 1 ? k + 1 : a; i < a + step && i < n - k - 1; i++) {
            float f = fall(light, i, k);
            top[w] = f > top[w] ? f : top[w];
        }
    }
    qsort(top, (size_t)w, sizeof *top, by_size);
    float limit = 0.5f * top[w / 2], last = 0;
    if (!(limit > 0))
        return 0;
    int found = 0;
    for (int i = k + 2; i < n - k - 2; i++) {
        float a = fall(light, i - 1, k), b = fall(light, i, k), c = fall(light, i + 1, k);
        if (b < limit || b < a || b <= c)
            continue;
        float bend = a - 2 * b + c, t = ((float)i + (bend < 0 ? 0.5f * (a - c) / bend : 0)) / hz; /* top of the curve through three points */
        if (found && t - at[found - 1] < SHORTEST) { /* two in one beat: keep the steeper */
            if (b > last)
                at[found - 1] = t, last = b;
            continue;
        }
        if (found == cap)
            break;
        at[found++] = t, last = b;
    }
    return found;
}
static bool good(const float *at, int n, int i) { /* interval i, from beat i to i + 1: like its neighbours? */
    float x[5], own = at[i + 1] - at[i];
    if (own < SHORTEST || own > LONGEST)
        return false;
    int from = i - 2 < 0 ? 0 : i - 2;
    from = from + 5 > n - 1 ? n - 6 : from;
    for (int j = 0; j < 5; j++)
        x[j] = at[from + j + 1] - at[from + j];
    qsort(x, 5, sizeof *x, by_size);
    return fabsf(own - x[2]) < 0.2f * x[2]; /* a missed or an extra beat is further off than this */
}
bool beats_hrv(const float *at, int n, hrv_t *out) {
    *out = (hrv_t){0};
    if (n < MIN_PAIRS + 2)
        return false;
    float sum = 0, squares = 0;
    int pairs = 0;
    for (int i = 0; i + 1 < n; i++) {
        if (!good(at, n, i))
            continue;
        sum += at[i + 1] - at[i];
        out->intervals++;
        if (i + 2 < n && good(at, n, i + 1)) { /* only real neighbours count */
            float d = (at[i + 2] - at[i + 1]) - (at[i + 1] - at[i]);
            squares += d * d;
            pairs++;
        }
    }
    out->kept = (float)out->intervals / (float)(n - 1);
    if (pairs < MIN_PAIRS)
        return false;
    out->bpm = 60.0f * (float)out->intervals / sum;
    out->rmssd_ms = 1000.0f * sqrtf(squares / (float)pairs);
    return true;
}
float beats_share(const float *light, int n, float hz, const float *at, int count) {
    float share[BEATS_MAX];
    int kept = 0, reach = (int)(0.25f * hz + 0.5f);
    for (int k = 1; k + 1 < count && k < BEATS_MAX; k++) { /* brightest before the fall, darkest after it, noise smoothed a little */
        int before = (int)(at[k - 1] * hz + 0.5f), middle = (int)(at[k] * hz + 0.5f), after = (int)(at[k + 1] * hz + 0.5f);
        if (before < 0 || middle - reach < 1 || middle + reach > n - 2 || after > n - 1 || after <= before)
            continue;
        float drift = (light[after] - light[before]) / (float)(after - before); /* breathing: the same place on two waves */
        float high = 0, low = INFINITY;
        for (int i = middle - reach; i <= middle + reach; i++) {
            float x = 0.25f * light[i - 1] + 0.5f * light[i] + 0.25f * light[i + 1] - drift * (float)(i - middle);
            if (i <= middle && x > high)
                high = x;
            if (i >= middle && x < low)
                low = x;
        }
        if (high > 0)
            share[kept++] = high > low ? (high - low) / high : 0;
    }
    if (!kept)
        return 0;
    qsort(share, (size_t)kept, sizeof *share, by_size);
    return share[kept / 2];
}
