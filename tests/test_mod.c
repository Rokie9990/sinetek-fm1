/* SPDX-License-Identifier: MPL-2.0 */
#include "test.h"
#include "mod.h"
SUITE(params)
{
    int i, j;
    patch_t p;
    sound_t s;
    NEAR(param_val(P_S1 + O_RATIO, 0), 0.25, 0.001); NEAR(param_val(P_S1 + O_RATIO, 127), 16, 0.01);
    NEAR(param_val(P_S1 + O_RATIO, 42), 1, 0);
    NEAR(param_val(P_L1RATE, 127), 200, 0.5); NEAR(param_val(P_L1RATE, 0), 0.05, 0.001);
    for (i = 0; i < P_N; i++) {
        CHECK(PARAMS[i].id && PARAMS[i].label && PARAMS[i].unit && PARAMS[i].def <= param_max(i));
        for (j = 0; j < i; j++) CHECK(strcmp(PARAMS[i].id, PARAMS[j].id));
        for (j = 1; j <= param_max(i); j++) CHECK(param_val(i, (uint8_t)j) >= param_val(i, (uint8_t)(j - 1)));
    }
    patch_init(&p, ENG_SINE4);
    p.p[P_S1 + O_FIXED] = 1, p.p[P_S1 + O_RATIO] = 127;
    sound_load(&s, &p);
    NEAR(osc_hz(&s, 0, 69), 8000, 20);
    sound_set(&s, P_S1 + O_FIXED, 0);
    NEAR(osc_hz(&s, 0, 69), 440 * 16, 20);
}

#define N (4 * 44100)
static float o[N];
static void run(patch_t *p, int dst, uint32_t seed, float bpm)
{
    static mod_t m; static sound_t s;
    int i;
    sound_load(&s, p);
    mod_init(&m, seed);
    mod_note(&m, 1);
    for (i = 0; i < N; i++) {
        if (!(i % CTLN)) mod_tick(&m, &s, bpm, 0);
        mod_run(&m, &s);
        o[i] = m.out[dst];
    }
}
static uint8_t rate_for(float hz) { int i; for (i = 0; i < 127 && param_val(P_L1RATE, (uint8_t)i) < hz; i++) {} return (uint8_t)i; }
SUITE(mod)
{
    patch_t p; float hz; static float a[N];
    memset(&p, 0, sizeof p);
    patch_init(&p, ENG_SINE4);
    memset(p.c, 0, sizeof p.c);
    p.c[0] = (conn_t){SRC_LFO1, DST_CUT, 100};
    p.p[P_L1SYNC] = 5;                                        /* 1 mesure */
    run(&p, DST_CUT, 1, 180); NEAR(t_freq(o, N), 0.75, 0.0075);
    p.p[P_L1SYNC] = 0, p.p[P_L1RATE] = rate_for(100), hz = param_val(P_L1RATE, p.p[P_L1RATE]);
    run(&p, DST_CUT, 1, 180); NEAR(t_freq(o, N), 30, 1);
    p.c[0].dst = DST_S1 + M_PITCH;
    run(&p, DST_S1 + M_PITCH, 1, 180); NEAR(t_freq(o, N), hz, 1);
    LESS(0.8, t_peak(o + 4410, N - 4410));
    p.c[0] = (conn_t){SRC_LFO1, DST_RES, 60}, p.c[1] = (conn_t){SRC_LFO1, DST_RES, -60};
    run(&p, DST_RES, 1, 180); LESS(t_peak(o, N), 1e-5);
    /* pas d'auto-modulation */
    memset(p.c, 0, sizeof p.c);
    p.p[P_L1RATE] = 60;
    p.c[0] = (conn_t){SRC_LFO1, DST_CUT, 100};
    run(&p, DST_CUT, 1, 180); memcpy(a, o, sizeof a);
    p.c[1] = (conn_t){SRC_LFO1, DST_L1RATE, 100}, p.c[2] = (conn_t){SRC_LFO1, DST_L1AMT, 100};
    run(&p, DST_CUT, 1, 180); LESS(t_diff(a, o, N), 1e-6);
    p.c[1].src = SRC_LFO2;
    run(&p, DST_CUT, 1, 180); LESS(0.01, t_diff(a, o, N));
    /* hasard : la graine decide */
    memset(p.c, 0, sizeof p.c);
    p.c[0] = (conn_t){SRC_RAND, DST_CUT, 100};
    run(&p, DST_CUT, 7, 180); memcpy(a, o, sizeof a);
    run(&p, DST_CUT, 7, 180); CHECK(!memcmp(a, o, sizeof a));
    run(&p, DST_CUT, 8, 180); LESS(0.001, t_diff(a, o, N));
}
