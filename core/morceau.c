/* SPDX-License-Identifier: MPL-2.0 */
/* Le morceau de demonstration : hardtek, 174 BPM, environ trois minutes. Il sert de projet de depart et de test d'ecoute.
 * Un caractere par pas : . rien, x frappe, X accent, 0-9 a b c : demi-tons, A-M : les memes en glissant, - la note dure un pas de plus. */
#include "seq.h"
enum { K, K2, SN, CL, HH, OH, P1, P2, AC, BA, ST, LE };

/* la longueur du texte est la longueur de la piste ; acc : les pas accentues */
static void put(int p, int t, const char *s, const char *acc)
{
    int i, last = -1, gate = 0;
    for (i = 0; s[i] && i < SEQ_S; i++) {
        int c = s[i], n = 0, f = SF_ON;
        if (c == '-') { if (last >= 0) seq_step_set(p, t, last, SK_GATE, gate += 8); continue; }
        if (c == '.') { last = -1; continue; }
        if (c == 'X') f |= SF_ACC;
        else if (c >= 'A' && c <= 'P') n = c - 'A', f |= SF_SLIDE;
        else if (c >= '0' && c <= '9') n = c - '0';
        else if (c >= 'a' && c <= 'o') n = c - 'a' + 10;
        if (acc) { int k = 0; while (acc[k]) k++; if (acc[i % k] == '!') f |= SF_ACC; }
        seq_step_set(p, t, i, SK_FLAGS, f), seq_step_set(p, t, i, SK_NOTE, n), last = i, gate = 5;
    }
    seq_track_set(p, t, TK_LEN, i);
}
static void sweep(int p, int t, int id, int a, int b)    /* un verrou par pas joue, de a vers b */
{
    int s, n = seq_track_get(p, t, TK_LEN);
    for (s = 0; s < n; s++) if (seq_step_get(p, t, s, SK_FLAGS) & SF_ON) seq_lock(p, t, s, id, a + (b - a) * s / (n - 1));
}
static void hats(int p) { put(p, HH, "x.xxx.xxx.xxx.xx", "!..."), put(p, OH, "..x...x...x...x.", 0); }
static void tribe(int p) { put(p, P1, "..x..x....x..x....x..x.x..x..xx.", "..!..........!.."); }
/* le break decoupe : un caractere par tranche de deux pas, 0-9 A-F ; . rien */
static void brk(int p, const char *s)
{
    int i;
    for (i = 0; s[i] && i < 32; i++) {
        int n = s[i] >= 'A' ? s[i] - 'A' + 10 : s[i] - '0';
        if (s[i] == '.') continue;
        seq_step_set(p, P2, 2 * i, SK_FLAGS, SF_ON), seq_lock(p, P2, 2 * i, P_SLICE, n);
    }
    seq_track_set(p, P2, TK_LEN, 2 * i);
}

/* ---- NUIT MENTALE : 172 BPM, environ deux minutes, sol mineur (Gm, Eb, F, Dm : une mesure chacun) ---- */
#define MEL_A "7-.7-.a-7-.5-.3-" "3-.3-.7-3-.2-.0-" "5-.5-.a-5-.3-.2-" "2-.5-.7-a-.7-.5-"
#define MEL_B "c-.c-.e-f-.e-.c-" "c-.a-.8-7-.8-.a-" "e-.c-.a-5-.7-.a-" "7-.a-.7-c-----.."
#define ARP "3.7c.fc.3.7c.fc." "3.8c.fc.3.8c.fc." "2.5a.ea.2.5a.ea." "2.7a.ea.2.7a.e7."
#define BAS "..0...0...0...0." "..8...8...8...8." "..a...a...a...a." "..7...7...7...a."
#define ROU ".000.000.000.000" ".888.888.888.888" ".aaa.aaa.aaa.aaa" ".777.777.777.aaa"
#define ACI "0.0M.0D0.0cK.0A0" "3.0M.0D8.0cH.3A0" "5.5K.5F0.5aM.5A2" "2.2K.7F2.7aH.5D2"
#define PIED "X...X...X...X..."
#define ACC "!..!...!..!.!..."
static void son(int t, const char *n)
{
    patch_t p; int i, k;
    for (i = 0; preset_get(i, &p); i++) { for (k = 0; n[k] && n[k] == p.name[k]; k++) {} if (n[k] == p.name[k]) { *seq_kit(t) = p, track_patch(seq_track(t), &p); return; } }
}
static void regle(int t, int id, int v) { seq_kit(t)->p[id] = (uint8_t)v, track_set(seq_track(t), id, v); }
static void tous(int p, int t, int id, int v) { sweep(p, t, id, v, v); }
/* la pluck devient une nappe, par des verrous */
static void nappe(int p, int c0, int c1)
{
    int i;
    put(p, ST, "0--------------." "3--------------." "2--------------." "2--------------.", 0), sweep(p, ST, P_CUT, c0, c1);
    tous(p, ST, P_W1, W_SAW), tous(p, ST, P_W2, W_SAW), tous(p, ST, P_RES, 20), tous(p, ST, P_VOL, 88);
    for (i = 0; i < 4; i++) tous(p, ST, P_S1 + i * O_N + O_ATT, 70), tous(p, ST, P_S1 + i * O_N + O_SUS, 105), tous(p, ST, P_S1 + i * O_N + O_REL, 92);
}
static void batterie(int p)
{
    hats(p), put(p, OH, "..x...x...x...x.", 0), put(p, CL, "....X.......X...", 0);
    put(p, P1, "x..x..x.x..x", "!.....!....."), seq_step_set(p, P1, 3, SK_COND, 60), seq_step_set(p, P1, 11, SK_COND, C_AB + 1);         /* douze pas contre seize */
    seq_step_set(p, HH, 14, SK_ROLL, 3), seq_step_set(p, HH, 14, SK_COND, C_AB + 5), seq_step_set(p, HH, 7, SK_MICRO, 5), seq_step_set(p, HH, 11, SK_MICRO, 4);
}
static void echo_fin(int p, int t, int s) { seq_lock(p, t, s, P_ECHO, 115); }
void seq_morceau(void)
{
    static const line_t SONG[] = {
        {0, 1, 1 << K | 1 << K2}, {0, 1, 0}, {1, 1, 1 << AC}, {1, 2, 0}, {2, 1, 0}, {3, 1, 0}, {4, 1, 0},
        {5, 1, 0}, {6, 1, 0}, {5, 1, 0}, {6, 1, 0}, {7, 2, 0}, {8, 1, 0}, {9, 1, 0}, {10, 1, 0}, {9, 1, 0}, {10, 1, 0}, {11, 2, 0}};
    int p, i, s;
    for (p = 0; p < SEQ_P; p++) seq_clear(p);
    for (p = 0; p < 12; p++) seq_pat_set(p, PK_LEN, 64);
    for (i = 0; i < SEQ_SONG; i++) seq_song_set(i, 0, 0, 0);
    son(K2, "MENTAL CARRE"), son(ST, "PLUCK CARRE"), son(LE, "SUPER SCIE"), regle(LE, P_ECHO, 56), regle(ST, P_ECHO, 74), regle(LE, P_CUT, 104);
    seq_level(LE, 106), seq_level(ST, 100), seq_level(OH, 98), seq_bpm(172), seq_side(BA, 60), seq_side(ST, 60), seq_side(LE, 40), seq_side(P2, 40), seq_side(AC, 35);
    /* 1 : l'entree, l'arpege s'ouvre sous le kick */
    put(0, K, PIED PIED PIED "X...X...X...X.x.", 0), sweep(0, K, P_LP, 34, 98), put(0, ST, ARP, ACC), sweep(0, ST, P_CUT, 26, 62);
    put(0, OH, "..x...x...x...x.", 0), put(0, P1, "x..x..x.x..x", "!.....!....."), seq_step_set(0, P1, 3, SK_COND, 60);
    /* 2 : la basse et l'acide */
    batterie(1), put(1, K, PIED PIED PIED "X...X...X..xX.xx", 0), put(1, BA, BAS, 0), put(1, AC, ACI, ACC), sweep(1, AC, P_CUT, 24, 60);
    seq_step_set(1, K, 63, SK_ROLL, 3), seq_step_set(1, K, 63, SK_COND, C_AB + 1);
    /* 3 et 4 : la pause, la melodie arrive de loin sur une nappe */
    nappe(2, 38, 56), put(2, LE, MEL_A, "!..............."), sweep(2, LE, P_CUT, 46, 78), tous(2, LE, P_ECHO, 95);
    put(2, P1, "x..x..x.x..x", "!.....!....."), brk(2, "0..............C");
    nappe(3, 56, 78), put(3, LE, MEL_B, "!..............."), sweep(3, LE, P_CUT, 70, 100), tous(3, LE, P_ECHO, 90), hats(3), brk(3, "0...4...0...4.67");
    put(3, K, "X..............." "X..............." "X.......X......." "X...X...X.X.X.X.", 0), sweep(3, K, P_LP, 40, 80);
    /* 5 : la montee ; le kick accelere et grimpe, puis plus rien, trois coups, et c'est parti */
    put(4, K, PIED PIED "X.X.X.X.X.X.X.X." "xxxxxxxx........", 0); for (s = 32; s < 56; s++) if (seq_step_get(4, K, s, SK_FLAGS) & SF_ON) seq_lock(4, K, s, P_TUNE, 24 + (s - 32) / 2);
    put(4, SN, "x...x...x...x..." "x...x...x...x..." "x.x.x.x.x.x.x.x." "xxxxxxxx........", 0), sweep(4, SN, P_VOL, 56, 116), sweep(4, SN, P_TUNE, 20, 36);
    for (s = 48; s < 56; s++) seq_step_set(4, SN, s, SK_ROLL, 2);
    put(4, LE, "0--------------." "3--------------." "5--------------." "7------.a------.", 0), sweep(4, LE, P_CUT, 60, 120), tous(4, LE, P_ECHO, 80);
    put(4, AC, ACI, ACC), sweep(4, AC, P_CUT, 34, 96), hats(4), put(4, HH, "x.xxx.xxx.xxx.xx" "x.xxx.xxx.xxx.xx" "xxxxxxxxxxxxxxxx" "xxxxxxxx........", "!...");
    for (s = 56; s < 64; s++) seq_step_set(4, AC, s, SK_FLAGS, 0);
    put(4, K2, "................" "................" "................" "............X.Xx", 0), seq_step_set(4, K2, 63, SK_ROLL, 3);
    seq_step_set(4, P2, 56, SK_FLAGS, SF_ON), seq_lock(4, P2, 56, P_SLICE, 4), seq_lock(4, P2, 56, P_SREV, 1), seq_track_set(4, P2, TK_LEN, 64);
    /* 6 et 7 : le drop, tout le monde et la melodie */
    batterie(5), put(5, K, PIED PIED PIED "X...X...X...X.x.", 0), put(5, BA, BAS, 0), put(5, AC, ACI, ACC), sweep(5, AC, P_CUT, 30, 54), tous(5, AC, P_VOL, 76);         /* l'acide laisse la place a la melodie */
    seq_copy(5, 6), put(5, LE, MEL_A, "!.....!........."), put(5, ST, ARP, ACC), put(6, LE, MEL_B, "!.....!........."), put(6, ST, ARP, ACC);
    put(6, K, PIED PIED PIED "X...X...X..xX.xx", 0), seq_step_set(6, K, 63, SK_ROLL, 3), put(6, SN, "................" "................" "................" "........x.x.xxxx", 0);
    seq_step_set(6, SN, 63, SK_ROLL, 4), echo_fin(6, SN, 63);
    /* 8 : la mentale ; l'autre kick, qui change d'onde, la basse qui roule, l'acide a fond */
    batterie(7), put(7, K2, "X...X...X...X..x" "X...X...X...X.x." "X...X...X...X..x" "X..xX..xX.xxX.xx", 0), put(7, BA, ROU, 0), sweep(7, BA, P_CUT, 60, 88);
    for (s = 0; s < 64; s++) if (seq_step_get(7, K2, s, SK_FLAGS) == SF_ON) seq_lock(7, K2, s, P_W1, W_SAW), seq_lock(7, K2, s, P_SW1, 100);
    put(7, AC, ACI, ACC), sweep(7, AC, P_CUT, 52, 92), sweep(7, AC, P_RES, 96, 114), brk(7, "0123456701234A6F"), seq_step_set(7, K2, 63, SK_ROLL, 3);
    for (s = 0; s < 64; s += 16) if (seq_step_get(7, AC, s, SK_FLAGS) & SF_ON) echo_fin(7, AC, s);
    /* 9 : la relance ; l'arpege seul, en triolets, et le kick qui s'effondre */
    nappe(8, 50, 90), put(8, LE, MEL_A, "!..............."), sweep(8, LE, P_CUT, 60, 116), tous(8, LE, P_ECHO, 90), put(8, P1, "x.xx.xx.x.xx", "!....."), seq_track_set(8, P1, TK_SPEED, 5);
    put(8, SN, "................" "x...x...x...x..." "x.x.x.x.x.x.x.x." "xxxxxxxx........", 0), sweep(8, SN, P_VOL, 56, 116), sweep(8, SN, P_TUNE, 20, 38);
    put(8, K2, "X..............." "X..............." "X.......X......." "X...X...X.X.xxxx", 0); for (s = 56; s < 64; s++) if (seq_step_get(8, K2, s, SK_FLAGS) & SF_ON) seq_lock(8, K2, s, P_TUNE, 24 - (s - 56));
    seq_step_set(8, K2, 63, SK_ROLL, 4), brk(8, "0.......0.......0...4...0.2.4.67");
    /* 10 et 11 : le dernier drop, basse roulante et second kick en reponse */
    seq_copy(5, 9), seq_copy(6, 10);
    for (p = 9; p < 11; p++) put(p, BA, ROU, 0), sweep(p, AC, P_CUT, 48, 84), brk(p, "0123456701234A6F"), sweep(p, LE, P_CUT, 100, 118), put(p, P1, "................", 0);         /* le break remplace les percussions */
    put(9, K, PIED PIED PIED "X...X...X.......", 0), put(9, K2, "................" "................" "................" "...........xX.xx", 0), seq_step_set(9, K2, 63, SK_ROLL, 3);
    put(10, K, PIED PIED PIED "X...X...........", 0), put(10, K2, "................" "................" "................" "........X.xxX.xx", 0), sweep(10, K2, P_MORD, 60, 110), seq_step_set(10, K2, 63, SK_ROLL, 4);
    for (p = 9; p < 11; p++) for (s = 54; s < 64; s++) seq_step_set(p, ST, s, SK_FLAGS, 0);         /* l'arpege se tait sous le roulement du kick */
    for (s = 56; s < 64; s++) seq_step_set(10, P2, s, SK_FLAGS, 0), seq_step_set(10, AC, s, SK_FLAGS, 0), seq_step_set(10, HH, s, SK_FLAGS, 0), seq_step_set(10, OH, s, SK_FLAGS, 0), seq_step_set(10, BA, s, SK_FLAGS, 0);
    seq_step_set(10, SN, 63, SK_ROLL, 0);                     /* et la derniere fois, tout s'arrete : kick, caisse et melodie */
    /* 12 : la sortie, tout se referme */
    put(11, K, PIED PIED PIED PIED, 0), sweep(11, K, P_LP, 98, 36), put(11, ST, ARP, ACC), sweep(11, ST, P_CUT, 62, 24), put(11, OH, "..x...x...x...x.", 0), put(11, P1, "x..x..x.x..x", "!.....!....."), put(11, BA, BAS, 0), sweep(11, BA, P_CUT, 80, 30);
    for (i = 0; i < (int)(sizeof SONG / sizeof SONG[0]); i++) seq_song_set(i, SONG[i].pat, SONG[i].rep, SONG[i].mute);
}

#define ACID1 "0.0M.0D0.A3F.0cA0.0M.0D0.F8D1.a00.0M.0D0.A3F.0cA0.3F.8H7.F3D1.0c"
#define BASS1 "..0...0...0...0...0...0...0...3...0...0...0...0...0...0...5...3."
void seq_demo(void)
{
    static const line_t SONG[] = {
        {0, 2, 0}, {0, 1, 1 << K}, {1, 3, 0}, {2, 3, 0}, {3, 4, 0}, {4, 1, 0},
        {5, 3, 0}, {6, 2, 0}, {7, 4, 0}, {8, 2, 0}, {10, 1, 0}, {2, 1, 1 << K | 1 << BA}, {4, 1, 0}, {7, 2, 0}, {8, 2, 0}, {9, 2, 0}};
    int p, i, s;
    for (p = 0; p < SEQ_P; p++) seq_clear(p);
    for (p = 0; p < 11; p++) seq_pat_set(p, PK_LEN, 64);
    for (i = 0; i < SEQ_SONG; i++) seq_song_set(i, 0, 0, 0);
    seq_bpm(174), seq_side(BA, 60), seq_side(ST, 70), seq_side(LE, 50), seq_side(P2, 40), seq_side(AC, 30);
    /* 1 : l'entree, le kick s'ouvre */
    put(0, K, "X...X...X...X...X...X...X...X...X...X...X...X...X...X...X...X.x.", 0), sweep(0, K, P_LP, 30, 98);
    put(0, OH, "..x...x...x...x.", 0), tribe(0);
    /* 2 : la basse */
    put(1, K, "X...X...X...X...X...X...X...X.x.", 0), put(1, BA, BASS1, 0), hats(1), tribe(1);
    /* 3 : l'acide monte */
    seq_copy(1, 2), put(2, AC, ACID1, "!..!...!..!.!..."), sweep(2, AC, P_CUT, 24, 62), put(2, CL, "....X.......X...", 0);
    /* 4 : tout le monde */
    seq_copy(2, 3), sweep(3, AC, P_CUT, 46, 74), put(3, SN, "....X.......X..x....X.......X.xx", 0);
    seq_step_set(3, SN, 30, SK_COND, C_AB + 1), seq_step_set(3, SN, 31, SK_ROLL, 3), seq_step_set(3, HH, 14, SK_ROLL, 3), seq_step_set(3, HH, 14, SK_COND, C_AB + 5);
    /* 5 : la relance, le kick s'arrete et la caisse accelere */
    put(4, K, "X...X...X...X...X...X...X...X...X...X...X...X...................", 0), put(4, BA, BASS1, 0), hats(4);
    put(4, SN, "....X.......X.......X.......X...x...x...x...x...x.x.x.x.xxxxxxxx", 0), sweep(4, SN, P_CUT, 60, 120);
    for (s = 60; s < 64; s++) seq_step_set(4, SN, s, SK_ROLL, 2);
    put(4, AC, ACID1, "!..!...!..!.!..."), sweep(4, AC, P_CUT, 40, 96);
    /* 6 : la pause, stabs et nappe */
    put(5, ST, "0--..0--..0-....0--..0--..3-....0--..0--..0-....8--..8--..7-....", 0), sweep(5, ST, P_CUT, 48, 92);
    put(5, LE, "0-------........3---........1---0-------........8-------7-------", 0), brk(5, "0......2.......4"), put(5, OH, "..x...x...x...x.", 0);
    /* 7 : la montee */
    seq_copy(5, 6), put(6, AC, ACID1, "!..!...!..!.!..."), sweep(6, AC, P_CUT, 20, 100), sweep(6, AC, P_RES, 90, 118);
    put(6, SN, "x.......x.......x.......x.......x...x...x...x...x.x.x.x.xxxxxxxx", 0), sweep(6, SN, P_VOL, 60, 116);
    for (s = 56; s < 64; s++) seq_step_set(6, SN, s, SK_ROLL, s < 60 ? 2 : 3), seq_step_set(6, SN, s, SK_COND, C_AB + 1);
    /* 8 : le retour, avec la melodie */
    seq_copy(3, 7), put(7, LE, "0-..0-..3-..0-..0-..0-..8-7-3-1-0-..0-..3-..0-..c-..a-..8-7-3-1-", "!..."), sweep(7, LE, P_CUT, 60, 104);
    put(7, ST, "................0..0..0.........................0..0..0...3.1...", 0);
    brk(7, "0123456701234A6F");
    /* 9 : plus dur, le second kick double les fins de phrase */
    seq_copy(7, 8), seq_clear(9), put(8, K, "X...X...X...X...X...X...X...X...X...X...X...X...X...X...........", 0);
    put(8, K2, "........................................................X.xxXxxx", 0), sweep(8, K2, P_MORD, 60, 118);
    seq_step_set(8, K2, 62, SK_ROLL, 2), seq_step_set(8, K2, 63, SK_ROLL, 3);
    /* 10 : la sortie */
    seq_pat_set(9, PK_LEN, 64), put(9, K, "X...X...X...X...X...X...X...X...X...X...X...X...X...X...X...X...", 0), sweep(9, K, P_LP, 98, 34), tribe(9), put(9, OH, "..x...x...x...x.", 0);
    put(9, BA, BASS1, 0), sweep(9, BA, P_CUT, 100, 40);
    /* 11 : le break tout seul, redecoupe */
    brk(10, "01230145089A22EF0123014508AA2222"), put(10, AC, ACID1, "!..!...!..!.!..."), sweep(10, AC, P_CUT, 30, 80), put(10, OH, "..x...x...x...x.", 0);
    seq_step_set(10, P2, 60, SK_ROLL, 2), seq_step_set(10, P2, 62, SK_ROLL, 4), seq_lock(10, P2, 14, P_SREV, 1), seq_lock(10, P2, 46, P_SREV, 1);
    for (i = 0; i < (int)(sizeof SONG / sizeof SONG[0]); i++) seq_song_set(i, SONG[i].pat, SONG[i].rep, SONG[i].mute);
}