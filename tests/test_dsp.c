/* SPDX-License-Identifier: MPL-2.0 */
#include "test.h"
#include "dsp.h"
SUITE(dsp)
{
    float x;
    NEAR(sin1(0.0f), 0, 0.001); NEAR(sin1(0.25f), 1, 0.002); NEAR(sin1(0.75f), -1, 0.002);
    NEAR(mtof(69), 440, 0.1); NEAR(p2(3), 8, 0.001);
    for (x = -1; x <= 1; x += 0.01f) {
        NEAR(foldf(x, 0), x, 0);
        CHECK(foldf(x, 1) >= -1.001f && foldf(x, 1) <= 1.001f);
    }
    NEAR(pm_limit(440, 880), 3.378, 0.01);
    NEAR(pm_limit(8000, 16000), 0, 0);
    NEAR(pm_limit(55, 55), 4, 0);
}
SUITE(env)
{
    env_t e = {0};
    int i, ms = 0;
    float v = 0, peak = 0;
    env_on(&e);
    for (i = 0; i < 44100 / 5; i++) {
        if (!(i % CTLN)) env_tick(&e, 10, 50, 0.5f, 20);
        v = env_run(&e);
        if (v > peak) peak = v;
        if (v >= 0.99f && !ms) ms = i / 44 + 1;
    }
    CHECK(ms > 0 && ms < 15);
    LESS(peak, 1.001);
    NEAR(v, 0.5, 0.02);
    env_off(&e);
    for (i = 0; i < 44100 * 60 / 1000; i++) {
        if (!(i % CTLN)) env_tick(&e, 10, 50, 0.5f, 20);
        v = env_run(&e);
    }
    LESS(v, 0.001);
}
