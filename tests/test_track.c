/* SPDX-License-Identifier: MPL-2.0 */
#include "test.h"
#include "import.h"
#define N 22050
static track_t t;
static float l[4 * N], r[4 * N], o[4 * N];
static void go(const patch_t *p, float note, int n)
{
    int i;
    track_init(&t, 5), track_patch(&t, p), track_on(&t, note, 1, 0);
    track_render(&t, l, r, n, 180, 0);
    for (i = 0; i < n; i++) o[i] = .5f * (l[i] + r[i]);
}
static float note_of(int e) { return e == ENG_KICK ? 31 : e == ENG_SINE4 ? 43 : 57; }
SUITE(macros)
{
    static float a[N]; patch_t p, q; int e, i, v;
    for (e = 0; e < 2; e++) {
        memset(&p, 0, sizeof p);
        patch_init(&p, e);
        p.p[P_L1RATE] = 75;
        p.c[0] = (conn_t){SRC_LFO1, 5, 50}, p.c[1] = (conn_t){SRC_LFO1, DST_CUT, -50};
        for (i = P_MORD; i <= P_BOUGE; i++) {
            q = p, q.p[i] = 0, go(&q, note_of(e), N), memcpy(a, o, sizeof a);
            for (v = 16; v < 128; v += 16) { q.p[i] = (uint8_t)v; go(&q, note_of(e), N); LESS(1e-4, t_diff(a, o, N)); memcpy(a, o, sizeof a); }
        }
        /* MORD a 0 : les modulateurs ne comptent plus ; BOUGE a 0 : les LFO non plus */
        q = p, q.p[P_MORD] = 0, q.c[0].src = 0, go(&q, note_of(e), N), memcpy(a, o, sizeof a);
        for (i = 1; i < 4; i++) if (!(e == ENG_KICK && i == 2) && !(e == ENG_SINE4 && i == 2)) q.p[P_S1 + i * O_N + O_LEVEL] = 0;
        go(&q, note_of(e), N); LESS(t_diff(a, o, N), 1e-6);
        q = p, q.p[P_BOUGE] = 0, go(&q, note_of(e), N), memcpy(a, o, sizeof a);
        q.c[0].src = q.c[1].src = 0, go(&q, note_of(e), N); LESS(t_diff(a, o, N), 1e-6);
        /* au neutre, MORD vaut 1 */
        NEAR(param_val(P_MORD, 64), 1, 0); NEAR(param_val(P_BOUGE, 64), 1, 1e-6);
    }
}
static uint32_t rs = 99;
static int rnd(int n) { nz(&rs); return (int)(rs % (uint32_t)n); }
static void sane(const char *what, int n)
{
    int ok = t_finite(l, n) && t_finite(r, n) && t_peak(l, n) <= 1 && t_peak(r, n) <= 1 && fabs(t_mean(o, n)) < .02;
    if (!ok) printf("  %s : crete %g, continu %g\n", what, t_peak(o, n), t_mean(o, n));
    CHECK(ok);
}
SUITE(fuzz)
{
    patch_t p; int i, j, e; char w[40];
    memset(&p, 0, sizeof p), smp_house();
    for (i = 0; i < 400; i++) {
        patch_init(&p, e = i % ENG_N);
        for (j = 0; j < P_N; j++) p.p[j] = (uint8_t)rnd(param_max(j) + 1);
        for (j = 0; j < 6; j++) p.c[j] = (conn_t){(uint8_t)rnd(SRC_N), (uint8_t)rnd(DST_N), (int8_t)(rnd(201) - 100)};
        snprintf(w, sizeof w, "son %d moteur %d", i, e);
        go(&p, (float)(20 + rnd(80)), N), sane(w, N);
    }
    for (e = 0; e < ENG_N; e++) for (i = 0; i < 2; i++) {
        patch_init(&p, e);
        for (j = 0; j < P_N; j++) p.p[j] = (uint8_t)(i ? param_max(j) : 0);
        for (j = 0; j < 6; j++) p.c[j] = (conn_t){(uint8_t)(i ? j + 1 : 0), (uint8_t)(j * 4), 100};
        snprintf(w, sizeof w, "tout a %s, moteur %d", i ? "fond" : "zero", e);
        go(&p, 40, N), sane(w, N);
    }
    /* potards tournes pendant une note tenue : ni valeur invalide ni saut */
    for (i = 0; i < P_N; i++) {
        if (PARAMS[i].steps || !(PARAMS[i].engines & 1)) continue;
        patch_init(&p, ENG_SINE4);
        p.p[P_ALGO] = 6, p.p[P_S1 + O_SUS] = 127;
        for (j = 1; j < 4; j++) p.p[P_S1 + j * O_N + O_LEVEL] = 0;
        track_init(&t, 5), track_patch(&t, &p), track_on(&t, 45, 1, 0);
        track_render(&t, l, r, 4410, 180, 0);
        for (j = 0; j < 128; j++) track_set(&t, i, j), track_render(&t, l + j * 172, r + j * 172, 172, 180, 0);
        CHECK(t_finite(l, 128 * 172));
        if ((i >= P_S1 && i < P_ALGO && ((i - P_S1) % O_N == O_SHAPE || (i - P_S1) % O_N == O_FB)) || i == P_DAMT || i == P_PLIE) continue;
        if (t_step(l, 128 * 172) >= .25) printf("  reglage %s\n", PARAMS[i].id);
        LESS(t_step(l, 128 * 172), .25);
    }
    /* changer de son pendant une note : pas de claquement */
    patch_init(&p, ENG_SINE4), p.p[P_S1 + O_SUS] = 127, go(&p, 33, N);
    { float last = l[N - 1]; patch_init(&p, ENG_KICK); track_patch(&t, &p); track_render(&t, l, r, 64, 180, 0); LESS(fabs(l[0] - last), .1); }
    track_set(&t, -1, 5), track_set(&t, 9999, 5), track_conn(&t, 9, (conn_t){1, 1, 1}), track_conn(&t, 0, (conn_t){99, 1, 1});
    CHECK(t.s.t.c[0].src != 99);
}
SUITE(patch)
{
    patch_t p, q, z; uint8_t b[PATCH_BYTES], c[PATCH_BYTES]; int i, j, loud = 0;
    memset(&p, 0, sizeof p), memset(&q, 0, sizeof q);
    CHECK(preset_get(3, &p));
    patch_write(&p, b);
    CHECK(patch_read(&q, b, PATCH_BYTES)); CHECK(!memcmp(&p, &q, sizeof p));
    z = q;
#define BAD(at, val) memcpy(c, b, sizeof c), c[at] = (uint8_t)(val), CHECK(!patch_read(&q, c, PATCH_BYTES)), CHECK(!memcmp(&q, &z, sizeof q))
    CHECK(!patch_read(&q, b, PATCH_BYTES - 1)); CHECK(!patch_read(&q, b, 0));
    BAD(0, 'X'); BAD(20, 200); BAD(21, 200); BAD(22, 128); BAD(22 + P_ALGO, 8);
    BAD(22 + P_N, 99); BAD(22 + P_N + 1, 99); BAD(22 + P_N + 2, 101); BAD(22 + P_N + 2, 0x80);
    memcpy(c, b, sizeof c), memset(c + 4, 'A', 16); CHECK(patch_read(&q, c, PATCH_BYTES)); CHECK(!q.name[15]);
    memcpy(c, b, sizeof c), c[4] = '<'; CHECK(patch_read(&q, c, PATCH_BYTES)); CHECK(q.name[0] == '?');
    for (i = 0; i < 50; i++) {
        preset_get(i % PRESET_N, &p), q = p;
        patch_random(&p, (uint32_t)i), patch_random(&q, (uint32_t)i);
        CHECK(!memcmp(&p, &q, sizeof p)); preset_get(i % PRESET_N, &q);
        CHECK(p.engine == q.engine && p.family == q.family); CHECK(memcmp(p.p, q.p, P_N));
        for (j = 0; j < P_N; j++) CHECK(p.p[j] <= param_max(j));
        go(&p, note_of(p.engine), N), sane("hasard", N);
        loud += t_rms(o, N) > .03;
    }
    LESS(44, loud);
}
