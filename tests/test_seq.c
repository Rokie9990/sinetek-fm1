/* SPDX-License-Identifier: MPL-2.0 */
/* Le sequenceur. A 175 BPM un pas dure 3780 trames. */
#include "test.h"
#include "import.h"
#define ST 3780
#define NS 128
static float o[NS * ST], q[NS * ST];
static void rec(float *x, int n, int blk) { int i, j, k; for (i = 0; i < n; i += k) { float *p = seq_render(k = n - i < blk ? n - i : blk); if (x) for (j = 0; j < k; j++) x[i + j] = .5f * (p[j] + p[j + k]); } }
static void run(int steps) { rec(0, steps * ST, 128); }
static void on(int p, int t, int s, int f) { seq_step_set(p, t, s, SK_FLAGS, SF_ON | f); }
/* les dates des frappes de la piste t, en trames depuis le depart */
static int dates(int t, int steps, long *d, int max)
{
    int n = 0, h = seq_hits(t), i; long total = (long)steps * ST;
    for (i = 0; i < total; i++) { rec(0, 1, 1); if (seq_hits(t) != h) { h = seq_hits(t); if (n < max) d[n] = i; n++; } }
    return n;
}

SUITE(seq_horloge)
{
    long d[64]; int n, i;
    lab_init(1); for (i = 0; i < 16; i += 4) on(0, 0, i, 0);
    CHECK(seq_now(0) == -1); seq_play(1, 0); n = dates(0, 32, d, 64);
    CHECK(n == 8); for (i = 0; i < 8; i++) CHECK(d[i] == 4L * i * ST);                           /* a la trame pres */
    CHECK(seq_mode() == 1); seq_play(0, 0); CHECK(seq_mode() == 0 && seq_now(0) == -1);
    /* longueur propre a la piste : 3 pas contre 16 */
    lab_init(1); on(0, 6, 0, 0), seq_track_set(0, 6, TK_LEN, 3), seq_play(1, 0); n = dates(6, 16, d, 64);
    CHECK(n == 6); for (i = 0; i < 6; i++) CHECK(d[i] == 3L * i * ST);
    /* vitesses */
    { static const int want[7] = {1, 1, 2, 3, 4, 6, 8}; for (i = 0; i < 7; i++) { lab_init(1); for (n = 0; n < 16; n += 4) on(0, 6, n, 0); seq_track_set(0, 6, TK_SPEED, i), seq_play(1, 0), run(16); CHECK(seq_hits(6) == want[i]); } }
    /* 64 pas */
    lab_init(1); on(0, 6, 63, 0), seq_track_set(0, 6, TK_LEN, 64), seq_play(1, 0); n = dates(6, 128, d, 64); CHECK(n == 2); CHECK(d[0] == 63L * ST && d[1] == 127L * ST);
    /* decalage et swing */
    lab_init(1); on(0, 6, 0, 0), on(0, 6, 3, 0), on(0, 6, 8, 0), seq_step_set(0, 6, 3, SK_MICRO, 12), seq_step_set(0, 6, 8, SK_MICRO, -12), seq_play(1, 0); n = dates(6, 16, d, 64);
    CHECK(n == 3); NEAR(d[1], 3.25 * ST, 1); NEAR(d[2], 7.75 * ST, 1);
    lab_init(1); for (i = 0; i < 4; i++) on(0, 6, i, 0); seq_pat_set(0, PK_SWING, 60), seq_play(1, 0); n = dates(6, 4, d, 64); CHECK(n == 4); NEAR(d[1], 1.2 * ST, 1); NEAR(d[2], 2 * ST, 1); NEAR(d[3], 3.2 * ST, 1);
    /* changer de tempo en route ne perd ni ne double aucun pas */
    lab_init(1); for (i = 0; i < 16; i++) on(0, 6, i, 0); seq_play(1, 0); run(5); i = seq_hits(6); CHECK(i == 5); seq_bpm(87); rec(0, 1, 1); LESS(seq_hits(6), 7);
    seq_bpm(175); lab_init(1); for (i = 0; i < 16; i++) on(0, 6, i, 0); seq_play(1, 0); for (i = 0; i < 200; i++) seq_bpm(100 + i % 200), rec(0, 977, 128); n = seq_hits(6); { double c = 0; for (i = 0; i < 200; i++) c += 977 * (100 + i % 200) / (44100 * 15.0); NEAR(n, c + .5, 1); }
}
SUITE(seq_conditions)
{
    int i, n, a, b;
    static const struct { int c, want; } T[] = {{0, 16}, {C_FIRST, 1}, {C_NFIRST, 15}, {C_FILL, 0}, {C_NFILL, 16}, {C_AB, 8}, {C_AB + 1, 8}, {C_AB + 5, 4}, {C_NAB + 5, 12}, {C_AB + 34, 2}, {C_NAB + 34, 14}};
    for (i = 0; i < (int)(sizeof T / sizeof T[0]); i++) { lab_init(1), on(0, 6, 0, 0), seq_step_set(0, 6, 0, SK_COND, T[i].c), seq_track_set(0, 6, TK_LEN, 4), seq_play(1, 0), run(64); CHECK(seq_step_get(0, 6, 0, SK_COND) == T[i].c); NEAR(seq_hits(6), T[i].want, 0); }
    /* 1:2 joue au premier tour, 2:2 au second */
    lab_init(1), on(0, 6, 0, 0), seq_step_set(0, 6, 0, SK_COND, C_AB), seq_play(1, 0), run(16); CHECK(seq_hits(6) == 1); run(16); CHECK(seq_hits(6) == 1); run(16); CHECK(seq_hits(6) == 2);
    /* FILL tenu */
    lab_init(1), on(0, 6, 0, 0), seq_step_set(0, 6, 0, SK_COND, C_FILL), seq_play(1, 0), run(16), seq_fill(1), run(16), seq_fill(0), run(16); CHECK(seq_hits(6) == 1);
    /* 50 % : a peu pres la moitie, et la meme suite a chaque depart */
    lab_init(1); for (i = 0; i < 16; i++) on(0, 6, i, 0), seq_step_set(0, 6, i, SK_COND, 50); seq_play(1, 0); run(1600); a = seq_hits(6); seq_play(0, 0), seq_play(1, 0), run(1600), b = seq_hits(6); CHECK(a == b); NEAR(a, 800, 60);
    seq_play(1, 0); for (n = 0, i = 0; i < 1; i++) n += seq_hits(6); CHECK(n == 0);
}
SUITE(seq_notes)
{
    long d[64]; int n, i;
    /* roulement : 4 coups dans un pas */
    lab_init(1); on(0, 6, 2, 0), seq_step_set(0, 6, 2, SK_ROLL, 4), seq_play(1, 0); n = dates(6, 16, d, 64); CHECK(n == 4); for (i = 0; i < 4; i++) NEAR(d[i], (2 + i / 4.0) * ST, 1);
    /* accent plus fort */
    lab_init(1); on(0, 6, 0, 0), on(0, 6, 8, SF_ACC), seq_play(1, 0), rec(o, 16 * ST, 128); LESS(1.15 * t_rms(o, 4 * ST), t_rms(o + 8 * ST, 4 * ST));
    /* duree, et note tenue jusqu'au glisse */
    lab_init(1), lab_sel(9), lab_load(8), lab_set(P_S1 + O_SUS, 127), lab_set(P_S1 + O_REL, 10);
    on(0, 9, 0, 0), on(0, 9, 4, 0), seq_step_set(0, 9, 4, SK_GATE, 24), on(0, 9, 8, 0), on(0, 9, 9, SF_SLIDE), seq_play(1, 0), rec(o, 16 * ST, 128);
    LESS(t_rms(o + 2 * ST, ST), .003); LESS(.03, t_rms(o + 6 * ST, ST / 2)); LESS(t_rms(o + 8 * ST - ST / 2, ST / 3), .01); LESS(.03, t_rms(o + 9 * ST - 800, 700));
    /* le pas glisse ne vient pas : la note s'arrete quand meme */
    lab_init(1), lab_sel(9), lab_load(8), lab_set(P_S1 + O_SUS, 127), lab_set(P_S1 + O_REL, 10);
    on(0, 9, 0, 0), on(0, 9, 1, SF_SLIDE), seq_step_set(0, 9, 1, SK_COND, C_FILL), seq_play(1, 0), rec(o, 16 * ST, 128); LESS(t_rms(o + 3 * ST, 8 * ST), .003);
    /* mute : rien ne part, et la piste reprend a sa place */
    lab_init(1); for (i = 0; i < 16; i++) on(0, 6, i, 0); seq_play(1, 0), seq_mute(1 << 6), run(8); CHECK(seq_hits(6) == 0); seq_mute(0), run(8); CHECK(seq_hits(6) == 8);
    /* arret : silence */
    lab_init(1), seq_demo(), seq_play(1, 0), run(16), seq_play(0, 0), rec(0, 5 * 44100, 128), rec(o, 4410, 128); LESS(t_rms(o, 4410), .001);
}
SUITE(seq_verrous)
{
    int i, n; const int T = 6;
    lab_init(1), lab_sel(T); i = lab_get(P_CUT); CHECK(i > 60);
    on(0, T, 0, 0), on(0, T, 4, 0), on(0, T, 8, 0); CHECK(seq_lock(0, T, 4, P_CUT, 20)); CHECK(seq_lock_get(0, T, 4, P_CUT) == 20 && seq_lock_get(0, T, 0, P_CUT) == -1 && seq_locks(0, T, 4) == 1);
    seq_play(1, 0), run(3); CHECK(seq_track(T)->s.t.p[P_CUT] == i); run(2); CHECK(seq_track(T)->s.t.p[P_CUT] == 20); CHECK(lab_get(P_CUT) == i);          /* le son de base ne bouge pas */
    run(4); CHECK(seq_track(T)->s.t.p[P_CUT] == i);
    /* un pas muet porte aussi un verrou, une condition fausse l'annule */
    CHECK(seq_lock(0, T, 10, P_CUT, 33)); run(2); CHECK(seq_track(T)->s.t.p[P_CUT] == 33); seq_step_set(0, T, 10, SK_COND, C_FILL); run(16); CHECK(seq_track(T)->s.t.p[P_CUT] == i);
    /* a l'arret, tout revient */
    seq_step_set(0, T, 10, SK_COND, 0), run(16); CHECK(seq_track(T)->s.t.p[P_CUT] == 33); seq_play(0, 0); CHECK(seq_track(T)->s.t.p[P_CUT] == i);
    /* tourner le son de base pendant qu'un verrou tient */
    seq_play(1, 0), run(5), lab_set(P_CUT, 90), run(4); CHECK(seq_track(T)->s.t.p[P_CUT] == 90);
    /* quantite d'une connexion */
    lab_init(1), lab_sel(T), lab_conn(2, SRC_LFO1, DST_CUT, 10), on(0, T, 0, 0), on(0, T, 4, 0); CHECK(seq_lock(0, T, 4, P_N + 2, 30)); seq_play(1, 0), run(5); CHECK(seq_track(T)->s.t.c[2].amt == -70 && seq_track(T)->s.t.c[2].src == SRC_LFO1); run(12); CHECK(seq_track(T)->s.t.c[2].amt == 10);
    /* reserve pleine : refus, rien de perdu, et on peut encore changer un verrou existant */
    lab_init(1); for (n = 0, i = 0; i < 600; i++) n += seq_lock(0, i / 64, i % 64, P_CUT, 5); CHECK(n == SEQ_L && seq_locks(0, 0, -1) == SEQ_L);
    for (i = 0; i < SEQ_L; i++) CHECK(seq_lock_get(0, i / 64, i % 64, P_CUT) == 5);
    CHECK(seq_lock(0, 0, 0, P_CUT, 9) && seq_lock_get(0, 0, 0, P_CUT) == 9); CHECK(seq_lock(0, 0, 0, P_CUT, -1)); CHECK(seq_locks(0, 0, -1) == SEQ_L - 1); CHECK(seq_lock(0, 11, 63, P_RES, 1));
    /* tous les reglages se verrouillent, aux extremes, sans valeur invalide */
    for (i = 0; i < LOCK_N; i++) { lab_init(1), on(0, 8, 0, 0), on(0, 8, 1, 0), on(0, 8, 2, 0), seq_lock(0, 8, 0, i, 0); CHECK(seq_lock(0, 8, 1, i, i < P_N ? param_max(i) : 200)); CHECK(!seq_lock(0, 8, 1, i, i < P_N ? param_max(i) + 1 : 201)); seq_play(1, 0), rec(o, 3 * ST, 128); CHECK(t_finite(o, 3 * ST)); LESS(t_peak(o, 3 * ST), 1.0001); }
}
SUITE(seq_song)
{
    int i, n;
    /* un autre pattern attend la fin du premier */
    lab_init(1), on(0, 6, 0, 0), on(1, 7, 0, 0), seq_play(1, 0), run(4), seq_select(1); CHECK(seq_now(12) == 0 && seq_now(15) == 1); run(11); CHECK(seq_now(12) == 0); run(2); CHECK(seq_now(12) == 1 && seq_hits(7) == 1 && seq_hits(6) == 1);
    /* les longueurs restent independantes tant que le pattern boucle : 5 pas contre 16 */
    lab_init(1), on(0, 6, 0, 0), seq_track_set(0, 6, TK_LEN, 5), seq_play(1, 0), run(80); CHECK(seq_hits(6) == 16);
    /* song : repetitions, mutes, fin */
    lab_init(1), on(0, 6, 0, 0), on(1, 6, 0, 0), on(1, 7, 0, 0), seq_song_set(0, 0, 2, 0), seq_song_set(1, 1, 3, 1 << 7), seq_song_set(2, 1, 1, 0), seq_play(2, 0);
    run(31); CHECK(seq_now(13) == 0 && seq_now(14) == 1); run(2); CHECK(seq_now(13) == 1 && seq_now(12) == 1); run(47); CHECK(seq_hits(7) == 0 && seq_hits(6) == 5); run(15); CHECK(seq_hits(7) == 1 && seq_mode() == 2); run(2); CHECK(seq_mode() == 0);
    n = seq_hits(6); run(32); CHECK(seq_hits(6) == n);
    lab_init(1), seq_play(2, 0); CHECK(seq_mode() == 0);                                          /* song vide */
    /* depart d'une ligne */
    on(3, 6, 0, 0), seq_song_set(0, 0, 1, 0), seq_song_set(1, 3, 1, 0), seq_play(2, 1), run(1); CHECK(seq_now(12) == 3 && seq_hits(6) == 1);
    /* pattern vide ou raccourci en pleine lecture */
    lab_init(1), seq_demo(), seq_play(1, 0), run(40), seq_pat_set(0, PK_LEN, 2); for (i = 0; i < 12; i++) seq_track_set(0, i, TK_LEN, 1); run(20), seq_clear(0), rec(o, 20 * ST, 128); CHECK(t_finite(o, 20 * ST)); CHECK(seq_mode() == 1);
}
SUITE(seq_projet)
{
    static uint8_t a[140000]; int n, m, i, k; uint32_t x = 7;
    lab_init(1), seq_demo(), seq_mute(0); n = seq_write(); CHECK(n > 1000); memcpy(a, seq_buffer(), (size_t)n);
    seq_play(2, 0), rec(o, NS * ST, 128);
    lab_init(1); CHECK(seq_used(0) == 0); memcpy(seq_buffer(), a, (size_t)n); CHECK(seq_read(n)); m = seq_write(); CHECK(m == n && !memcmp(a, seq_buffer(), (size_t)n));
    seq_play(2, 0), rec(q, NS * ST, 128); CHECK(!memcmp(o, q, sizeof o));                         /* le projet relu joue pareil */
    /* tronque ou trop long : refuse, et rien ne change */
    for (i = 0; i < n; i += 1 + n / 400) { memcpy(seq_buffer(), a, (size_t)n); CHECK(!seq_read(i)); } CHECK(!seq_read(n + 1)); CHECK(!seq_read(-5)); CHECK(!seq_read(1 << 28)); m = seq_write(); CHECK(m == n && !memcmp(a, seq_buffer(), (size_t)n));
    lab_init(1), on(5, 2, 7, 0), m = seq_write(); { static uint8_t v[140000]; memcpy(v, seq_buffer(), (size_t)m);
        for (i = 0; i < n; i += 1 + n / 100) { memcpy(seq_buffer(), a, (size_t)n); CHECK(!seq_read(i)); CHECK(seq_write() == m && !memcmp(v, seq_buffer(), (size_t)m)); } }       /* un autre projet en place : il reste intact */
    /* octets abimes : refuse, ou accepte sans rien casser */
    for (i = 0; i < 3000; i++) {
        memcpy(seq_buffer(), a, (size_t)n);
        for (k = 0; k < 3; k++) { x ^= x << 13, x ^= x >> 17, x ^= x << 5; seq_buffer()[x % (uint32_t)n] = (uint8_t)(x >> 24); }
        if (seq_read(n) && i % 20 == 0) { seq_play(1, 0), rec(o, 6000, 128); CHECK(t_finite(o, 6000)); }
    }
    /* le projet le plus gros tient dans le tampon et revient entier */
    lab_init(1); for (i = 0; i < SEQ_P; i++) { for (k = 0; k < SEQ_T * SEQ_S; k++) on(i, k / SEQ_S, k % SEQ_S, 0); for (k = 0; k < SEQ_L; k++) seq_lock(i, k / 64, k % 64, P_CUT, 1); }
    n = seq_write(); LESS(n, 140000); CHECK(seq_read(n)); CHECK(seq_write() == n);
    /* copie, effacement, valeurs absurdes */
    lab_init(1), on(2, 3, 5, SF_ACC), seq_lock(2, 3, 5, P_CUT, 7), seq_copy(2, 9); CHECK(seq_step_get(9, 3, 5, SK_FLAGS) == 3 && seq_lock_get(9, 3, 5, P_CUT) == 7 && seq_used(9)); seq_clear(9); CHECK(!seq_used(9) && seq_used(2));
    for (i = -300; i < 400; i += 7) { seq_step_set(i, i, i, i & 7, i), seq_lock(i, i, i, i, i), seq_track_set(i, i, i & 1, i), seq_pat_set(i, i & 1, i), seq_level(i, i), seq_song_set(i, i, i, i), seq_copy(i, -i), seq_clear(i), seq_select(i), seq_play(i, i); (void)seq_now(i), (void)seq_step_get(i, i, i, i), (void)seq_lock_get(i, i, i, i), (void)seq_song_get(i, i), (void)seq_level_get(i); lab_sel(i), rec(o, 200, 128); CHECK(t_finite(o, 200)); }
    n = seq_write(); CHECK(seq_read(n));
}
SUITE(seq_rendu)
{
    int i; static const int B[3] = {1, 37, 100};
    smp_house(), lab_init(1), seq_demo(), seq_play(2, 6), rec(o, NS * ST / 2, 128);
    for (i = 0; i < 3; i++) { lab_init(1), seq_demo(), seq_play(2, 6), rec(q, NS * ST / 2, B[i]); CHECK(!memcmp(o, q, sizeof(float) * NS * ST / 2)); }
    lab_init(1), seq_demo(), seq_play(2, 4), rec(o, 24 * ST, 128);                               /* avec l'acide, qui suit le kick */
    for (i = 0; i < 3; i++) { lab_init(1), seq_demo(), seq_play(2, 4), rec(q, 24 * ST, B[i]); CHECK(!memcmp(o, q, sizeof(float) * 24 * ST)); }
    seq_play(2, 6), rec(o, NS * ST / 2, 128);
    LESS(.05, t_rms(o, NS * ST / 2)); LESS(t_peak(o, NS * ST / 2), 1.0001);
    /* le labo ne change pas quand on regle une piste, et l'inverse */
    lab_init(1), lab_sel(-1); i = lab_get(P_CUT); lab_sel(8), lab_set(P_CUT, 11), lab_sel(-1); CHECK(lab_get(P_CUT) == i); lab_set(P_CUT, 99), lab_sel(8); CHECK(lab_get(P_CUT) == 11);
    lab_load(3), lab_random(5); CHECK(lab_engine() == ENG_KICK); lab_sel(-1); CHECK(lab_get(P_CUT) == 99);
    { patch_t p; int t; for (t = 0; t < SEQ_T; t++) { lab_init(1); p = *seq_kit(t); CHECK(p.name[0] != 'S' || p.name[1] != 'O'); on(0, t, 0, 0), seq_play(1, 0), rec(o, 4 * ST, 128); LESS(.004, t_rms(o, 4 * ST)); } }         /* chaque piste a un son */
}
SUITE(morceau)
{
    long n = 0; double s = 0, pk = 0; int i, lines = 0, used = 0, j;
    /* le second morceau : complet, relisible, et chaque verrou a trouve sa place */
    smp_house(), lab_init(1), seq_morceau(); for (i = 0; i < SEQ_P; i++) used += seq_used(i), CHECK(seq_locks(i, 0, -1) < SEQ_L); CHECK(used == 12);
    CHECK((i = seq_write()) > 1000); CHECK(seq_read(i)); seq_play(2, 5); rec(o, 24 * ST, 128); CHECK(t_finite(o, 24 * ST)); LESS(t_peak(o, 24 * ST), 1.0001); used = 0;
    smp_house(), lab_init(1), seq_demo(); for (i = 0; i < SEQ_SONG; i++) lines += seq_song_get(i, 1) > 0; for (i = 0; i < SEQ_P; i++) used += seq_used(i); CHECK(lines >= 8 && used >= 8);
    seq_play(2, 0);
    while (seq_mode() && n < 44100L * 400) { float *p = seq_render(128); CHECK(t_finite(p, 256)); for (j = 0; j < 256; j++) { s += p[j] * p[j]; if (fabs(p[j]) > pk) pk = fabs(p[j]); } n += 128; }
    NEAR(n / 44100.0, 185, 12); LESS(.1, sqrt(s / n / 2)); LESS(pk, 1.0001);                      /* trois minutes */
    for (i = 0; i < SEQ_T; i++) CHECK(seq_hits(i) > 0);
}
