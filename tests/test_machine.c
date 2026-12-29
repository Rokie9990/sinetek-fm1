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
    int t = 9, k, h; const int pas = 44100 * 15 / 150;                           /* 4410 trames */
    seq_init(1), seq_bpm(150);
    CHECK(seq_rec(t, 0, 0) == -1);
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
