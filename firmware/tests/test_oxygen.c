#include "oxygen.h"
#include "check.h"
#include "heart.h"
static float red[4000], ir[4000];
static heart_t h;
static double shrink_red = 1, shrink_ir = 1;
static void make(double ratio, double noise, double sway) { /* 25 Hz */
    for (int i = 0; i < 4000; i++) {
        double t = i / 25.0, b = 0.01 * heart_blood(&h, t), s = sway * sin(2 * M_PI * 0.7 * t), slow = 1 + 0.05 * sin(2 * M_PI * 0.05 * t);
        red[i] = (float)(20000 * slow * (1 - ratio * shrink_red * b - 0.01 * noise * heart_random() + s));
        ir[i] = (float)(45000 * slow * (1 - shrink_ir * b - 0.01 * noise * heart_random() - 0.3 * s));
    }
}
int main(void) {
    oxygen_t o;
    rnd_seed(8);
    heart_make(&h, 0.95, 0.03, 0.01);
    for (double r = 0.4; r < 1.6; r += 0.1) {
        make(r, 0, 0);
        CHECK(oxygen_ratio(red, ir, 1500, 25, &o) && fabs((double)o.ratio / r - 1) < 0.01 && o.quality > 0.995f, "ratio %.2f gives %.3f, quality %.4f", r, (double)o.ratio, (double)o.quality);
        make(r, 0.05, 0);
        CHECK(oxygen_ratio(red, ir, 1500, 25, &o) && fabs((double)o.ratio / r - 1) < 0.03 && o.quality > 0.95f, "noisy ratio %.2f gives %.3f, quality %.3f", r, (double)o.ratio, (double)o.quality);
    }
    make(0.6, 0, 0.003);
    CHECK(oxygen_ratio(red, ir, 1500, 25, &o) && o.quality > 0.2f && o.quality < 0.88f, "movement must show in the quality: %.3f", (double)o.quality);
    for (int c = 0; c < 2; c++) {
        *(c ? &shrink_red : &shrink_ir) = 0.02, make(0.6, 0, 0);
        CHECK(!oxygen_ratio(red, ir, 1500, 25, &o), "a pulse too small to be blood");
        shrink_red = shrink_ir = 1;
    }
    make(0.6, 0, 0);
    CHECK(oxygen_ratio(red, ir, 100, 25, &o) && !oxygen_ratio(red, ir, 99, 25, &o) && oxygen_ratio(red, ir, 1500, 25, &o) && !oxygen_ratio(red, ir, 1501, 25, &o), "length");
    CHECK(!oxygen_ratio(red, ir, 1500, 10, &o) && !oxygen_ratio(red, ir, 1500, NAN, &o), "rate");
    for (int k = 0; k < 4; k++) {
        static const float wrong[] = {NAN, INFINITY, 0, -5};
        for (int c = 0; c < 2; c++) {
            make(0.6, 0, 0), (c ? red : ir)[777] = wrong[k];
            CHECK(!oxygen_ratio(red, ir, 1500, 25, &o) && o.ratio == 0, "value %d", k);
        }
    }
    for (int i = 0; i < 4000; i++) red[i] = 100, ir[i] = 100;
    CHECK(!oxygen_ratio(red, ir, 1500, 25, &o), "no pulse");
    make(0.6, 0, 0);
    for (int i = 0; i < 4000; i++) red[i] = 100;
    CHECK(!oxygen_ratio(red, ir, 1500, 25, &o), "no pulse in red");
    make(0.6, 0, 0);
    for (int i = 0; i < 4000; i++) red[i] = 40000 - red[i];
    CHECK(!oxygen_ratio(red, ir, 1500, 25, &o), "colours against each other are not blood");
    return check_done();
}
