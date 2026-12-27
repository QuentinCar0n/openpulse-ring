#include "pulse.h"
#include "check.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
static double noise(void) { return rnd() / (double)RND_MAX * 2 - 1; }
static pulse_t p;
/* paths see the same beat with different strength, a slow drift, noise, and movement */
static bool run(double bpm, int paths, double jitter, double steps_hz, double steps_g, double leak, float *out, float *sure) {
    pulse_init(&p, paths);
    double phase = noise() * 3;
    for (int i = 0; i < 260; i++) {
        double t = i / 25.0, w = 2 * M_PI * bpm / 60 * t + phase, step = sin(2 * M_PI * steps_hz * t);
        float x[PULSE_PATHS], g[3] = {0, 0, (float)(1 + steps_g * step)};
        for (int k = 0; k < paths; k++)
            x[k] = (float)(1000 * (k + 1) * (1 + .02 * sin(.9 * t) - (.004 + .002 * (k % 3)) * (sin(w) + .5 * sin(2 * w + 1)) + leak * step * (k % 2 ? 1 : -.6) + jitter * noise()));
        CHECK(pulse_push(&p, x, g), "push");
    }
    return pulse_read(&p, out, sure);
}
int main(void) {
    float bpm = 0, sure = 0, x[PULSE_PATHS] = {0}, g[3] = {0, 0, 1};
    CHECK(!pulse_init(&p, 0) && !pulse_init(&p, 17) && !pulse_push(&p, x, g), "path count");
    pulse_init(&p, 4);
    for (int i = 0; i < PULSE_WINDOW; i++) {
        CHECK(!pulse_read(&p, &bpm, &sure), "no answer before the window is full");
        pulse_push(&p, x, g);
    }
    CHECK(!pulse_read(&p, &bpm, &sure), "darkness has no pulse");
    pulse_init(&p, 4);
    for (int i = 0; i < PULSE_WINDOW - 1; i++) {
        float beat[4] = {0};
        for (int k = 0; k < 4; k++) beat[k] = (float)(1000 + 5 * sin(2 * M_PI * 1.2 * i / 25));
        pulse_push(&p, beat, g);
        CHECK(!pulse_read(&p, &bpm, &sure), "a clear pulse, but the window is not full");
    }
    x[2] = NAN;
    CHECK(!pulse_push(&p, x, g) && p.count == 0, "not a number: start over");
    double worst = 0;
    for (int paths = 1; paths <= 16; paths += 5)
        for (double b = 38; b <= 215; b += 1.7) {
            CHECK(run(b, paths, .001, 0, 0, 0, &bpm, &sure), "%.1f found", b);
            double off = fabs((double)bpm - b);
            worst = off > worst ? off : worst;
            CHECK(off < 2, "%d paths, %.1f bpm: %.1f", paths, b, (double)bpm);
            CHECK(sure > .6f, "%.1f bpm: confidence %.2f", b, (double)sure);
        }
    printf("quiet wrist: at most %.2f bpm off\n", worst);
    /* noise without pulse must not look sure */
    int fooled = 0;
    for (int k = 0; k < 300; k++) {
        pulse_init(&p, 8);
        for (int i = 0; i < 200; i++) {
            float y[8];
            for (int j = 0; j < 8; j++) y[j] = (float)(1000 + 10 * noise());
            pulse_push(&p, y, g);
        }
        fooled += pulse_read(&p, &bpm, &sure) && sure > .5f;
    }
    CHECK(fooled == 0, "sure about noise %d times of 300", fooled);
    /* steps stronger than the pulse, in their own rhythm: the answer may be the steps, but then it must not be sure */
    for (int k = 0; k < 100; k++) {
        double hz = 1.4 + .014 * k;
        CHECK(run(75, 8, .001, hz, .4, .05, &bpm, &sure) == false || sure < .5f || fabs((double)bpm - 75) < 4, "steps at %.2f Hz taken for a pulse, confidence %.2f", hz, (double)sure);
    }
    return check_done();
}
