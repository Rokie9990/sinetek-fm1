/* SPDX-License-Identifier: MPL-2.0 */
/* Le larsen, la largeur, les filtres, la queue du kick, la reverb, et les projets d'avant. */
#include "test.h"
#include "live.h"
#include "reverb.h"
#define N 44100
static track_t t;
static float l[2 * N], r[2 * N], m[2 * N], c[2 * N];
static void rend(int n) { int i; track_render(&t, l, r, n, 170, 0); for (i = 0; i < n; i++) m[i] = .5f * (l[i] + r[i]), c[i] = .5f * (l[i] - r[i]); }
static patch_t scie(void)                                /* une scie seule, tenue */
{
    patch_t p; int i;
    patch_init(&p, ENG_SINE4), p.p[P_ALGO] = 6, p.p[P_S1 + O_SUS] = 127, p.p[P_W1] = W_SAW;
    for (i = 1; i < 4; i++) p.p[P_S1 + i * O_N + O_LEVEL] = 0;
    return p;
}
static void joue(const patch_t *p, float note) { track_init(&t, 5), track_patch(&t, p), track_on(&t, note, 1, 0); }
SUITE(larsen)
{
    static const float H[6] = {2, 3, 4, 6, 8, 12}; patch_t p = scie(); int i, k; double a, b;
    p.p[P_W1] = W_SIN;
    for (i = 0; i < 6; i++) {            /* TON choisit l'harmonique ; la note, elle, ne bouge pas */
        double best = 0; int at = 0; const double hz = mtof(55) * H[i];
        p.p[P_LARS] = 100, p.p[P_LTON] = (uint8_t)(127 * i / 5), joue(&p, 55), rend(2 * N), t_spec(m + N, 32768);
        for (k = 330 * TN / 44100; k < 9000 * TN / 44100; k++) if (t_mag[k] > best) best = t_mag[k], at = k;
        printf("  ton %d : %.0f Hz pour %.0f, %.2f\n", i, at * 44100. / TN, hz, best);
        NEAR(at * 44100. / TN / hz, 1, .03); CHECK(t_finite(l, 2 * N)); LESS(t_peak(l, 2 * N), 1.0001); LESS(.05, best);
    }
    /* il enfle, d'autant plus vite qu'il y en a ; relache, il s'eteint */
    p.p[P_LTON] = 51, p.p[P_S1 + O_LEVEL] = 1, p.p[P_LARS] = 30, joue(&p, 55), rend(2 * N), a = t_rms(m + 1000, 2000), b = t_rms(m + N, 2000); LESS(5 * a, b);
    p.p[P_LARS] = 127, joue(&p, 55), rend(N); LESS(.5 * b, t_rms(m + 6000, 2000));
    track_off(&t), rend(2 * N); LESS(t_peak(m + N, N), 1e-4); CHECK(t.still);
    /* sans larsen : au bit pres comme avant, meme apres en avoir eu */
    p = scie(), joue(&p, 55), rend(N), a = t_rms(m, N), track_set(&t, P_LARS, 100), rend(N), track_set(&t, P_LARS, 0), rend(2 * N); CHECK(!t.la.on); LESS(fabs(t_db(t_rms(m + N, N) / a)), 1);
    /* sur les autres moteurs, il finit aussi par se taire */
    for (i = 1; i < 4; i++) { patch_init(&p, i), p.p[P_LARS] = 127, joue(&p, 45), rend(2 * N); CHECK(t_finite(l, 2 * N)); LESS(t_peak(l, 2 * N), 1.0001); rend(2 * N), rend(2 * N); CHECK(t.still); }
}
SUITE(largeur)
{
    static float sec[N]; patch_t p = scie(); double lo, hi; int i;
    joue(&p, 43), rend(N), memcpy(sec, m, sizeof sec); LESS(t_peak(c, N), 1e-9);
    p.p[P_WIDE] = 127, joue(&p, 43), rend(N);
    for (i = 0; i < N; i++) sec[i] /= 1.375f;            /* en mono : le meme son, un peu moins fort */
    LESS(t_db(t_diff(m + 2000, sec + 2000, N - 2000) / t_rms(sec, N)), -20);
    printf("  cotes / centre %.2f\n", t_rms(c + 2000, N - 2000) / t_rms(m + 2000, N - 2000)); LESS(.7, t_rms(c + 2000, N - 2000) / t_rms(m + 2000, N - 2000));
    p.p[P_WIDE] = 40, joue(&p, 43), rend(N), lo = t_rms(c + 2000, N - 2000) / t_rms(m + 2000, N - 2000); LESS(.15, lo); LESS(lo, .5);
    patch_init(&p, ENG_KICK), p.p[P_WIDE] = 127, joue(&p, 31), rend(N);                                        /* le grave d'un kick reste au centre */
    t_spec(c, 16384), lo = t_band(20, 80), t_spec(m, 16384), hi = t_band(20, 80); LESS(10 * log10(lo / hi), -8);
}
static double centre(void) { double s = 0, w = 0; int k; for (k = 30; k < TN / 2; k++) s += (double)t_mag[k] * t_mag[k] * log(k), w += (double)t_mag[k] * t_mag[k]; return exp(s / w) * 44100 / TN; }
SUITE(filtres)
{
    patch_t p = scie(); double sec, x, last = 0; int i, k;
    p.p[P_DAMT] = 40, joue(&p, 31), rend(N), t_spec(m + 8000, 32768), sec = t_band(30, 200);
    p.p[P_FTYPE] = FT_HIGH, p.p[P_CUT] = 80, joue(&p, 31), rend(N), t_spec(m + 8000, 32768), x = t_band(30, 200); printf("  passe-haut : grave %.0f dB\n", 10 * log10(x / sec)); LESS(10 * log10(x / sec), -25);
    p.p[P_FTYPE] = FT_BAND, p.p[P_RES] = 90;
    for (i = 40; i < 120; i += 20) { p.p[P_CUT] = (uint8_t)i, joue(&p, 31), rend(N), t_spec(m + 8000, 32768), x = centre(); printf("  bande %.0f Hz : %.0f Hz\n", param_val(P_CUT, (uint8_t)i), x); LESS(last * 1.5, x); LESS(fabs(log(x / param_val(P_CUT, (uint8_t)i))), .7); last = x; }
    p.p[P_FTYPE] = FT_VOWEL;
    for (i = 0; i < 128; i += 21) {      /* chaque voyelle a sa bouche : l'energie autour de 2,3 kHz monte de OU a I */
        p.p[P_CUT] = (uint8_t)i, joue(&p, 31), rend(N); CHECK(t_finite(l, N)); LESS(t_peak(l, N), 1.0001); LESS(.02, t_rms(m, N));
        t_spec(m + 8000, 32768), x = t_band(1900, 2600) / t_band(600, 1300); printf("  voyelle %d : %.1f dB\n", i, 10 * log10(x)); if (!i) last = x;
    }
    LESS(20 * last, x);
    for (k = 0; k < 2; k++) for (i = 0; i < 60; i++) { track_set(&t, P_FTYPE, i & 3), track_set(&t, P_CUT, i * 37 & 127), track_set(&t, P_RES, k * 127), rend(500); CHECK(t_finite(l, 500)); LESS(t_peak(l, 500), 1.0001); }
}
SUITE(queue)
{
    patch_t p; double a, b, d; int i;
    preset_get(0, &p), joue(&p, 31), rend(N), a = t_rms(m + 12000, 3000);
    p.p[P_TAIL] = 110, p.p[P_TSWL] = 100, joue(&p, 31), rend(N), b = t_rms(m + 12000, 3000);
    printf("  entre les coups : %.1f dB sans, %.1f dB avec\n", t_db(a), t_db(b)); LESS(3 * a, b); CHECK(t_finite(l, N));
    d = t_rms(m, 1500), rend(2 * N), rend(2 * N); LESS(t_peak(m, N), .2); rend(2 * N); CHECK(t.still); (void)d;
    for (i = 0; i < 8; i++) { track_on(&t, 31, 1, 0), rend(15000); CHECK(t_finite(l, 15000)); LESS(t_peak(l, 15000), 1.0001); }       /* quatre au temps */
    LESS(t_db(t_rms(m + 11000, 3000) / t_rms(m, 3000)), 0);                      /* le coup reste devant */
    p.p[P_CLICK] = 0, joue(&p, 31), rend(11000), a = m[10999], track_on(&t, 31, 1, 0), rend(64); LESS(fabs(m[0] - a), .1);
}
static void rejoue(float *x, float *y, int n, int blk) { int i, k; for (i = 0; i < n; i += k) { const float *q; k = n - i < blk ? n - i : blk, q = seq_render(k), memcpy(x + i, q, (size_t)k * sizeof *q), memcpy(y + i, q + k, (size_t)k * sizeof *q); } }
static void coup(int rev) { seq_init(1), seq_kit(2)->p[P_REV] = (uint8_t)rev, track_patch(seq_track(2), seq_kit(2)), seq_step_set(0, 2, 0, SK_FLAGS, SF_ON), seq_pat_set(0, PK_LEN, 64), seq_track_set(0, 2, TK_LEN, 64), seq_play(1, 0); }
SUITE(reverb)
{
    static float x[4 * N], y[4 * N], u[4 * N], v[4 * N]; double a, b, e; int i;
    coup(0), rejoue(x, y, 4 * N, 128), a = t_rms(x + N, N / 2);
    coup(110), rejoue(x, y, 4 * N, 128), b = t_rms(x + N, N / 2), e = t_rms(x + 3 * N, N / 2);
    for (i = 0; i < 6; i++) printf("  %.1f s : %.1f dB\n", i * .4, t_db(t_rms(x + i * 17640, 8000))); printf("  a 1 s : %.1f dB sans, %.1f avec ; a 3 s : %.1f\n", t_db(a), t_db(b), t_db(e)); LESS(20 * a, b); LESS(6 * e, b); CHECK(t_finite(x, 4 * N));
    LESS(.4, t_diff(x + N, y + N, N) / t_rms(x + N, N));                         /* large */
    t_spec(x + N / 2, 32768); LESS(t_band(4000, 16000), .05 * t_band(100, 4000));                              /* sombre */
    coup(110), rejoue(u, v, 4 * N, 37); LESS(t_diff(x, u, 4 * N), 1e-5);
    for (i = 0; i < SEQ_T; i++) seq_kit(i)->p[P_REV] = 127, track_patch(seq_track(i), seq_kit(i));
    seq_demo(); for (i = 0; i < SEQ_T; i++) seq_kit(i)->p[P_REV] = 127, seq_kit(i)->p[P_WIDE] = 127, seq_kit(i)->p[P_LARS] = 90, track_patch(seq_track(i), seq_kit(i));
    seq_play(2, 0), rejoue(x, y, 4 * N, 128); CHECK(t_finite(x, 4 * N)); LESS(t_peak(x, 4 * N), 1.0001);
}
SUITE(larsen_projet)
{
    static uint8_t a[SEQ_FULL], b[SEQ_FULL], d[SEQ_BLOB], e[SEQ_BLOB]; uint8_t s[PATCH_BYTES]; int n, g, i, k, z; patch_t p, q;
    /* un projet d'avant le larsen, avec un verrou de reglage, de connexion et d'onde */
    seq_init(1), seq_demo(), seq_lock(2, 8, 5, P_N + 2, 150), seq_lock(2, 8, 5, P_W2, W_SAW), seq_lock(2, 8, 5, P_ECHO, 77), seq_lock(2, 8, 5, P_CUT, 33);
    n = seq_write(), memcpy(a, seq_buffer(), (size_t)n), memcpy(b, a, 6), b[3] = '4', i = g = 6;
    for (k = 0; k < SEQ_T; k++) memcpy(b + g, a + i, 22 + P_WAV), g += 22 + P_WAV, i += 22 + P_N, memcpy(b + g, a + i, 19), g += 19, i += 19;
    memcpy(b + g, a + i, (size_t)(n - i)), g += n - i;
    seq_init(1), memcpy(seq_buffer(), b, (size_t)g); CHECK(seq_read(g)); CHECK(seq_write() == n && !memcmp(seq_buffer(), a, (size_t)n));
    CHECK(seq_lock_get(2, 8, 5, P_N + 2) == 150 && seq_lock_get(2, 8, 5, P_W2) == W_SAW && seq_lock_get(2, 8, 5, P_ECHO) == 77 && seq_lock_get(2, 8, 5, P_CUT) == 33);
    /* le meme dans la flash : SNK2 */
    n = seq_blob(0, d), memcpy(e, d, 6), e[3] = '2', i = g = 6;
    for (k = 0; k < SEQ_T; k++) memcpy(e + g, d + i, 22 + P_WAV), g += 22 + P_WAV, i += 22 + P_N, memcpy(e + g, d + i, 20), g += 20, i += 20;
    memcpy(e + g, d + i, (size_t)(n - i)), g += n - i;
    seq_init(1); CHECK(!seq_unblob(0, e, g - 1)); CHECK(seq_unblob(0, e, g)); CHECK(seq_blob(0, e) == n && !memcmp(d, e, (size_t)n));
    /* les nouveaux reglages et leurs verrous font l'aller et retour, des deux facons */
    for (k = P_FTYPE; k < P_N; k++) { z = k == P_FTYPE ? 2 : k; seq_kit(0)->p[k] = (uint8_t)z; CHECK(seq_lock(3, 9, k - P_FTYPE, k, z)); }
    n = seq_write(), memcpy(a, seq_buffer(), (size_t)n), i = seq_blob(8, d), g = seq_blob(0, e);
    seq_init(1), memcpy(seq_buffer(), a, (size_t)n); CHECK(seq_read(n)); for (k = P_FTYPE; k < P_N; k++) { z = k == P_FTYPE ? 2 : k; CHECK(seq_kit(0)->p[k] == z && seq_lock_get(3, 9, k - P_FTYPE, k) == z); }
    seq_init(1); CHECK(seq_unblob(8, d, i) && seq_unblob(0, e, g)); for (k = P_FTYPE; k < P_N; k++) { z = k == P_FTYPE ? 2 : k; CHECK(seq_kit(0)->p[k] == z && seq_lock_get(3, 9, k - P_FTYPE, k) == z); }
    preset_get(3, &p), patch_write(&p, s), memmove(s + 22 + P_WAV, s + 22 + P_N, 18); CHECK(patch_read(&q, s, PATCH_WAV)); CHECK(!memcmp(p.p, q.p, P_N) && !memcmp(p.c, q.c, sizeof p.c));
}