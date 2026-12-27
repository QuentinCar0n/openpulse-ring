#include "pulse.h"
#include <math.h>
#include <string.h>

/* 220 beats a minute is one beat in 6.8 samples, 35 is one in 42.9 */
enum { LAG_MIN = 6, LAG_MAX = 43, LAGS = 101 };

bool pulse_init(pulse_t *p, int paths) {
    memset(p, 0, sizeof *p);
    if (paths < 1 || paths > PULSE_PATHS)
        return false;
    p->paths = paths;
    return true;
}
bool pulse_push(pulse_t *p, const float *light, const float g[3]) {
    float m = sqrtf(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
    bool ok = p->paths > 0 && isfinite(m);
    for (int i = 0; i < p->paths; i++)
        ok = ok && isfinite(light[i]);
    if (!ok) {
        p->count = p->next = 0;
        return false;
    }
    for (int i = 0; i < p->paths; i++)
        p->light[i][p->next] = light[i];
    p->motion[p->next] = m;
    p->next = (p->next + 1) % PULSE_WINDOW;
    p->count += p->count < PULSE_WINDOW;
    return true;
}
/* Oldest first, slow changes and single-sample noise taken out. Returns the typical size of what is left */
static float clean(const float *ring, int next, float *out) {
    float x[PULSE_WINDOW], sum = 0;
    for (int i = 0; i < PULSE_WINDOW; i++)
        x[i] = ring[(next + i) % PULSE_WINDOW];
    float power = 0;
    for (int i = 0; i < PULSE_WINDOW; i++) {
        int a = i - 12 < 0 ? 0 : i - 12, b = i + 12 >= PULSE_WINDOW ? PULSE_WINDOW - 1 : i + 12;
        sum = 0;
        for (int k = a; k <= b; k++)
            sum += x[k];
        float left = i ? x[i - 1] : x[i], right = i + 1 < PULSE_WINDOW ? x[i + 1] : x[i];
        out[i] = 0.25f * left + 0.5f * x[i] + 0.25f * right - sum / (float)(b - a + 1);
        power += out[i] * out[i];
    }
    return sqrtf(power / PULSE_WINDOW);
}
/* How much the signal looks like itself, moved by lag samples: 1 = the same, 0 = not at all */
static void likeness(const float *x, float *r) {
    for (int lag = 0; lag < LAGS; lag++) {
        float xy = 0, xx = 0, yy = 0;
        for (int i = 0; i + lag < PULSE_WINDOW; i++)
            xy += x[i] * x[i + lag], xx += x[i] * x[i], yy += x[i + lag] * x[i + lag];
        float d = sqrtf(xx * yy);
        r[lag] = d > 0 ? xy / d : 0;
    }
}
static bool top(const float *r, int lag) { return r[lag] >= r[lag - 1] && r[lag] > r[lag + 1]; }
static float between(const float *r, int lag) { /* peak of the curve through three points */
    float bend = r[lag - 1] - 2 * r[lag] + r[lag + 1];
    return bend < 0 ? (float)lag + 0.5f * (r[lag - 1] - r[lag + 1]) / bend : (float)lag;
}
bool pulse_read(const pulse_t *p, float *bpm, float *confidence) {
    if (p->count < PULSE_WINDOW)
        return false;
    float x[PULSE_WINDOW], r[LAGS], all[LAGS] = {0}, weights = 0;
    for (int i = 0; i < p->paths; i++) {
        float mean = 0;
        for (int k = 0; k < PULSE_WINDOW; k++)
            mean += fabsf(p->light[i][k]) / PULSE_WINDOW;
        if (clean(p->light[i], p->next, x) <= 1e-6f * mean) /* a dark or stuck path has nothing to say */
            continue;
        likeness(x, r);
        float best = 0;
        for (int lag = LAG_MIN; lag <= LAG_MAX; lag++)
            best = top(r, lag) && r[lag] > best ? r[lag] : best;
        float weight = best * best; /* paths with a clear rhythm lead */
        for (int lag = 0; lag < LAGS; lag++)
            all[lag] += weight * r[lag];
        weights += weight;
    }
    if (weights <= 0)
        return false;
    for (int lag = 0; lag < LAGS; lag++)
        all[lag] /= weights;
    float best = 0;
    for (int lag = LAG_MIN; lag <= LAG_MAX; lag++)
        best = top(all, lag) && all[lag] > best ? all[lag] : best;
    int beat = 0; /* two beats look as regular as one: take the shortest that is nearly as good */
    for (int lag = LAG_MIN; lag <= LAG_MAX && !beat; lag++)
        beat = top(all, lag) && all[lag] >= 0.85f * best ? lag : 0;
    if (!beat || best <= 0)
        return false;
    float period = between(all, beat);
    for (int k = 2; (float)k * period + 2 < LAGS - 1; k++) { /* later beats measure the same period more finely */
        int at = (int)((float)k * period + 0.5f), found = 0;
        for (int lag = at - 1; lag <= at + 1; lag++)
            found = top(all, lag) && all[lag] > 0.5f * best ? lag : found;
        if (!found)
            break;
        period = between(all, found) / (float)k;
    }
    *bpm = 60.0f * PULSE_HZ / period;
    *confidence = best > 1 ? 1 : best;
    float moving = clean(p->motion, p->next, x);
    if (moving > 0.02f) { /* g */
        likeness(x, r);
        int at = (int)(period + 0.5f);
        float same = r[at] > r[at - 1] ? r[at] : r[at - 1];
        same = r[at + 1] > same ? r[at + 1] : same;
        *confidence *= same > 0 ? 1 - 0.7f * same : 1; /* steps and heart in one rhythm: impossible to tell apart here */
        *confidence *= moving > 0.3f ? 0.5f : 1;
    }
    return true;
}
