/* SPDX-License-Identifier: MPL-2.0 */
/* La melodie ecrite par l'utilisateur : 16 pas, hauteur, accent, glisse. */
#include "test.h"
#include "lab.h"
#define ST 3780                          /* un pas a 175 BPM */
static float o[32 * ST], b[32 * ST];
static void rec(float *x, int n, int blk) { int i, j, k; for (i = 0; i < n; i += k) { float *p = lab_render(k = n - i < blk ? n - i : blk); for (j = 0; j < k; j++) x[i + j] = .5f * (p[j] + p[j + k]); } }
/* un sinus pur, pour mesurer les hauteurs */
static void pure(void)
{
    int i;
    lab_init(1), lab_load(8), lab_set(P_ALGO, 6), lab_set(P_CUT, 127), lab_set(P_RES, 0), lab_set(P_DAMT, 0), lab_set(P_S1 + O_SUS, 127), lab_set(P_S1 + O_REL, 20), lab_set(P_GLIDE, 40);
    for (i = 1; i < 4; i++) lab_set(P_S1 + i * O_N + O_LEVEL, 0);
    for (i = 0; i < 6; i++) lab_conn(i, 0, 0, 0);
    for (i = 0; i < 16; i++) lab_mel(i, 0, 0);
}
static float hz(int n) { return 440 * (float)pow(2, (n - 69) / 12.0); }
SUITE(melodie)
{
    int i;
    pure(), lab_mel(0, 12, 1), lab_mel(2, 24, 1), lab_mel(4, 12, 1), lab_mel(5, 19, 1 | 4), lab_mel(8, 12, 1), lab_mel(10, 12, 1 | 2);
    lab_play(1, 175, 0, 4), rec(o, 32 * ST, 128);
    NEAR(t_freq(o + 400, 1800), hz(43), 1.5); NEAR(t_freq(o + 2 * ST + 400, 1800), hz(55), 2);
    LESS(t_rms(o + ST + 400, ST - 800), .003);                                                   /* pas vide : silence */
    LESS(.1, t_rms(o + 5 * ST - 600, 500)); LESS(t_rms(o + 3 * ST - 600, 500), .01);             /* la note est tenue jusqu'au glisse, coupee sinon */
    NEAR(t_freq(o + 5 * ST + 700, 1500), hz(50), 2);
    LESS(1.15 * t_rms(o + 8 * ST + 400, 1600), t_rms(o + 10 * ST + 400, 1600));                  /* l'accent est plus fort */
    NEAR(t_rms(o + 16 * ST + 400, 1600), t_rms(o + 400, 1600), .01);                             /* la boucle fait 16 pas */
    pure(), lab_mel(0, 12, 1), lab_mel(1, 15, 1 | 4), lab_mel(3, 0, 3), lab_play(1, 175, 1, 4), rec(o, 32 * ST, 128);
    pure(), lab_mel(0, 12, 1), lab_mel(1, 15, 1 | 4), lab_mel(3, 0, 3), lab_play(1, 175, 1, 4), rec(b, 32 * ST, 37); CHECK(!memcmp(o, b, sizeof o));
    /* le pas en cours, pour la page */
    pure(); CHECK(lab_step() == -1); lab_play(1, 175, 0, 4);
    for (i = 0; i < 20; i++) { rec(o, ST, 128); CHECK(lab_step() == i % 16); }
    lab_play(0, 175, 0, 4); CHECK(lab_step() == -1);
    /* valeurs absurdes : ignorees */
    pure(), lab_mel(-1, 0, 1), lab_mel(16, 0, 1), lab_mel(0, 500, 1), lab_mel(0, -500, 1), lab_mel(0, 0, 99);
    lab_play(1, 175, 0, 4), rec(o, 16 * ST, 128); LESS(t_peak(o, 16 * ST), 1e-3);
    lab_play(1, 175, 1, -7), rec(o, ST, 128); CHECK(t_finite(o, ST));
    /* tous les moteurs jouent la melodie */
    for (i = 0; i < 24; i += 5) { lab_init(1), lab_load(i); for (int k = 0; k < 16; k++) lab_mel(k, k, k & 1 ? 5 : 3); lab_play(1, 175, 1, 4), rec(o, 16 * ST, 128); CHECK(t_finite(o, 16 * ST)); LESS(.02, t_rms(o, 16 * ST)); LESS(t_peak(o, 16 * ST), 1.0001); }
}