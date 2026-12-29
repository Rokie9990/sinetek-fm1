/* SPDX-License-Identifier: MPL-2.0 */
/* Le live. A 175 BPM un pas dure 3780 trames, une mesure 60480. */
#include "test.h"
#include "import.h"
#include "live.h"
#include "ref/avant-live.h"
static int pris;
static int prend(void (*f)(uint32_t), uint32_t a) { pris++, f(a); return 1; }
static int fini(void) { return 0; }
#define ST 3780
#define BAR (16 * ST)
#define N (4 * BAR)
static float o[N], q[N], g[N];
static void rec(float *x, int n, int blk) { int i, j, k; for (i = 0; i < n; i += k) { float *p = seq_render(k = n - i < blk ? n - i : blk); if (x) for (j = 0; j < k; j++) x[i + j] = .5f * (p[j] + p[j + k]); } }
static void run(int steps) { rec(0, steps * ST, 128); }
static void on(int t, int s) { seq_step_set(0, t, s, SK_FLAGS, SF_ON); }
static void base(void) { int i; lab_init(1); for (i = 0; i < 16; i += 4) on(0, i), on(4, i + 2); }

SUITE(live_mutes)
{
    base(), seq_play(1, 0), run(5), live_mute(1, 1); CHECK(live_now(LN_MUTE) == 0 && live_now(LN_WANT) == 1);
    run(11); CHECK(seq_hits(0) == 4); run(16); CHECK(seq_hits(0) == 4 && seq_hits(4) == 8 && live_now(LN_MUTE) == 1);
    run(3), live_mute(0, 1), run(12); CHECK(seq_hits(0) == 4); run(2); CHECK(seq_hits(0) == 5 && seq_last(0) == 48L * ST);              /* revient pile sur la mesure */
    live_mute(1, 0); CHECK(live_now(LN_MUTE) == 1); run(8); CHECK(seq_hits(0) == 5);
    live_mute(0, 1), live_mute(1, 1), run(20); CHECK(seq_hits(0) == 5);                          /* le dernier ordre gagne */
    live_mute(0, 1), seq_mute(1), run(20); CHECK(seq_hits(0) == 5); live_mute(0, 1), seq_play(0, 0); CHECK(live_now(LN_MUTE) == 0);      /* a l'arret, tout de suite */
    live_mute(2, 1); CHECK(live_now(LN_MUTE) == 2); live_mute(-1, 0); CHECK(live_now(LN_MUTE) == 4095);
    /* pattern de 12 pas : sa fin compte comme une mesure */
    base(), seq_pat_set(0, PK_LEN, 12), seq_play(1, 0), run(3), live_mute(1, 1), run(8); CHECK(live_now(LN_MUTE) == 0); run(2); CHECK(live_now(LN_MUTE) == 1);
}
SUITE(live_drop)
{
    static const int L[4] = {1, 2, 4, 8}; int i, k;
    for (i = 0; i < 4; i++) for (k = 0; k < 2; k++) {
        base(), seq_play(1, 0), run(3), live_drop(L[i], k); CHECK(live_now(LN_DROP) == 1 && live_now(LN_LEFT) == 13);
        run(13); CHECK(seq_hits(0) == 4); run(1); CHECK(live_now(LN_DROP) == 2 && live_now(LN_LEFT) == 16 * L[i] - 1); run(16 * L[i] - 1); CHECK(seq_hits(0) == 4 && seq_hits(4) == 4 + 4 * L[i]);
        rec(0, 100, 100); CHECK(seq_hits(0) == 5 && seq_last(0) == 16L * ST * (1 + L[i]) && live_now(LN_DROP) == 0);
    }
    /* annuler avant, annuler pendant */
    base(), seq_play(1, 0), run(3), live_drop(4, 1), run(2), live_drop(0, 0); CHECK(live_now(LN_DROP) == 0); run(16); CHECK(seq_hits(0) == 6);
    base(), seq_play(1, 0), run(3), live_drop(8, 1), run(20), live_drop(0, 0); CHECK(live_now(LN_DROP) == 2 && live_now(LN_LEFT) == 9); run(10); CHECK(seq_hits(0) == 5 && seq_last(0) == 32L * ST && live_now(LN_DROP) == 0);
    /* un roulement lent qui deborde sur le drop s'arrete */
    base(), seq_clear(0), seq_cut(1 << 4), on(4, 1), seq_step_set(0, 4, 1, SK_ROLL, 8), seq_step_set(0, 4, 1, SK_MICRO, 23), seq_track_set(0, 4, TK_SPEED, 0), seq_track_set(0, 4, TK_LEN, 8), seq_pat_set(0, PK_LEN, 64), seq_play(1, 0), run(3), live_drop(1, 0), run(13), i = seq_hits(4); CHECK(i == 5); run(10); CHECK(seq_hits(4) == i);
    {   /* deux coeurs : le meme son qu'un seul, et la part lachee est refaite */
        static float un[30000]; int m, n, k; float pire = 0;
        for (m = 0; m < 2; m++) {
            seq_init(1), seq_demo(), seq_select(3), seq_two = m ? prend : 0, seq_join = fini, seq_play(1, 0);
            for (n = 0; n < 30000; n += 100) { float *q = seq_render(100); for (k = 0; k < 100; k++) if (!m) un[n + k] = q[k]; else { float d = q[k] - un[n + k]; if (d < 0) d = -d; if (d > pire) pire = d; } }
        }
        CHECK(pris > 1000 && pire < 1e-5f);
        seq_two = 0, seq_join = 0;
    }
    /* les pistes coupees se choisissent ; ordres absurdes */
    base(), seq_cut(1 << 4), seq_play(1, 0), run(3), live_drop(1, 0), run(29); CHECK(seq_hits(0) == 8 && seq_hits(4) == 4); CHECK(seq_cut_get() == 16);
    base(), live_drop(4, 1); CHECK(live_now(LN_DROP) == 0); seq_play(1, 0), live_drop(3, 1), live_drop(-1, 0), live_drop(99, 1); CHECK(live_now(LN_DROP) == 0);
    /* STOP, tempo, changement de pattern, fin du morceau */
    base(), seq_play(1, 0), run(3), live_drop(2, 1), run(20), seq_play(0, 0); CHECK(live_now(LN_DROP) == 0); rec(o, BAR, 128); LESS(t_rms(o + BAR / 2, BAR / 2), 1e-3); seq_play(1, 0), run(4); CHECK(seq_hits(0) == 1 && live_now(LN_DROP) == 0);
    base(), seq_play(1, 0), run(3), live_drop(1, 1), run(15), seq_bpm(87), run(60); CHECK(live_now(LN_DROP) == 0); i = seq_hits(0); run(8); CHECK(seq_hits(0) > i);
    base(), seq_copy(0, 1), seq_play(1, 0), run(3), live_drop(2, 0), run(15), seq_select(1), run(29); CHECK(seq_now(12) == 1 && seq_hits(0) == 4); run(3); CHECK(seq_hits(0) == 5);
    base(), seq_song_set(0, 0, 2, 0), seq_play(2, 0), run(3), live_drop(8, 1), run(40); CHECK(seq_mode() == 0 && live_now(LN_DROP) == 0); rec(o, BAR, 128); LESS(t_rms(o + BAR / 2, BAR / 2), 1e-3);
}
SUITE(live_montee)
{
    int i; double a, b;
    base(), seq_play(1, 0), run(3), live_drop(2, 1), run(13);
    { static const int want[4] = {4, 4, 4, 4}, len[4] = {16, 8, 4, 2}; for (i = 0; i < 4; i++) { int h = seq_hits(2); run(len[i]); CHECK(seq_hits(2) - h == want[i]); } }      /* la caisse accelere */
    rec(o, 2 * ST, 128); LESS(t_rms(o + 1000, 2 * ST - 1100), 1e-3);                             /* le trou */
    rec(o, ST, 128); LESS(.1, t_rms(o, ST)); CHECK(seq_last(0) == 48L * ST);                     /* le retour */
    /* la montee seule : de plus en plus forte et aigue */
    lab_init(1), seq_mute(1 << 2), seq_play(1, 0), run(3), live_drop(4, 1), run(13), rec(o, N, 128);
    a = t_rms(o + BAR / 2, BAR / 2), b = t_rms(o + 3 * BAR, BAR / 2); LESS(1.5 * a, b); LESS(1e-4, a);
    t_spec(o + BAR / 2, 30000), a = t_band(4000, 16000) / (t_band(100, 1500) + 1e-12), t_spec(o + 3 * BAR, 30000), b = t_band(4000, 16000) / (t_band(100, 1500) + 1e-12); LESS(3 * a, b);
    rec(o, BAR, 128); LESS(.005, t_rms(o, ST)); run(64); rec(o, BAR, 128); LESS(t_rms(o, BAR), 1e-4);                                      /* l'impact, puis plus rien */
    /* sans montee, la caisse garde son dessin */
    base(), on(2, 4), seq_play(1, 0), run(3), live_drop(1, 0), run(29); CHECK(seq_hits(2) == 2);
}
SUITE(live_filtre)
{
    double lo, hi; int i;
    lab_init(1), seq_demo(), seq_select(3), seq_play(1, 0), rec(o, N, 128);
    lab_init(1), seq_demo(), live_filter(64), seq_select(3), seq_play(1, 0), rec(q, N, 128); CHECK(!memcmp(o, q, sizeof o));              /* neutre : identique */
    t_spec(o, 32768), lo = t_band(40, 150), hi = t_band(4000, 15000);
    lab_init(1), seq_demo(), live_filter(20), seq_select(3), rec(0, 8000, 128), seq_play(1, 0), rec(q, N, 128), t_spec(q, 32768); LESS(t_band(4000, 15000), .01 * hi); LESS(.3 * lo, t_band(40, 150));
    lab_init(1), seq_demo(), live_filter(108), seq_select(3), rec(0, 8000, 128), seq_play(1, 0), rec(q, N, 128), t_spec(q, 32768); LESS(t_band(40, 150), .01 * lo); LESS(.3 * hi, t_band(4000, 15000));
    /* balayage et retour au neutre : le son redevient exactement le meme */
    lab_init(1), seq_demo(), seq_select(3), seq_play(1, 0); for (i = 0; i < 128; i++) live_filter(i), rec(q + i * 400, 400, 128); live_filter(64), rec(q + 51200, N - 51200, 128); CHECK(t_finite(q, N)); LESS(t_peak(q, N), 1.0001); CHECK(!memcmp(o + 2 * BAR, q + 2 * BAR, BAR * sizeof(float)));
    /* sur un son tenu : pas de saut */
    lab_init(1), lab_sel(9); { patch_t p; patch_init(&p, ENG_SINE4), p.p[P_S1 + O_SUS] = 127; for (i = 1; i < 4; i++) p.p[P_S1 + i * O_N + O_LEVEL] = 0; patch_write(&p, lab_buffer()); CHECK(lab_patch_load(PATCH_BYTES)); }
    lab_note(45, 127), rec(0, 20000, 128); rec(o, 8000, 128); for (i = 0; i < 100; i++) live_filter(i * 37 % 128), rec(q + i * 500, 500, 128); LESS(t_step(q, 50000), 4 * t_step(o, 8000) + .02);
    live_filter(-50), live_filter(900), rec(q, 4000, 128); CHECK(t_finite(q, 4000));
}
SUITE(live_stutter)
{
    static const int LEN[5] = {0, 2 * ST, ST, ST / 2, ST / 4}; int d, i;
    for (d = 1; d <= 4; d++) {
        lab_init(1), seq_demo(), seq_bpm(175), seq_select(3), seq_play(1, 0), run(6), rec(0, 1000, 128), live_stutter(d); CHECK(live_now(LN_STUT) == 1);
        rec(0, ST - 1000, 128), rec(o, 8 * ST, 128); CHECK(live_now(LN_STUT) > 1);
        LESS(t_diff(o + LEN[d] + 400, o + 2 * LEN[d] + 400, LEN[d] / 2), 1e-6); LESS(t_diff(o + 400, o + LEN[d] + 400, LEN[d] / 2), 2e-3); LESS(.03, t_rms(o + LEN[d], LEN[d]));      /* la meme tranche en boucle */
        live_stutter(0); CHECK(live_now(LN_STUT) == 0); rec(q, BAR, 128);
        lab_init(1), seq_demo(), seq_bpm(175), seq_select(3), seq_play(1, 0), run(15), rec(g, BAR, 128); LESS(t_diff(g + 2000, q + 2000, BAR - 2000), 1e-6);           /* lache : le morceau n'a pas bouge */
    }
    /* un son tenu : ni l'entree, ni la boucle, ni la sortie ne claquent */
    lab_init(1), lab_sel(9); { patch_t p; patch_init(&p, ENG_SINE4), p.p[P_S1 + O_SUS] = 127; for (i = 1; i < 4; i++) p.p[P_S1 + i * O_N + O_LEVEL] = 0; patch_write(&p, lab_buffer()); CHECK(lab_patch_load(PATCH_BYTES)); }
    lab_note(45, 127), rec(0, 20000, 128), rec(o, 8000, 128); for (i = 0; i < 20; i++) live_stutter((i * 3) % 5), rec(q + i * 5000, 5000, 128); LESS(t_step(q, 100000), 1.6 * t_step(o, 8000) + .01);
    /* tempo tres lent : la tranche tient dans le tampon ; ordres absurdes ; STOP */
    base(), seq_bpm(40), seq_play(1, 0), run(4), live_stutter(1), rec(o, N, 128); CHECK(t_finite(o, N)); live_stutter(-3), live_stutter(77); CHECK(live_now(LN_STUT) > 0); seq_play(0, 0); CHECK(live_now(LN_STUT) == 0); rec(o, BAR, 128); LESS(t_rms(o + BAR / 2, BAR / 2), 1e-3);
}
SUITE(live_sidechain)
{
    int i, n; double a, b; patch_t p; static uint8_t s[140000];
    for (i = 0; i < 2; i++) {
        lab_init(1), lab_sel(9), patch_init(&p, ENG_SINE4), p.p[P_S1 + O_SUS] = 127, patch_write(&p, lab_buffer()), lab_patch_load(PATCH_BYTES);
        seq_level(0, 0), seq_side(9, i ? 127 : 0); on(0, 0), on(0, 4), on(0, 8), on(0, 12); on(9, 0), seq_step_set(0, 9, 0, SK_GATE, 128);
        rec(0, 20000, 128), seq_play(1, 0), run(4), rec(i ? q : o, 8 * ST, 128);
    }
    a = t_rms(q + 300, 1500) / t_rms(o + 300, 1500), b = t_rms(q + 13000, 1500) / t_rms(o + 13000, 1500); LESS(a, .25); LESS(.85, b); LESS(t_step(q, 8 * ST), 2 * t_step(o, 8 * ST) + .02);
    /* le kick lui-meme et une piste a zero ne bougent pas ; kick mute : pas de creux */
    base(), seq_play(1, 0), rec(o, N / 4, 128), base(), seq_side(0, 127), seq_side(9, 127), seq_play(1, 0), rec(q, N / 4, 128); CHECK(!memcmp(o, q, sizeof(float) * N / 4));
    base(), seq_mute(1), seq_play(1, 0), rec(o, N / 4, 128), base(), seq_side(4, 127), seq_mute(1), seq_play(1, 0), rec(q, N / 4, 128); CHECK(!memcmp(o, q, sizeof(float) * N / 4));
    /* le projet garde les reglages ; un projet d'avant se relit, sans sidechain */
    lab_init(1); CHECK(seq_cut_get() == (1 | 2 | 1 << 9)); seq_side(5, 44), seq_side(5, 128), seq_side(5, -1), seq_side(99, 3), seq_cut(5), n = seq_write(), memcpy(s, seq_buffer(), (size_t)n);
    lab_init(1); CHECK(seq_side_get(5) == 0 && seq_side_get(99) == 0); memcpy(seq_buffer(), s, (size_t)n); CHECK(seq_read(n) && seq_side_get(5) == 44 && seq_cut_get() == 5);
    for (i = 1; i < 16; i++) { memcpy(seq_buffer(), s, (size_t)n); CHECK(!seq_read(n - i)); }
    memcpy(seq_buffer(), OLD_LIVE, sizeof OLD_LIVE); CHECK(seq_read((int)sizeof OLD_LIVE)); CHECK(seq_side_get(5) == 0 && seq_cut_get() == (1 | 2 | 1 << 9) && seq_level_get(3) == 77 && seq_bpm_get() == 181);
    CHECK(seq_lock_get(2, 8, 5, P_CUT) == 33 && seq_lock_get(2, 8, 5, P_N + 2) == 150 && seq_song_get(0, 1) == 4 && seq_kit(7)->engine == ENG_SAMPLE);
}
/* des gestes au hasard, toujours aux memes trames */
static void geste(uint32_t *s)
{
    int k, v; nz(s), k = (int)(*s >> 7) % 12, nz(s), v = (int)(*s >> 7) % 4096;
    if (k == 0) live_drop(1 << v % 4, v >> 4 & 1); else if (k == 1) live_drop(0, 0); else if (k < 5) live_stutter(k < 4 ? 0 : 1 + v % 4); else if (k < 7) live_filter(k == 5 ? 64 : v % 128);
    else if (k == 7) live_mute(v & v >> 3, v & 1); else if (k == 8) live_mute(0, 1); else if (k == 9) seq_fill(v & 1); else if (k == 10) seq_select(v % 11); else seq_side(2 + v % 10, v >> 5);
}
SUITE(live_blocs)
{
    static const int B[4] = {128, 1, 37, 100}; int b, i; uint32_t s;
    smp_house();
    for (b = 0; b < 4; b++) { lab_init(1), seq_demo(), seq_play(1, 0), s = 77; for (i = 0; i < 24; i++) geste(&s), rec((b ? q : o) + i * 10000, 10000, B[b]); live_stutter(0); if (b) CHECK(!memcmp(o, q, 240000 * sizeof(float))); }
}
static void dix(uint32_t s)              /* 200 secondes : trois suites font les dix minutes */
{
    long n = 0; double pk = 0, step = 0; int j, vide = 0; float last = 0;
    smp_house(), lab_init(1), seq_demo(), seq_play(1, 0);
    while (n < 44100L * 200) {
        double e = 0; int k;
        geste(&s);
        for (k = 0; k < 172; k++) { float *p = seq_render(128); for (j = 0; j < 256; j++) { double a = fabs(p[j]); if (!(a <= 1.0001)) { CHECK(!"valeur invalide"); return; } if (a > pk) pk = a; e += a; } for (j = 0; j < 128; j++) { if (fabs(p[j] - last) > step) step = fabs(p[j] - last); last = p[j]; } }
        n += 172 * 128, vide = e < 1e-3 ? vide + 1 : 0; LESS(vide, 40);
    }
    CHECK(seq_mode() == 1); LESS(.5, pk); printf("  crete %.2f, plus grand saut %.2f\n", pk, step);
    live_drop(0, 0), live_stutter(0), live_filter(64), live_mute(0, 0), seq_select(3), run(200), j = seq_hits(0), run(64); CHECK(seq_hits(0) >= j + 14);              /* tout se relache */
}
SUITE(live_long1) { dix(11); }
SUITE(live_long2) { dix(222); }
SUITE(live_long3) { dix(3333); }