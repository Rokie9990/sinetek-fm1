/* SPDX-License-Identifier: MPL-2.0 */
/* Ce que la FM-1 demande au moteur : le projet en blocs, et les notes jouees a la main. */
#include "test.h"
#include "live.h"
static uint8_t A[SEQ_BLOBS][SEQ_BLOB], B[SEQ_BLOB];
static int LA[SEQ_BLOBS];
SUITE(blocs_flash)
{
    int i, k, n, vus = 0; uint32_t h = 1;
    seq_init(1), seq_demo();
    for (i = 0; i < 600; i++) seq_lock(5, i % 12, i % 64, i % 7, i % 100);       /* une reserve pleine */
    CHECK(seq_locks(5, 0, -1) == SEQ_L);
    seq_side(3, 77), seq_level(4, 11), seq_cut(5), seq_song_set(63, 15, 99, 4095);
    for (i = 0; i < SEQ_BLOBS; i++) LA[i] = seq_blob(i, A[i]), CHECK(LA[i] > 0 && LA[i] <= SEQ_BLOB);
    seq_init(1);
    for (i = 0; i < SEQ_BLOBS; i++) CHECK(seq_unblob(i, A[i], LA[i]));
    for (i = 0; i < SEQ_BLOBS; i++) CHECK(seq_blob(i, B) == LA[i] && !memcmp(A[i], B, (size_t)LA[i]));
    CHECK(seq_side_get(3) == 77 && seq_level_get(4) == 11 && seq_cut_get() == 5 && seq_song_get(63, 1) == 99);
    /* mauvaise taille, mauvais numero */
    CHECK(!seq_unblob(-1, A[0], LA[0]) && !seq_unblob(SEQ_BLOBS, A[0], LA[0]) && !seq_blob(-1, B) && !seq_blob(SEQ_BLOBS, B));
    for (i = 0; i < SEQ_BLOBS; i++) CHECK(!seq_unblob(i, A[i], LA[i] - 1) && !seq_unblob(i, A[i], 0));
    /* des octets abimes : refuses sans rien changer, ou acceptes et relus a l'identique */
    for (n = 0; n < 6000; n++) {
        static uint8_t c[SEQ_BLOB], d[SEQ_BLOB]; int r;
        h = h * 1664525u + 1013904223u, i = (int)(h >> 8) % 13;
        memcpy(c, A[i], (size_t)LA[i]);
        for (k = 0; k < 1 + (n & 3); k++) h = h * 1664525u + 1013904223u, c[(h >> 8) % (uint32_t)LA[i]] = (uint8_t)(h >> 3);
        seq_unblob(i, A[i], LA[i]);
        r = seq_unblob(i, c, LA[i]), seq_blob(i, d);
        if (r) vus++; else CHECK(!memcmp(d, A[i], (size_t)LA[i]));
        if (n % 60 == 0) CHECK(t_finite(seq_render(64), 128));
    }
    CHECK(vus > 100 && vus < 5900);
}
SUITE(projet_recu)                                       /* le projet que la page envoie : la machine le relit, puis le range en blocs */
{
    static uint8_t P[SEQ_FULL], C[SEQ_BLOBS][SEQ_BLOB]; int p, t, s, i, n, k; uint32_t h = 3;
    seq_init(1);
    for (p = 0; p < SEQ_P; p++) {                        /* le plus gros projet possible */
        for (t = 0; t < SEQ_T; t++) for (s = 0; s < SEQ_S; s++) seq_step_set(p, t, s, SK_FLAGS, SF_ON), seq_step_set(p, t, s, SK_NOTE, (s + p) % 30 - 9);
        for (i = 0; i < 600; i++) seq_lock(p, i % 12, i % 64, i % 7, (i + p) % 100);
    }
    seq_side(3, 77), seq_level(4, 11), seq_cut(5), seq_song_set(63, 15, 99, 4095), seq_bpm(211);
    n = seq_write(); CHECK(n == SEQ_FULL); memcpy(P, seq_buffer(), (size_t)n);
    for (i = 0; i < SEQ_BLOBS; i++) LA[i] = seq_blob(i, C[i]);
    seq_init(1), seq_demo();
    memcpy(seq_buffer(), P, (size_t)n), CHECK(seq_read(n));
    for (i = 0; i < SEQ_BLOBS; i++) CHECK(seq_blob(i, B) == LA[i] && !memcmp(B, C[i], (size_t)LA[i]));
    for (k = 0; k < 3000; k++) {                         /* abime : refuse sans rien changer */
        h = h * 1664525u + 1013904223u; i = (int)((h >> 8) % (uint32_t)(k & 1 ? 2000 : n));
        memcpy(seq_buffer(), P, (size_t)n), seq_buffer()[i] = (uint8_t)(h >> 3);
        if (seq_read(k % 5 ? n : n - 1 - (int)(h % 5000))) { memcpy(seq_buffer(), P, (size_t)n), CHECK(seq_read(n)); }
        else if (k % 50 == 0) for (i = 0; i < SEQ_BLOBS; i++) CHECK(seq_blob(i, B) == LA[i] && !memcmp(B, C[i], (size_t)LA[i]));
    }
}
static void avance(int n) { for (; n > 0; n -= 64) seq_render(n < 64 ? n : 64); }
SUITE(note_jouee)
{
    int t = 6, k, h; const int pas = 44100 * 15 / 150;                           /* 4410 trames */
    seq_init(1), seq_bpm(150);
    seq_play(1, 0), avance(pas * 2 + pas / 5);
    CHECK(seq_rec(t, 7, 1) == 2);                                                /* juste apres le pas 3 */
    CHECK(seq_step_get(0, t, 2, SK_FLAGS) == (SF_ON | SF_ACC) && seq_step_get(0, t, 2, SK_NOTE) == 7);
    avance(pas * 7 / 10);                                                        /* 2,9 : le pas 4 est le plus proche */
    h = seq_hits(t), k = seq_rec(t, -5, 0);
    CHECK(k == 3 && seq_step_get(0, t, 3, SK_NOTE) == -5);
    avance(pas / 2); CHECK(seq_hits(t) == h);                                    /* il ne la rejoue pas tout de suite */
    avance(pas * 16); CHECK(seq_hits(t) == h + 2);                               /* mais bien au tour suivant */
    CHECK(seq_rec(12, 0, 0) == -1 && seq_rec(-1, 0, 0) == -1 && seq_rec(t, 61, 0) == -1);
    avance(pas * 16 - pas * 4 / 10 - 200); k = seq_rec(t, 0, 0); CHECK(k >= 0 && k < 16);
    seq_track_set(0, t, TK_LEN, 1), CHECK(seq_rec(t, 0, 0) == 0);                /* la piste raccourcit */
}
/* une prise, puis sa lecture : chaque frappe doit tomber ou elle a ete jouee ; le swing ecarte les pas, un decalage de 23/48 n'y couvre pas tout */
static void prise(int t, int bpm, int lecture, int sw, const int *at, const int *lon, int n, int tours)
{
    const int pas = 44100 * 15 / bpm; int i, k, x = 0, h, len, tol = pas / 40 + 80 + (sw - 50) * pas / 100, der, vu = 0;
    seq_init(1), seq_bpm(bpm), seq_pat_set(0, PK_SWING, sw);
    for (i = 0; i < 16; i++) seq_step_set(0, t, i, SK_FLAGS, 1), seq_step_set(0, t, i, SK_NOTE, -9), seq_lock(0, t, i, P_CUT, 9);        /* l'ancienne melodie disparait */
    if (lecture) seq_play(1, 0), avance(16 * pas * 3);
    CHECK(seq_take(0) == 0);
    for (i = 0; i < n; i++) {
        int a = at[i] * pas / 100, z = a + lon[i] * pas / 100;
        avance(a - x), x = a > x ? a : x;
        k = seq_rec(t, i - 5, 0), CHECK(k >= 0 && k < 64);
        if (i + 1 == n || z <= at[i + 1] * pas / 100) avance(z - x), x = z, seq_rec_end(0);
    }
    CHECK(seq_take(2) == 1 && seq_take(1) == 2);
    len = seq_track_get(0, t, TK_LEN), CHECK(len == tours * 16 && seq_locks(0, t, -1) == 0);
    seq_play(0, 0), avance(1000), seq_play(1, 0), h = seq_hits(t), der = 0;
    for (x = 0; x < len * pas - pas / 4; x += 8) {
        seq_render(8);
        if (seq_hits(t) == h) continue;
        h = seq_hits(t);
        if (vu < n) { der = at[vu] * pas / 100; NEAR(x, der, tol); }
        vu++;
    }
    CHECK(vu == n);
    for (i = k = 0; i < 64; i++) if (seq_step_get(0, t, i, SK_FLAGS) & 1) { CHECK(seq_step_get(0, t, i, SK_NOTE) == k - 5); k++; }
    CHECK(k == n);
}
static const int LIBRE[12] = {0, 130, 255, 390, 610, 745, 1000, 1180, 1666, 1905, 2210, 2745}, DUREE[12] = {100, 90, 120, 200, 40, 255, 30, 300, 150, 200, 400, 180};
SUITE(prise_libre)                                       /* a l'arret : le rythme et les durees, a trois tempos, avec et sans swing */
{
    static const int BPM[3] = {90, 150, 175}; int i, j, l;
    for (l = 0; l < 2; l++) for (i = 0; i < 3; i++) prise(l ? 9 : 11, BPM[i], 0, l ? 62 : 50, LIBRE, DUREE, 12, 2);
    for (j = 0; j < 12; j++) {                           /* les durees, au huitieme de pas pres ; enchainee, la note dure jusqu'a la suivante */
        int d = j < 11 && LIBRE[j] + DUREE[j] > LIBRE[j + 1] ? LIBRE[j + 1] - LIBRE[j] : DUREE[j], n = 0, k;
        for (k = 0; k < 64; k++) if ((seq_step_get(0, 9, k, SK_FLAGS) & 1) && n++ == j) NEAR(seq_step_get(0, 9, k, SK_GATE), d * 8 / 100.0, 1.1);
    }
}
SUITE(prise_lecture)                                     /* en lecture : calee sur la mesure, plus longue que l'ancienne boucle, sans se recouvrir */
{
    static const int AT[7] = {240, 355, 620, 1590, 2010, 2875, 4010}, D[7] = {90, 60, 300, 80, 150, 200, 300};
    prise(9, 150, 1, 50, AT, D, 7, 3), prise(11, 175, 1, 50, AT, D, 7, 3), prise(8, 175, 1, 58, AT, D, 7, 3);
}
SUITE(prise_bords)
{
    const int pas = 44100 * 15 / 150; int k, h, p; float *o; static pat_t copie;
    seq_init(1), seq_bpm(150), seq_step_set(0, 9, 3, SK_FLAGS, 1), copie = *seq_pat_at(0);
    seq_take(0), seq_rec(9, 0, 0), avance(pas * 40), seq_rec_end(0), seq_take(1);                         /* une note de deux mesures et demie */
    CHECK(seq_track_get(0, 9, TK_LEN) == 48 && seq_step_get(0, 9, 16, SK_FLAGS) == (SF_ON | SF_SLIDE) && seq_step_get(0, 9, 32, SK_FLAGS) == (SF_ON | SF_SLIDE) && seq_step_get(0, 9, 32, SK_GATE) == 64);
    CHECK(seq_step_get(0, 9, 3, SK_FLAGS) == 0 && seq_rec(9, 0, 0) == -1);       /* fermee : elle ne bouge plus */
    seq_pat_swap(0, &copie), CHECK(seq_step_get(0, 9, 3, SK_FLAGS) == 1 && seq_track_get(0, 9, TK_LEN) == 16);
    seq_take(0), seq_rec(11, 2, 0), avance(pas * 65), CHECK(seq_take(2) == 2 && seq_track_get(0, 11, TK_LEN) == 64);                      /* pleine toute seule, meme touche tenue */
    seq_init(1), seq_bpm(150), seq_play(1, 0), seq_take(0), avance(pas * 5), seq_rec(9, 0, 0), avance(pas), seq_rec_end(0), CHECK(seq_track_get(0, 9, TK_LEN) == 64);
    avance(pas * 62); CHECK(seq_take(2) == 2 && seq_track_get(0, 9, TK_LEN) == 16);                       /* pleine : elle boucle sur ce qui a servi */
    h = seq_hits(9), avance(pas * 16), CHECK(seq_hits(9) == h + 1);
    seq_init(1), seq_bpm(150), seq_take(0), seq_rec(9, 0, 0), avance(pas), seq_rec_end(0), avance(pas * 50), seq_play(1, 0), avance(pas / 2);              /* PLAY sans fermer */
    CHECK(seq_take(2) == 2 && seq_hits(9) == 1 && seq_track_get(0, 9, TK_LEN) == 16);
    /* des touches plus rapides que les pas : chacune a le sien, dans l'ordre */
    seq_init(1), seq_bpm(150), seq_take(0);
    for (k = 0; k < 6; k++) CHECK(seq_rec(9, k, 0) == k), avance(pas * 7 / 10);
    /* une note tenue a la main : le pas d'avant ne la coupe pas */
    seq_init(1), seq_bpm(150), seq_step_set(0, 9, 0, SK_FLAGS, 1), seq_step_set(0, 9, 0, SK_GATE, 8), seq_play(1, 0), avance(pas / 2);
    seq_hand(9, 1), track_on(seq_track(9), 40, .6f, 0), avance(pas); CHECK(seq_track(9)->y.gate); seq_hand(9, 0), CHECK(!seq_track(9)->y.gate);
    /* n'importe quoi, dans n'importe quel ordre : jamais de pas invalide */
    { uint32_t z = 5; seq_init(1), seq_demo();
      for (k = 0; k < 6000; k++) {
        z = z * 1664525u + 1013904223u; h = (int)(z >> 10 & 1023), p = (int)(z >> 20 & 15);
        switch (z >> 28) { case 0: seq_take(0); break; case 1: seq_take(1); break; case 2: seq_play(h % 3, 0); break; case 3: seq_select(p); break; case 4: seq_track_set(p, h % 12, TK_SPEED, h % 7); break;
            case 5: seq_track_set(seq_now(12), h % 12, TK_LEN, 1 + h % 64); break; case 6: seq_pat_set(seq_now(12), PK_SWING, 50 + h % 26); break; case 7: seq_rec_end(0); break; case 8: seq_bpm(40 + h % 261); break;
            case 9: seq_clear(p); break; case 10: seq_song_set(h % 3, p, h % 3, 0); break; default: seq_rec(h % 12, h % 40 - 20, h & 1); }
        o = seq_render(1 + h % 128); if (k % 50 == 0) CHECK(t_finite(o, 2)); if (h % 5 == 0) avance(h * 20);
        if (k % 100 == 0) for (p = 0; p < 16; p++) { static uint8_t b[SEQ_BLOB]; CHECK(seq_track_get(p, 9, TK_LEN) >= 1 && seq_track_get(p, 9, TK_LEN) <= 64 && seq_pat_get(p, PK_LEN) <= 64); h = seq_blob(1 + 2 * p, b); for (int i = 0; i + 4 < h; i += 5) if (b[i + 2] < 1 || b[i + 2] > 128 || (int8_t)b[i + 4] < -23 || (int8_t)b[i + 4] > 23) CHECK(0); }
      } }
}