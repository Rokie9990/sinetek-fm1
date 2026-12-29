/* SPDX-License-Identifier: MPL-2.0 */
/* Les ondes de depart, et les projets d'avant les ondes. */
#include "test.h"
#include "live.h"
#include "echo.h"
#define N 44100
static float o[N];
static void joue(int w, float note)                      /* S1 seul, sans filtre ni distorsion */
{
    static sine4_t y; static mod_t m; static sound_t s; patch_t p; int i;
    memset(&y, 0, sizeof y), patch_init(&p, ENG_SINE4), p.p[P_ALGO] = 6, p.p[P_S1 + O_SUS] = 127, p.p[P_W1] = (uint8_t)w;
    for (i = 1; i < 4; i++) p.p[P_S1 + i * O_N + O_LEVEL] = 0;
    mod_init(&m, 1), sound_load(&s, &p), sine4_on(&y, note, 1, 0);
    for (i = 0; i < N; i++) { if (!(i % CTLN)) mod_tick(&m, &s, 180, 0), sine4_tick(&y, &s, &m); mod_run(&m, &s), o[i] = sine4_run(&y, &m); }
}
SUITE(ondes)
{
    int w, k; double r[W_N];
    for (w = 0; w < W_N; w++) {
        double h2, h3; joue(w, 57), t_spec(o + 4000, 32768), r[w] = t_rms(o + 4000, 32768);
        NEAR(t_freq(o + 4000, 32768), 220, .5); LESS(fabs(t_mean(o + 4000, 32768)), .01); LESS(t_peak(o, N), .7);
        h2 = t_db(t_tone(440) / t_tone(220)), h3 = t_db(t_tone(660) / t_tone(220));
        printf("  %-9s rms %.3f, harmonique 2 %.1f dB, 3 %.1f dB\n", WAVE_NAMES[w], r[w], h2, h3);
        if (w == W_SIN) { LESS(h2, -45); LESS(h3, -40); }
        if (w == W_TRI) { LESS(h2, -45); NEAR(h3, -19.1, .5); }
        if (w == W_SAW) { NEAR(h2, -6, 1.5);                                     /* 220 Hz tombe entre deux raies : lu 1,4 dB trop bas */ NEAR(h3, -9.5, .5); }
        if (w == W_SQR) { LESS(h2, -45); NEAR(h3, -9.5, .5); }
    }
    for (w = 0; w < W_N; w++) LESS(fabs(t_db(r[w] / r[0])), 3.1);                /* a peu pres le meme volume */
    for (w = W_TRI; w < W_N; w++) {      /* aigu : ce qui n'est pas une harmonique reste loin dessous */
        double sale = 0; joue(w, 93), t_spec(o + 4000, 32768);                   /* 1760 Hz */
        for (k = (int)(100.0 * TN / 44100); k < TN / 2 * 6 / 10; k++) { double q = k * 44100.0 / TN / 1760; if (fabs(q - floor(q + .5)) > .03 && t_mag[k] > sale) sale = t_mag[k]; }
        printf("  %-9s repliement %.1f dB\n", WAVE_NAMES[w], t_db(sale / t_tone(1760))); LESS(t_db(sale / t_tone(1760)), -28);
    }
}
SUITE(echo)
{
    static float x[2][3 * N], y[3 * N]; int k, i, d; double seche, apres;
    for (k = 0; k < 2; k++) {
        seq_init(1); preset_get(46, seq_kit(11)), seq_kit(11)->p[P_ECHO] = (uint8_t)(k ? 100 : 0), track_patch(seq_track(11), seq_kit(11));
        seq_step_set(0, 11, 0, SK_FLAGS, SF_ON), seq_pat_set(0, PK_LEN, 64), seq_play(1, 0);
        for (i = 0; i + 128 <= 3 * N; i += 128) { const float *q = seq_render(128); memcpy(x[k] + i, q, 128 * sizeof *q), memcpy(y + i, q + 128, 128 * sizeof *q); }
        CHECK(t_finite(x[k], 3 * N - 128));
    }
    d = 2 * echo_len(175); NEAR(d, 11340, 2);
    CHECK(!memcmp(x[0], x[1], 11000 * sizeof(float)));                           /* avant le premier retour, rien ne change */
    seche = t_rms(x[1], 4000), apres = t_rms(x[1] + d, 4000); LESS(.2 * seche, apres); LESS(apres, seche);
    LESS(3 * t_rms(x[0] + d, 4000), apres); LESS(3 * t_rms(x[1] + d, 4000), 10 * t_rms(y + 2 * d, 4000));        /* puis a droite */
    LESS(t_rms(x[1] + 2 * N + 20000, 4000), .1 * apres);                         /* il s'eteint */
    for (i = 40; i <= 300; i++) CHECK(echo_len(i) > 0 && echo_len(i) < ECHO_MAX);
    for (i = 0; i < 40; i++) { seq_bpm(40 + i * 37 % 261); for (k = 0; k < 40; k++) memcpy(x[0] + k * 128, seq_render(128), 128 * sizeof(float)); CHECK(t_finite(x[0], 5120)); LESS(t_peak(x[0], 5120), 1.0001); }
}
SUITE(ondes_projet)
{
    static uint8_t a[SEQ_FULL], b[SEQ_FULL], c[SEQ_BLOB], d[SEQ_BLOB]; int n, m, t, i, k; patch_t p, q; uint8_t s[PATCH_BYTES];
    static pat_t copie;
    /* un projet d'avant : les memes octets, sans les ondes */
    seq_init(1), seq_demo(), seq_lock(2, 8, 5, P_N + 2, 150), seq_lock(2, 8, 5, P_SMODE, 1);
    n = seq_write(), memcpy(a, seq_buffer(), (size_t)n), CHECK(a[3] == '4');
    memcpy(b, a, 6), b[3] = '3', i = m = 6;
    for (t = 0; t < SEQ_T; t++) { memcpy(b + m, a + i, 22 + P_MID), m += 22 + P_MID, i += 22 + P_N; memcpy(b + m, a + i, 19), m += 19, i += 19; }
    memcpy(b + m, a + i, (size_t)(n - i)), m += n - i;
    seq_init(1), memcpy(seq_buffer(), b, (size_t)m); CHECK(seq_read(m));
    CHECK(seq_write() == n && !memcmp(seq_buffer(), a, (size_t)n));
    CHECK(seq_lock_get(2, 8, 5, P_N + 2) == 150 && seq_lock_get(2, 8, 5, P_SMODE) == 1);
    /* le meme dans la flash */
    n = seq_blob(0, c), memcpy(d, c, 6), d[3] = '1', i = m = 6;
    for (t = 0; t < SEQ_T; t++) { memcpy(d + m, c + i, 22 + P_MID), m += 22 + P_MID, i += 22 + P_N; memcpy(d + m, c + i, 20), m += 20, i += 20; }
    memcpy(d + m, c + i, (size_t)(n - i)), m += n - i;
    seq_init(1); CHECK(!seq_unblob(0, d, m - 1)); CHECK(seq_unblob(0, d, m)); CHECK(seq_blob(0, d) == n && !memcmp(c, d, (size_t)n));
    /* les ondes et leurs verrous font l'aller et retour */
    seq_kit(0)->p[P_W1] = W_SAW; for (k = 0; k < 4; k++) CHECK(seq_lock(3, 9, k, P_W1 + k, W_SQR));
    n = seq_write(), memcpy(a, seq_buffer(), (size_t)n), i = seq_blob(8, c), m = seq_blob(0, d);
    seq_init(1), memcpy(seq_buffer(), a, (size_t)n); CHECK(seq_read(n)); CHECK(seq_kit(0)->p[P_W1] == W_SAW); for (k = 0; k < 4; k++) CHECK(seq_lock_get(3, 9, k, P_W1 + k) == W_SQR);
    seq_init(1); CHECK(seq_unblob(8, c, i) && seq_unblob(0, d, m)); CHECK(seq_kit(0)->p[P_W1] == W_SAW); for (k = 0; k < 4; k++) CHECK(seq_lock_get(3, 9, k, P_W1 + k) == W_SQR);
    /* un son seul, d'avant */
    preset_get(3, &p), patch_write(&p, s), memmove(s + 22 + P_MID, s + 22 + P_N, 18); CHECK(patch_read(&q, s, PATCH_MID)); CHECK(!memcmp(p.p, q.p, P_N) && !memcmp(p.c, q.c, sizeof p.c));
    /* annuler, puis refaire */
    copie = *seq_pat_at(3), seq_clear(3); CHECK(!seq_used(3)); seq_pat_swap(3, &copie); CHECK(seq_used(3) && seq_lock_get(3, 9, 1, P_W2) == W_SQR); seq_pat_swap(3, &copie); CHECK(!seq_used(3));
}
