#include "oxygen.h"
#include <math.h>

/* A pulse smaller than this part of the light is noise, not blood */
#define SMALLEST 0.0005f

bool oxygen_ratio(const float *red, const float *ir, int n, float hz, oxygen_t *out) {
    *out = (oxygen_t){0};
    if (!(hz >= 20 && hz <= 200) || n < (int)(4 * hz) || n > (int)(60 * hz))
        return false;
    int half = (int)(0.5f * hz); /* slow changes, such as breathing, go away with the mean of one second */
    float rr = 0, ii = 0, ri = 0, sum_r = 0, sum_i = 0;
    for (int i = 0; i < n; i++) {
        if (!(isfinite(red[i]) && isfinite(ir[i]) && red[i] > 0 && ir[i] > 0))
            return false;
        sum_r += i < 2 * half + 1 ? red[i] : 0, sum_i += i < 2 * half + 1 ? ir[i] : 0;
    }
    float width = (float)(2 * half + 1);
    for (int i = half; i + half < n; i++) {
        float r = red[i] * width / sum_r - 1, q = ir[i] * width / sum_i - 1;
        rr += r * r, ii += q * q, ri += r * q;
        if (i + half + 1 < n) {
            sum_r += red[i + half + 1] - red[i - half];
            sum_i += ir[i + half + 1] - ir[i - half];
        }
    }
    float count = (float)(n - 2 * half);
    if (sqrtf(ii / count) < SMALLEST || sqrtf(rr / count) < SMALLEST)
        return false;
    float same = ri / sqrtf(rr * ii);
    out->quality = same > 0 ? same : 0;
    out->ratio = sqrtf(rr / ii);
    return same > 0;
}
