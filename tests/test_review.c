/* SPDX-License-Identifier: MPL-2.0 */
/* Les defauts trouves a la relecture : chacun a son test. */
#include "test.h"
#include "lab.h"
#define N 8192
static track_t t;
static float a[N], b[N], r[N];

/* le LFO suit le temps reel, meme quand les notes forcent des reglages en avance */
SUITE(tempo)
{
    static float x[10 * 44100], y[10 * 44100];
    static mod_t m; sound_t s; patch_t p; int i, k, n;
    memset(&p, 0, sizeof p), patch_init(&p, ENG_SINE4), memset(p.c, 0, sizeof p.c);
    p.p[P_L1SYNC] = 7;
    p.c[0] = (conn_t){SRC_LFO1, DST_CUT, 100}, p.c[1] = (conn_t){SRC_LFO1, DST_S1 + M_LEVEL, 100};
    sound_load(&s, &p);
    for (k = 0; k < 2; k++) {
        float *o = k ? y : x;
        mod_init(&m, 1), n = 0;
        for (i = 0; i < 10 * 44100; i++) {
            if (!n-- || (k && !(i % 1837))) n = CTLN - 1, mod_tick(&m, &s, 175, 0);
            mod_run(&m, &s), o[i] = m.out[DST_CUT];
            if (i == 10 * 44100 - 1) NEAR(m.out[DST_S1 + M_LEVEL], m.out[DST_CUT], .05);     /* les deux copies du LFO restent ensemble */
        }
    }
    LESS(t_diff(x + 9 * 44100, y + 9 * 44100, 44100), .03);
}
/* glisser vers une note deja relachee la rejoue */
SUITE(liaison)
{
    patch_t p;
    memset(&p, 0, sizeof p), patch_init(&p, ENG_SINE4);
    p.p[P_S1 + O_SUS] = 127, p.p[P_S1 + O_REL] = 90;
    track_init(&t, 5), track_patch(&t, &p), track_on(&t, 45, 1, 0), track_render(&t, a, r, N, 175, 0);
    track_off(&t), track_render(&t, b, r, 2000, 175, 0);
    track_on(&t, 48, 1, 1);
    track_render(&t, b, r, N, 175, 0), track_render(&t, b, r, N, 175, 0);
    LESS(.7 * t_rms(a + N / 2, N / 2), t_rms(b + N / 2, N / 2));
}
/* changement brusque pendant une note : pas de saut plus fort que ceux du son lui-meme */
static int clic(const char *what, float *before, float *after, int bords)            /* bords : une onde a angles vifs a ses propres sauts ; seul compte le raccord */
{
    static float z[513]; double j, usual;
    if (bords) { j = fabs(after[0] - before[N - 1]); if (j > .06) printf("  %s : raccord %.3f\n", what, j); return j > .06; }
    z[0] = before[N - 1], memcpy(z + 1, after, 512 * sizeof *z);
    j = t_step(z, 49), usual = t_step(before + N / 2, N / 2);
    if (t_step(after + 49, N - 49) > usual) usual = t_step(after + 49, N - 49);       /* une fois le saut fondu */
    if (j > .06 && j > 2.5 * usual) { printf("  %s : saut %.3f, d'habitude %.3f\n", what, j, usual); return 1; }
    return 0;
}
SUITE(clics)
{
    static float al[N]; patch_t p, q; int i, j, k, large, bad = 0; double pire = 0, sien = 0; char w[64];
    memset(&p, 0, sizeof p), memset(&q, 0, sizeof q);
    for (i = 0; i < PRESET_N; i++) for (j = 0; j < PRESET_N; j++) {
        preset_get(i, &p), preset_get(j, &q);
        if (i == j || p.engine != ENG_SINE4 || q.engine != ENG_SINE4) continue;
        track_init(&t, 5), track_patch(&t, &p), track_on(&t, 45, 1, 0), track_render(&t, a, r, N, 175, 0);
        large = p.p[P_WIDE] || q.p[P_WIDE];
        if (large) for (k = 0; k < N; k++) al[k] = a[k], a[k] = .5f * (a[k] + r[k]);
        track_patch(&t, &q), track_render(&t, b, r, N, 175, 0);
        /* un son large : le centre ne saute pas ; un cote continue sa propre vibration, sans saut plus fort que les siens */
        if (large) { double s = fabs(b[0] - al[N - 1]), own = t_step(al + N / 2, N / 2); if (s > .06 && s > .6 * own) printf("  %s > %s : cote %.3f, d'habitude %.3f\n", p.name, q.name, s, own), bad++; if (s > pire) pire = s, sien = own; for (k = 0; k < N; k++) b[k] = .5f * (b[k] + r[k]); }
        snprintf(w, sizeof w, "%s > %s", p.name, q.name), bad += clic(w, a, b, p.p[P_W1] | p.p[P_W2] | p.p[P_W3] | p.p[P_W4] | q.p[P_W1] | q.p[P_W2] | q.p[P_W3] | q.p[P_W4]);
    }
    printf("  cotes, au pire : %.3f, le son lui-meme %.3f\n", pire, sien); NEAR(bad, 0, 0); bad = 0;
    for (i = 0; i < 8; i++) for (j = 0; j < 8; j++) if (i != j) {
        patch_init(&p, ENG_SINE4), p.p[P_ALGO] = (uint8_t)i;
        for (int k = 0; k < 4; k++) p.p[P_S1 + k * O_N + O_SUS] = 127;
        track_init(&t, 5), track_patch(&t, &p), track_on(&t, 45, 1, 0), track_render(&t, a, r, N, 175, 0);
        track_set(&t, P_ALGO, j), track_render(&t, b, r, N, 175, 0);
        snprintf(w, sizeof w, "cablage %d > %d", i + 1, j + 1), bad += clic(w, a, b, p.p[P_W1] | p.p[P_W2] | p.p[P_W3] | p.p[P_W4] | q.p[P_W1] | q.p[P_W2] | q.p[P_W3] | q.p[P_W4]);
    }
    NEAR(bad, 0, 0); bad = 0;
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) if (i != j) {
        patch_init(&p, ENG_SINE4), p.p[P_ALGO] = 6, p.p[P_DTYPE] = (uint8_t)i, p.p[P_DAMT] = 60;
        p.p[P_S1 + O_SUS] = 127;
        for (int k = 1; k < 4; k++) p.p[P_S1 + k * O_N + O_LEVEL] = 0;
        track_init(&t, 5), track_patch(&t, &p), track_on(&t, 45, 1, 0);
        track_render(&t, a, r, N - 1, 175, 0), a[N - 1] = a[N - 2];
        track_render(&t, a + N - 1, r, 1, 175, 0), track_render(&t, a, r, 7, 175, 0);       /* decale du bloc */
        track_render(&t, a, r, N, 175, 0);
        track_set(&t, P_DTYPE, j), track_render(&t, b, r, N, 175, 0);
        snprintf(w, sizeof w, "disto %d > %d", i, j), bad += clic(w, a, b, 0);
    }
    NEAR(bad, 0, 0);
}
/* une connexion qui passe par zero ne derange pas les autres */
SUITE(connexions)
{
    patch_t p; int i;
    memset(&p, 0, sizeof p), patch_init(&p, ENG_SINE4), memset(p.c, 0, sizeof p.c);
    p.p[P_ALGO] = 6, p.p[P_S1 + O_SUS] = 127, p.p[P_S1 + O_LEVEL] = 64;
    for (i = 1; i < 4; i++) p.p[P_S1 + i * O_N + O_LEVEL] = 0;
    p.p[P_L1RATE] = 40, p.p[P_L2RATE] = 40;
    p.c[0] = (conn_t){SRC_LFO1, DST_S1 + 4 + M_PITCH, 3}, p.c[1] = (conn_t){SRC_LFO2, DST_S1 + M_LEVEL, 80};
    track_init(&t, 5), track_patch(&t, &p), track_on(&t, 33, 1, 0);
    track_render(&t, a, r, N, 175, 0), track_render(&t, a, r, N, 175, 0);
    for (i = 0; i < 16; i++) track_conn(&t, 0, (conn_t){SRC_LFO1, DST_S1 + 4 + M_PITCH, (int8_t)(i & 1 ? 3 : 0)}), track_render(&t, b + i * 512, r, 512, 175, 0);
    LESS(t_step(b, N), 2 * t_step(a, N) + .003);
}
/* un kick long et sature s'eteint sans coupure */
SUITE(fin)
{
    patch_t p; int i, k; float l, q, last, worst;
    memset(&p, 0, sizeof p);
    for (k = 0; k < 8; k++) {
        preset_get(k, &p), p.p[P_GATE] = 127, p.p[P_D1] = p.p[P_D2] = 127;
        track_init(&t, 5), track_patch(&t, &p), track_on(&t, 31, 1, 0);
        for (i = 0, last = 0, worst = 0; i < 10 * 44100; i++) {
            int on = t.k.on;
            track_render(&t, &l, &q, 1, 175, 0);
            if (on && !t.k.on) worst = fabsf(l - last);
            last = l;
        }
        CHECK(!t.k.on); LESS(worst, .008);
    }
}
