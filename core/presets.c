/* SPDX-License-Identifier: MPL-2.0 */
#include "presets.h"
/* un sinus : rapport, niveau, declin */
#define S1(r, l, d) P_S1 + O_RATIO, r, P_S1 + O_LEVEL, l, P_S1 + O_DEC, d
#define S2(r, l, d) P_S1 + O_N + O_RATIO, r, P_S1 + O_N + O_LEVEL, l, P_S1 + O_N + O_DEC, d
#define S3(r, l, d) P_S1 + 2 * O_N + O_RATIO, r, P_S1 + 2 * O_N + O_LEVEL, l, P_S1 + 2 * O_N + O_DEC, d
#define S4(r, l, d) P_S1 + 3 * O_N + O_RATIO, r, P_S1 + 3 * O_N + O_LEVEL, l, P_S1 + 3 * O_N + O_DEC, d
#define X(n, o, v) P_S1 + (n - 1) * O_N + o, v
#define SW(a, ta, b, tb) P_SW1, a, P_T1, ta, P_SW2, b, P_T2, tb
#define DR(d1, f1, g1, f2, g2, d2, lp) P_D1, d1, P_EQ1F, f1, P_EQ1G, g1, P_EQ2F, f2, P_EQ2G, g2, P_D2, d2, P_LP, lp
#define ON(a, b, c, d) P_W1, a, P_W2, b, P_W3, c, P_W4, d
#define SUS(a, b, c, d) X(1, O_SUS, a), X(2, O_SUS, b), X(3, O_SUS, c), X(4, O_SUS, d)
#define REL(a) X(1, O_REL, a), X(2, O_REL, a), X(3, O_REL, a), X(4, O_REL, a)
#define FIN(a, b, c, d) X(1, O_FINE, a), X(2, O_FINE, b), X(3, O_FINE, c), X(4, O_FINE, d)
#define ATT(a) X(1, O_ATT, a), X(2, O_ATT, a), X(3, O_ATT, a), X(4, O_ATT, a)
#define END 255
/* rapports : 21 = x0.5, 42 = x1, 55 = x1.5, 64 = x2, 76 = x3, 85 = x4, 91 = x5, 102 = x7, 113 = x10 */
typedef struct { const char *name; uint8_t engine, family; uint8_t v[112]; conn_t c[6]; } def_t;
static const def_t D[] = {
    /* ---- kicks ---- */
    {"TRIBE ROND", ENG_KICK, F_TRIBE, {S1(42, 118, 98), S2(42, 30, 58), S3(42, 60, 98), SW(62, 62, 34, 82), P_HOLD, 14, P_GATE, 62, P_CLICK, 25,
        DR(18, 28, 50, 90, 42, 10, 88), P_VOL, 112, END}, {{0}}},
    {"HARDTEK SEC", ENG_KICK, F_HARDTEK, {S1(42, 118, 94), S2(64, 52, 52), S3(42, 52, 92), SW(84, 58, 28, 70), P_HOLD, 16, P_GATE, 50, P_CLICK, 65,
        DR(48, 38, 62, 98, 58, 30, 106), P_VOL, 106, END}, {{0}}},
    {"MENTAL BOIS", ENG_KICK, F_MENTAL, {S1(42, 118, 86), S2(76, 68, 48), S3(42, 50, 88), SW(94, 52, 20, 62), P_HOLD, 10, P_GATE, 42, P_CLICK, 95,
        DR(62, 60, 80, 92, 70, 40, 112), P_VOL, 104, END}, {{0}}},
    {"MENTALCORE", ENG_KICK, F_MCORE, {S1(42, 120, 102), S2(55, 78, 84), S3(42, 42, 96), X(1, O_SHAPE, 22), SW(88, 64, 48, 88), P_HOLD, 36, P_GATE, 58, P_CLICK, 75,
        DR(90, 50, 84, 84, 78, 58, 104), P_VOL, 102, END}, {{SRC_MENV, 5, 25}}},
    {"ACIDCORE", ENG_KICK, F_ACID, {S1(42, 112, 82), S2(91, 60, 50), S3(42, 66, 84), SW(100, 50, 14, 60), P_HOLD, 6, P_GATE, 43, P_CLICK, 90, P_FOLLOW, 0,
        DR(40, 68, 66, 112, 72, 22, 122), P_VOL, 106, END}, {{0}}},
    {"GABBER 95", ENG_KICK, F_GABBER, {S1(42, 122, 108), S2(42, 72, 94), S3(42, 34, 98), X(1, O_SHAPE, 34), X(2, O_FB, 50), SW(84, 70, 64, 96), P_HOLD, 52, P_GATE, 64, P_CLICK, 60,
        DR(112, 56, 98, 80, 88, 84, 100), P_VOL, 98, END}, {{0}}},
    {"FRENCHCORE", ENG_KICK, F_FRENCH, {S1(42, 120, 104), S2(64, 64, 78), S3(42, 46, 100), X(1, O_SHAPE, 14), SW(98, 58, 52, 80), P_HOLD, 44, P_GATE, 54, P_CLICK, 100,
        DR(84, 42, 88, 74, 60, 62, 96), P_VOL, 100, END}, {{0}}},
    {"UPTEMPO", ENG_KICK, F_UPTEMPO, {S1(42, 122, 104), S2(76, 92, 80), S3(42, 32, 92), X(1, O_SHAPE, 46), X(2, O_FB, 64), SW(110, 56, 58, 76), P_HOLD, 40, P_GATE, 48, P_CLICK, 110,
        DR(118, 74, 104, 96, 96, 96, 118), P_VOL, 96, END}, {{0}}},
    /* ---- basses ---- */
    {"OFFBEAT RONDE", ENG_SINE4, F_BASS, {P_ALGO, 1, S1(42, 112, 88), S2(42, 58, 66), S3(64, 34, 80), S4(64, 30, 60), X(1, O_SUS, 70), X(1, O_REL, 58), X(3, O_REL, 58), X(2, O_SUS, 30),
        P_CUT, 80, P_RES, 20, P_DAMT, 24, P_MDEC, 72, P_VOL, 116, END}, {{SRC_MENV, 5, 28}, {SRC_KICK, DST_VOL, -70}}},
    {"ROULANTE TEK", ENG_SINE4, F_BASS, {P_ALGO, 0, S1(42, 116, 80), S2(64, 62, 62), S3(42, 48, 70), S4(21, 30, 80), X(1, O_SUS, 50), X(1, O_REL, 50), X(2, O_SUS, 20), X(3, O_SUS, 60),
        P_CUT, 92, P_RES, 34, P_DTYPE, 1, P_DAMT, 38, P_MDEC, 64, P_VOL, 104, END}, {{SRC_MENV, DST_CUT, 30}, {SRC_MENV, 5, 24}, {SRC_KICK, DST_VOL, -75}}},
    {"REESE MENTALE", ENG_SINE4, F_BASS, {P_ALGO, 1, S1(42, 100, 110), S2(42, 74, 110), S3(42, 100, 110), S4(42, 74, 110), X(1, O_FINE, 60), X(3, O_FINE, 69), X(2, O_FB, 74), X(4, O_FB, 74),
        X(1, O_SUS, 110), X(2, O_SUS, 110), X(3, O_SUS, 110), X(4, O_SUS, 110), P_CUT, 70, P_RES, 30, P_L1RATE, 34, P_VOL, 118, END}, {{SRC_LFO1, 5, 30}, {SRC_LFO1, DST_CUT, 28}, {SRC_KICK, DST_VOL, -70}}},
    {"WOBBLE SALE", ENG_SINE4, F_BASS, {P_ALGO, 2, S1(42, 116, 110), S2(42, 66, 110), S3(64, 52, 110), S4(76, 26, 110), X(1, O_SUS, 118), X(2, O_SUS, 118), X(3, O_SUS, 118), X(4, O_SUS, 100),
        P_L1SYNC, 9, P_L1WAVE, 0, P_CUT, 84, P_RES, 48, P_DTYPE, 2, P_DAMT, 26, P_VOL, 100, END}, {{SRC_LFO1, 5, 60}, {SRC_LFO1, DST_CUT, 45}, {SRC_LFO1, 9, 40}, {SRC_KICK, DST_VOL, -60}}},
    {"SUB SATURE", ENG_SINE4, F_BASS, {P_ALGO, 4, S1(42, 84, 90), S2(42, 40, 90), S3(42, 20, 90), S4(42, 122, 110), X(1, O_SHAPE, 40), X(4, O_SUS, 112), X(4, O_REL, 60), X(1, O_REL, 60),
        P_CUT, 54, P_DAMT, 40, P_MDEC, 80, P_VOL, 112, END}, {{SRC_MENV, 2, 30}, {SRC_KICK, DST_VOL, -80}}},
    {"CHAOS GRAVE", ENG_SINE4, F_BASS, {P_ALGO, 7, S1(42, 116, 100), S2(42, 78, 100), S3(21, 50, 100), S4(85, 30, 70), X(1, O_SUS, 104), X(2, O_SUS, 100), X(3, O_SUS, 100),
        P_L1RATE, 52, P_L1WAVE, 4, P_CUT, 100, P_RES, 40, P_DTYPE, 3, P_DAMT, 18, P_VOL, 127, END}, {{SRC_LFO1, 5, 40}, {SRC_LFO1, 10, 35}, {SRC_KICK, DST_VOL, -65}}},
    /* ---- leads ---- */
    {"CRI MENTAL", ENG_SINE4, F_LEAD, {P_ALGO, 0, S1(42, 112, 110), S2(55, 66, 100), S3(64, 54, 96), S4(102, 34, 80), X(1, O_SUS, 112), X(2, O_SUS, 100), X(3, O_SUS, 80), X(1, O_REL, 72),
        P_L1RATE, 72, P_L2RATE, 30, P_CUT, 112, P_VOL, 88, END}, {{SRC_LFO1, 0, 3}, {SRC_LFO2, 5, 40}, {SRC_MENV, 9, 40}}},
    {"SCREECH", ENG_SINE4, F_LEAD, {P_ALGO, 2, S1(42, 114, 110), S2(76, 72, 104), S3(91, 56, 100), S4(42, 60, 100), X(2, O_FB, 82), X(1, O_SHAPE, 30), X(1, O_SUS, 112), X(2, O_SUS, 104), X(3, O_SUS, 90),
        P_L1RATE, 78, P_CUT, 116, P_RES, 52, P_DTYPE, 1, P_DAMT, 44, P_VOL, 100, P_MATT, 62, P_MDEC, 86, END}, {{SRC_LFO1, 0, 4}, {SRC_MENV, 4, 30}, {SRC_MENV, DST_CUT, 25}}},
    {"HOOVER SINUS", ENG_SINE4, F_LEAD, {P_ALGO, 3, S1(42, 108, 110), S2(21, 112, 110), S3(55, 88, 110), S4(42, 80, 110), X(1, O_FINE, 57), X(3, O_FINE, 72), X(4, O_FB, 92), X(1, O_SUS, 112), X(2, O_SUS, 116), X(3, O_SUS, 108), X(4, O_SUS, 112),
        P_L1RATE, 74, P_MDEC, 66, P_CUT, 106, P_DTYPE, 0, P_DAMT, 36, P_VOL, 90, END}, {{SRC_MENV, 0, -20}, {SRC_MENV, 4, -20}, {SRC_LFO1, 12, 6}}},
    {"CLOCHE INDUS", ENG_SINE4, F_LEAD, {P_ALGO, 5, S1(64, 120, 92), S2(79, 118, 88), S3(97, 100, 76), S4(106, 100, 70), X(2, O_FINE, 82), X(4, O_FINE, 40), X(1, O_SUS, 24), X(2, O_SUS, 40), X(3, O_SUS, 0), X(4, O_SUS, 20), X(1, O_REL, 88), X(2, O_REL, 88),
        P_L1RATE, 112, P_DAMT, 22, P_VOL, 122, END}, {{SRC_LFO1, 4, 10}, {SRC_RAND, 12, 12}}},
    {"SIRENE FREE", ENG_SINE4, F_LEAD, {P_ALGO, 1, S1(42, 116, 110), S2(42, 40, 110), S3(64, 40, 110), S4(64, 40, 110), X(1, O_SHAPE, 44), X(1, O_SUS, 118), X(2, O_SUS, 110), X(3, O_SUS, 110), X(4, O_SUS, 100),
        P_L1SYNC, 7, P_L1WAVE, 1, P_CUT, 100, P_VOL, 92, END}, {{SRC_LFO1, 0, 30}, {SRC_LFO1, 8, 30}, {SRC_LFO1, 5, 50}}},
    {"LASER FM", ENG_SINE4, F_LEAD, {P_ALGO, 4, S1(42, 116, 84), S2(113, 60, 70), S3(64, 50, 66), S4(64, 40, 84), X(1, O_SUS, 60), X(2, O_SUS, 60), X(4, O_SUS, 50), P_DIRTY, 1,
        P_L1RATE, 119, P_MDEC, 62, P_CUT, 122, P_VOL, 92, END}, {{SRC_LFO1, 4, 22}, {SRC_MENV, 0, 50}, {SRC_MENV, 5, 40}}},
    /* ---- percussions, caisses ---- */
    {"CONGA TRIBE", ENG_PERC, F_PERC, {S1(42, 120, 80), S2(55, 30, 58), P_SW1, 14, P_T1, 66, P_NOISE, 22, P_NDEC, 38, P_NFREQ, 88, P_DAMT, 20, P_VOL, 116, END}, {{SRC_RAND, 0, 4}}},
    {"METAL HURLANT", ENG_PERC, F_PERC, {S1(76, 116, 84), S2(97, 96, 78), X(2, O_FINE, 90), X(2, O_FB, 60), P_SW1, 0, P_NOISE, 10, P_L1RATE, 110, P_VOL, 108, END}, {{SRC_LFO1, 4, 25}, {SRC_RAND, 5, 20}}},
    {"ZAP", ENG_PERC, F_PERC, {S1(42, 120, 78), S2(21, 50, 72), X(1, O_SHAPE, 30), P_SW1, 110, P_T1, 76, P_NOISE, 0, P_DAMT, 34, P_VOL, 110, END}, {{SRC_MENV, 2, 40}}},
    {"SNARE TEK", ENG_SNARE, F_SNARE, {S1(42, 104, 70), S2(55, 84, 62), S3(76, 50, 48), P_SW1, 26, P_T1, 56, P_NOISE, 100, P_NDEC, 72, P_NFREQ, 88, P_DAMT, 30, P_VOL, 116, END}, {{0}}},
    {"SNARE CORE", ENG_SNARE, F_SNARE, {S1(48, 112, 78), S2(64, 96, 72), S3(91, 90, 66), X(1, O_SHAPE, 40), P_SW1, 40, P_T1, 60, P_NOISE, 118, P_NDEC, 80, P_NFREQ, 74, P_DTYPE, 1, P_DAMT, 72, P_VOL, 124, END}, {{SRC_RAND, 9, 20}}},
    /* ---- deuxieme serie ---- */
    {"KICK ROULANT", ENG_KICK, F_TRIBE, {S1(42, 120, 104), S2(21, 44, 74), S3(42, 70, 104), SW(54, 66, 50, 90), P_HOLD, 24, P_GATE, 66, P_CLICK, 12,
        DR(34, 18, 66, 70, 34, 14, 72), P_VOL, 95, END}, {{0}}},
    {"TOK MENTAL", ENG_KICK, F_MENTAL, {S1(42, 116, 80), S2(85, 80, 56), S3(42, 44, 84), X(2, O_FB, 40), SW(72, 44, 10, 56), P_HOLD, 4, P_GATE, 40, P_CLICK, 118,
        DR(70, 78, 104, 104, 88, 44, 116), P_VOL, 104, END}, {{0}}},
    {"BROYEUR", ENG_KICK, F_UPTEMPO, {S1(42, 124, 108), S2(55, 100, 100), S3(42, 40, 98), X(1, O_SHAPE, 70), X(2, O_FB, 90), SW(96, 62, 72, 92), P_HOLD, 60, P_GATE, 60, P_CLICK, 90,
        DR(124, 64, 116, 102, 104, 110, 110), P_L1RATE, 100, P_VOL, 92, END}, {{SRC_LFO1, 5, 30}, {SRC_MENV, 2, 30}}},
    {"ACIDE SINUS", ENG_SINE4, F_BASS, {P_ALGO, 0, S1(42, 116, 96), S2(42, 84, 90), S3(42, 50, 90), S4(42, 20, 80), X(2, O_FB, 70), X(1, O_SUS, 80), X(2, O_SUS, 90), X(1, O_REL, 54),
        P_CUT, 58, P_RES, 98, P_MDEC, 74, P_DTYPE, 1, P_DAMT, 52, P_GLIDE, 88, P_VOL, 104, END}, {{SRC_MENV, DST_CUT, 62}, {SRC_VEL, DST_CUT, 12}, {SRC_MENV, 5, 20}, {SRC_KICK, DST_VOL, -60}}},
    {"GORGE", ENG_SINE4, F_BASS, {P_ALGO, 3, S1(42, 112, 110), S2(76, 84, 110), S3(97, 70, 110), S4(42, 96, 110), X(1, O_SUS, 116), X(2, O_SUS, 110), X(3, O_SUS, 104), X(4, O_SUS, 112), X(4, O_FB, 60),
        P_L1SYNC, 8, P_L1WAVE, 1, P_L2SYNC, 7, P_CUT, 88, P_RES, 70, P_DTYPE, 2, P_DAMT, 20, P_VOL, 104, END}, {{SRC_LFO1, 5, 55}, {SRC_LFO1, 9, -55}, {SRC_LFO2, DST_CUT, 30}, {SRC_LFO1, 13, 35}, {SRC_KICK, DST_VOL, -65}}},
    {"ELASTIQUE", ENG_SINE4, F_BASS, {P_ALGO, 1, S1(42, 118, 78), S2(55, 60, 58), S3(42, 70, 86), S4(21, 48, 66), X(1, O_SUS, 40), X(3, O_SUS, 50), X(1, O_REL, 62), X(3, O_REL, 62),
        P_CUT, 74, P_RES, 56, P_MDEC, 58, P_DAMT, 30, P_VOL, 116, END}, {{SRC_MENV, 0, 14}, {SRC_MENV, 8, 14}, {SRC_MENV, 5, 45}, {SRC_KICK, DST_VOL, -60}}},
    {"ALARME INDUS", ENG_SINE4, F_LEAD, {P_ALGO, 7, S1(42, 116, 110), S2(64, 80, 110), S3(97, 50, 110), S4(21, 60, 110), X(1, O_SHAPE, 26), X(1, O_SUS, 116), X(2, O_SUS, 112), X(3, O_SUS, 100), X(4, O_SUS, 110),
        P_L1SYNC, 8, P_L1WAVE, 3, P_L2RATE, 96, P_CUT, 110, P_RES, 30, P_DTYPE, 1, P_DAMT, 40, P_VOL, 92, END}, {{SRC_LFO1, 0, 21}, {SRC_LFO2, 5, 35}, {SRC_LFO1, 9, 40}}},
    {"NAPPE HANTEE", ENG_SINE4, F_LEAD, {P_ALGO, 1, S1(42, 108, 120), S2(64, 46, 120), S3(55, 100, 120), S4(42, 52, 120), X(1, O_FINE, 60), X(3, O_FINE, 68), X(1, O_ATT, 62), X(3, O_ATT, 70), X(2, O_ATT, 84),
        X(1, O_SUS, 120), X(2, O_SUS, 110), X(3, O_SUS, 120), X(4, O_SUS, 110), X(1, O_REL, 104), X(3, O_REL, 104), X(2, O_REL, 104), X(4, O_REL, 104),
        P_L1RATE, 22, P_L2RATE, 66, P_CUT, 84, P_RES, 24, P_VOL, 74, END}, {{SRC_LFO1, 5, 50}, {SRC_LFO1, 13, -50}, {SRC_LFO2, 0, 2}, {SRC_LFO2, 8, -2}, {SRC_KICK, DST_VOL, -45}}},
    {"STAB RAVE", ENG_SINE4, F_LEAD, {P_ALGO, 6, S1(42, 110, 84), S2(50, 104, 82), S3(55, 104, 80), S4(64, 96, 76), X(2, O_FINE, 32), X(1, O_SHAPE, 60), X(2, O_SHAPE, 60), X(3, O_SHAPE, 54), X(4, O_SHAPE, 44),
        X(1, O_SUS, 30), X(2, O_SUS, 30), X(3, O_SUS, 30), X(4, O_SUS, 20), X(1, O_REL, 80), X(2, O_REL, 80), X(3, O_REL, 80), X(4, O_REL, 78),
        P_MDEC, 70, P_CUT, 82, P_RES, 34, P_DAMT, 44, P_VOL, 90, END}, {{SRC_MENV, DST_CUT, 40}, {SRC_MENV, 2, 30}}},
    {"BOUTEILLE", ENG_PERC, F_PERC, {S1(76, 120, 66), S2(91, 44, 50), P_SW1, 8, P_T1, 48, P_NOISE, 14, P_NDEC, 30, P_NFREQ, 100, P_VOL, 118, END}, {{SRC_RAND, 0, 8}, {SRC_RAND, 5, 30}}},
    {"CHARLEY SALE", ENG_PERC, F_PERC, {S1(121, 84, 54), S2(106, 118, 56), X(2, O_FB, 110), X(1, O_SHAPE, 60), P_SW1, 0, P_NOISE, 122, P_NDEC, 56, P_NFREQ, 116, P_DTYPE, 1, P_DAMT, 40, P_VOL, 116, END}, {{SRC_RAND, 1, 20}}},
    {"CLAP RAVE", ENG_SNARE, F_SNARE, {S1(64, 50, 50), S2(76, 44, 48), S3(97, 100, 60), P_SW1, 10, P_T1, 40, P_NOISE, 127, P_NDEC, 78, P_NFREQ, 82, P_L1RATE, 103, P_L1WAVE, 2, P_MDEC, 60, P_DTYPE, 0, P_DAMT, 60, P_VOL, 122, END}, {{SRC_LFO1, DST_VOL, 45}}},
    /* ---- synthes, pour les melodies ---- */
    {"ACIDE SCIE", ENG_SINE4, F_BASS, {P_ALGO, 6, S1(42, 120, 100), S2(42, 60, 100), S3(42, 0, 88), S4(42, 0, 88), X(1, O_FB, 84), X(2, O_FB, 84), X(2, O_FINE, 67), X(1, O_SUS, 100), X(2, O_SUS, 100), X(1, O_REL, 50), X(2, O_REL, 50),
        P_CUT, 42, P_RES, 104, P_MDEC, 76, P_GLIDE, 84, P_DTYPE, 1, P_DAMT, 34, P_VOL, 116, END}, {{SRC_MENV, DST_CUT, 72}, {SRC_VEL, DST_CUT, 30}, {SRC_MENV, 3, 12}, {SRC_KICK, DST_VOL, -45}}},
    {"ACIDE CARREE", ENG_SINE4, F_BASS, {P_ALGO, 1, S1(42, 118, 100), S2(64, 74, 100), S3(21, 44, 100), S4(42, 60, 100), X(1, O_SUS, 100), X(2, O_SUS, 100), X(3, O_SUS, 90), X(4, O_SUS, 90), X(1, O_REL, 48), X(3, O_REL, 48),
        P_CUT, 48, P_RES, 114, P_MDEC, 66, P_GLIDE, 80, P_DTYPE, 0, P_DAMT, 50, P_VOL, 108, END}, {{SRC_MENV, DST_CUT, 60}, {SRC_VEL, DST_CUT, 34}, {SRC_MENV, 5, 20}, {SRC_KICK, DST_VOL, -45}}},
    {"ACIDE HURLANTE", ENG_SINE4, F_LEAD, {P_ALGO, 6, S1(42, 120, 104), S2(21, 70, 104), S3(42, 0, 88), S4(42, 0, 88), X(1, O_FB, 88), X(2, O_FB, 80), X(1, O_SUS, 104), X(2, O_SUS, 104), X(1, O_REL, 56), X(2, O_REL, 56),
        P_CUT, 60, P_RES, 118, P_MDEC, 80, P_GLIDE, 86, P_DTYPE, 2, P_DAMT, 46, P_VOL, 80, P_L1RATE, 30, END}, {{SRC_MENV, DST_CUT, 48}, {SRC_VEL, DST_CUT, 30}, {SRC_LFO1, DST_CUT, 18}, {SRC_MENV, 3, 10}}},
    {"SYNTHE RAVE", ENG_SINE4, F_LEAD, {P_ALGO, 6, S1(42, 108, 104), S2(42, 100, 104), S3(42, 100, 104), S4(64, 66, 98), X(1, O_FB, 82), X(2, O_FB, 82), X(3, O_FB, 82), X(4, O_FB, 70), X(2, O_FINE, 69), X(3, O_FINE, 59),
        X(1, O_SUS, 100), X(2, O_SUS, 100), X(3, O_SUS, 100), X(4, O_SUS, 80), X(1, O_REL, 78), X(2, O_REL, 78), X(3, O_REL, 78), X(4, O_REL, 78), P_L1RATE, 70, P_MDEC, 82,
        P_CUT, 92, P_RES, 30, P_DAMT, 26, P_VOL, 96, END}, {{SRC_MENV, DST_CUT, 25}, {SRC_VEL, DST_CUT, 14}, {SRC_LFO1, 0, 1}, {SRC_LFO1, 8, -1}}},
    {"CHARLEY OUVERT", ENG_PERC, F_PERC, {S1(121, 84, 80), S2(106, 118, 82), X(2, O_FB, 110), X(1, O_SHAPE, 60), P_SW1, 0, P_NOISE, 122, P_NDEC, 82, P_NFREQ, 114, P_DTYPE, 1, P_DAMT, 34, P_VOL, 112, END}, {{SRC_RAND, 1, 15}}},
    /* ---- avec les ondes ---- */
    {"MENTAL SCIE", ENG_KICK, F_MENTAL, {S1(42, 116, 86), S2(64, 40, 50), S3(42, 50, 88), ON(W_SAW, 0, 0, 0), SW(90, 50, 16, 60), P_HOLD, 8, P_GATE, 44, P_CLICK, 70,
        DR(56, 66, 84, 100, 78, 36, 108), P_VOL, 104, END}, {{0}}},
    {"MENTAL CARRE", ENG_KICK, F_MENTAL, {S1(42, 116, 88), S2(85, 34, 54), S3(42, 40, 88), ON(W_SQR, W_TRI, 0, 0), SW(78, 56, 24, 70), P_HOLD, 14, P_GATE, 46, P_CLICK, 40,
        DR(30, 84, 96, 58, 40, 30, 96), P_VOL, 104, END}, {{0}}},
    {"TOC TRIANGLE", ENG_KICK, F_MENTAL, {S1(42, 120, 80), S2(97, 58, 44), S3(42, 56, 86), ON(W_TRI, W_SQR, 0, 0), SW(104, 42, 12, 52), P_HOLD, 14, P_GATE, 48, P_CLICK, 90,
        DR(58, 92, 70, 112, 78, 30, 118), P_VOL, 112, END}, {{0}}},
    {"SUPER SCIE", ENG_SINE4, F_SYNTHE, {P_ALGO, 6, S1(42, 112, 110), S2(42, 104, 110), S3(42, 104, 110), S4(64, 70, 104), ON(W_SAW, W_SAW, W_SAW, W_SAW), FIN(64, 69, 58, 66), SUS(108, 108, 108, 96), REL(82),
        P_CUT, 98, P_RES, 18, P_MDEC, 88, P_L1RATE, 70, P_ECHO, 40, P_VOL, 104, END}, {{SRC_MENV, DST_CUT, 22}, {SRC_LFO1, 0, 1}, {SRC_LFO1, 4, -1}}},
    {"PLUCK CARRE", ENG_SINE4, F_SYNTHE, {P_ALGO, 6, S1(42, 112, 80), S2(42, 88, 80), S3(64, 70, 72), S4(21, 60, 84), ON(W_SQR, W_SQR, W_TRI, W_SQR), FIN(62, 67, 64, 64), SUS(18, 18, 0, 24), REL(78),
        P_CUT, 62, P_RES, 52, P_MDEC, 66, P_ECHO, 80, P_VOL, 124, END}, {{SRC_MENV, DST_CUT, 52}, {SRC_VEL, DST_CUT, 16}}},
    {"NAPPE DOUCE", ENG_SINE4, F_SYNTHE, {P_ALGO, 6, S1(42, 104, 120), S2(42, 104, 120), S3(55, 76, 120), S4(21, 84, 120), ON(W_SAW, W_SAW, W_TRI, W_TRI), FIN(60, 68, 64, 64), SUS(118, 118, 116, 116), REL(100), ATT(66),
        P_CUT, 66, P_RES, 14, P_L1RATE, 20, P_L2RATE, 62, P_ECHO, 50, P_VOL, 116, END}, {{SRC_LFO1, DST_CUT, 22}, {SRC_LFO2, 0, 1}, {SRC_LFO2, 4, -1}}},
    {"LEAD TRIANGLE", ENG_SINE4, F_SYNTHE, {P_ALGO, 6, S1(42, 122, 110), S2(64, 72, 104), S3(76, 28, 90), S4(42, 0, 88), ON(W_TRI, W_TRI, W_SIN, 0), SUS(114, 100, 70, 0), REL(74), P_GLIDE, 84,
        P_CUT, 110, P_RES, 10, P_L1RATE, 74, P_DAMT, 16, P_ECHO, 64, P_VOL, 116, END}, {{SRC_LFO1, 0, 1}, {SRC_LFO1, 4, 1}}},
    {"ORGUE RAVE", ENG_SINE4, F_SYNTHE, {P_ALGO, 6, S1(42, 108, 110), S2(64, 98, 110), S3(76, 84, 110), S4(97, 74, 100), ON(W_SQR, 0, 0, 0), SUS(112, 112, 108, 90), REL(56),
        P_CUT, 116, P_RES, 8, P_L1RATE, 78, P_DAMT, 30, P_VOL, 100, END}, {{SRC_LFO1, DST_VOL, 12}, {SRC_MENV, 13, 40}}},
    {"LEAD MENTAL", ENG_SINE4, F_SYNTHE, {P_ALGO, 1, S1(42, 116, 104), S2(42, 60, 96), S3(42, 90, 104), S4(64, 40, 90), ON(W_SQR, W_TRI, W_SAW, W_SIN), FIN(62, 64, 67, 64), SUS(100, 80, 100, 70), REL(66),
        P_CUT, 78, P_RES, 84, P_MDEC, 78, P_L1RATE, 34, P_DAMT, 24, P_GLIDE, 76, P_ECHO, 48, P_VOL, 106, END}, {{SRC_MENV, DST_CUT, 34}, {SRC_LFO1, DST_CUT, 20}, {SRC_MENV, 5, 25}}},
    {"CLOCHE DOUCE", ENG_SINE4, F_SYNTHE, {P_ALGO, 1, S1(42, 116, 96), S2(85, 48, 80), S3(64, 80, 90), S4(102, 38, 74), ON(W_TRI, 0, 0, 0), FIN(64, 64, 66, 64), SUS(20, 0, 10, 0), REL(98),
        P_CUT, 116, P_L1RATE, 60, P_ECHO, 90, P_VOL, 122, END}, {{SRC_VEL, 5, 20}, {SRC_LFO1, 8, 1}}},
    /* ---- les kicks gras ---- */
    {"GROS GRAS", ENG_KICK, F_TRIBE, {S1(42, 124, 110), S2(42, 60, 84), S3(42, 54, 104), SW(66, 58, 30, 84), P_HOLD, 50, P_GATE, 65, P_CLICK, 34,
        DR(84, 26, 72, 48, 78, 40, 84), P_VOL, 76, END}, {{0}}},
    {"ENCLUME", ENG_KICK, F_HARDTEK, {S1(42, 122, 100), S2(102, 104, 62), S3(42, 60, 98), SW(102, 46, 22, 66), P_HOLD, 26, P_GATE, 57, P_CLICK, 127,
        DR(74, 88, 84, 110, 104, 50, 124), P_VOL, 80, END}, {{0}}},
    {"SOUS SOL", ENG_KICK, F_TRIBE, {S1(42, 124, 112), S2(42, 10, 50), S3(42, 90, 110), ON(W_TRI, 0, 0, 0), SW(44, 60, 20, 90), P_HOLD, 60, P_GATE, 67, P_CLICK, 4, P_TUNE, 22,
        DR(30, 12, 60, 40, 30, 10, 20), P_VOL, 70, END}, {{0}}},
    {"GRAS SCIE", ENG_KICK, F_MENTAL, {S1(42, 124, 110), S2(42, 70, 100), S3(42, 60, 106), ON(W_SAW, W_SAW, 0, 0), SW(82, 58, 40, 82), P_HOLD, 56, P_GATE, 64, P_CLICK, 60,
        DR(64, 66, 104, 88, 100, 74, 116), P_VOL, 78, END}, {{0}}},
    {"PAVE", ENG_KICK, F_HARDTEK, {S1(42, 122, 112), S2(21, 60, 100), S3(42, 50, 106), ON(W_SQR, W_TRI, 0, 0), SW(74, 60, 34, 80), P_HOLD, 64, P_GATE, 59, P_CLICK, 44,
        DR(60, 50, 102, 74, 50, 60, 66), P_VOL, 78, END}, {{0}}},
    {"PILON", ENG_KICK, F_TRIBE, {S1(42, 126, 90), S2(64, 96, 62), S3(42, 60, 86), SW(92, 62, 56, 64), P_HOLD, 20, P_GATE, 49, P_CLICK, 80,
        DR(90, 30, 98, 70, 88, 40, 94), P_VOL, 90, END}, {{0}}},
    {"GROGNE", ENG_KICK, F_MCORE, {S1(42, 124, 110), S2(55, 100, 110), S3(42, 74, 108), X(2, O_FB, 74), SW(80, 60, 40, 88), P_HOLD, 56, P_GATE, 65, P_CLICK, 50,
        DR(76, 48, 78, 80, 92, 56, 94), P_L1SYNC, 9, P_VOL, 80, END}, {{SRC_LFO1, 5, 50}, {SRC_LFO1, 7, 30}}},
    {"BULLDOZER", ENG_KICK, F_GABBER, {S1(42, 126, 114), S2(42, 90, 110), S3(42, 84, 110), X(1, O_SHAPE, 50), X(2, O_FB, 40), SW(90, 68, 56, 98), P_HOLD, 80, P_GATE, 67, P_CLICK, 70,
        DR(120, 26, 92, 70, 80, 100, 86), P_VOL, 76, END}, {{0}}},
    {"PLI GRAS", ENG_KICK, F_ACID, {S1(42, 122, 108), S2(64, 50, 90), S3(42, 110, 108), SW(86, 58, 44, 92), P_HOLD, 44, P_GATE, 64, P_CLICK, 56,
        DR(30, 24, 70, 96, 60, 20, 104), P_DTYPE, 3, P_DAMT, 34, P_MDEC, 84, P_VOL, 100, END}, {{SRC_MENV, DST_DIST, 40}}},
    {"MAMMOUTH", ENG_KICK, F_FRENCH, {S1(42, 126, 116), S2(21, 80, 112), S3(42, 90, 112), X(1, O_SHAPE, 24), SW(108, 62, 60, 86), P_HOLD, 70, P_GATE, 67, P_CLICK, 100,
        DR(96, 34, 100, 100, 96, 80, 114), P_VOL, 78, END}, {{0}}},
    /* ---- les subs dub ---- */
    {"SUB DUB", ENG_SINE4, F_BASS, {P_ALGO, 0, S1(42, 124, 112), S2(42, 8, 70), S3(42, 0, 88), S4(42, 0, 88), SUS(122, 60, 0, 0), REL(64), ATT(38),
        P_CUT, 60, P_MDEC, 70, P_GLIDE, 88, P_VOL, 86, END}, {{SRC_MENV, 5, 10}, {SRC_KICK, DST_VOL, -50}}},
    {"SUB ROND", ENG_SINE4, F_BASS, {P_ALGO, 1, S1(42, 124, 110), S2(42, 24, 90), S3(64, 60, 104), S4(42, 0, 88), ON(W_TRI, 0, W_TRI, 0), SUS(116, 60, 100, 0), REL(66), ATT(34),
        P_CUT, 54, P_RES, 24, P_MDEC, 78, P_GLIDE, 84, P_DAMT, 34, P_VOL, 120, END}, {{SRC_MENV, 5, 20}, {SRC_MENV, DST_CUT, 12}, {SRC_KICK, DST_VOL, -50}}},
    {"SUB STEPPER", ENG_SINE4, F_BASS, {P_ALGO, 1, S1(42, 126, 84), S2(42, 36, 54), S3(64, 58, 70), S4(42, 20, 54), SUS(60, 0, 20, 0), REL(50), ATT(16),
        P_CUT, 62, P_RES, 20, P_MDEC, 58, P_DAMT, 24, P_VOL, 122, END}, {{SRC_MENV, 5, 40}, {SRC_MENV, DST_CUT, 20}, {SRC_KICK, DST_VOL, -45}}},
    {"SUB TUBE", ENG_SINE4, F_BASS, {P_ALGO, 0, S1(42, 124, 112), S2(42, 40, 100), S3(42, 0, 88), S4(42, 0, 88), SUS(120, 100, 0, 0), REL(62), ATT(30),
        P_CUT, 78, P_MDEC, 80, P_GLIDE, 80, P_DTYPE, 0, P_DAMT, 92, P_VOL, 114, END}, {{SRC_MENV, 5, 25}, {SRC_KICK, DST_VOL, -55}}},
    {"WOBBLE DUB", ENG_SINE4, F_BASS, {P_ALGO, 6, S1(42, 124, 112), S2(42, 70, 112), S3(42, 60, 112), S4(42, 0, 88), ON(0, W_SAW, W_SQR, 0), FIN(64, 66, 62, 64), SUS(122, 120, 120, 0), REL(62), ATT(28),
        P_L1SYNC, 8, P_L1WAVE, 0, P_CUT, 48, P_RES, 56, P_GLIDE, 86, P_DAMT, 40, P_VOL, 104, END}, {{SRC_LFO1, DST_CUT, 34}, {SRC_LFO1, 5, 20}, {SRC_KICK, DST_VOL, -50}}},
    {"SUB GLISSE", ENG_SINE4, F_BASS, {P_ALGO, 1, S1(42, 126, 112), S2(42, 34, 112), S3(42, 60, 112), S4(21, 40, 112), ON(W_TRI, 0, 0, 0), SUS(120, 110, 116, 110), REL(74), ATT(44),
        P_L1RATE, 40, P_CUT, 58, P_RES, 44, P_GLIDE, 106, P_DTYPE, 0, P_DAMT, 30, P_VOL, 118, END}, {{SRC_LFO1, 5, 30}, {SRC_LFO1, DST_CUT, 16}, {SRC_KICK, DST_VOL, -50}}},
    /* ---- avec le larsen, la largeur, la reverb et la queue ---- */
    {"KICK GONFLE", ENG_KICK, F_MENTAL, {S1(42, 124, 100), S2(42, 34, 58), S3(42, 78, 100), SW(84, 54, 40, 72), P_HOLD, 40, P_GATE, 52, P_CLICK, 70, P_TUNE, 22,
        DR(46, 24, 62, 102, 66, 28, 108), P_TAIL, 104, P_TSWL, 84, P_WIDE, 44, P_VOL, 82, END}, {{0}}},
    {"KICK GLISSANT", ENG_KICK, F_MCORE, {S1(42, 122, 112), S2(76, 72, 66), S3(42, 82, 112), SW(66, 108, 60, 48), P_HOLD, 100, P_GATE, 62, P_CLICK, 100,
        DR(50, 74, 64, 106, 84, 46, 118), P_TAIL, 30, P_TSWL, 78, P_VOL, 60, END}, {{0}}},
    {"KICK ACCORDE", ENG_KICK, F_MENTAL, {S1(42, 122, 98), S2(42, 40, 50), S3(42, 84, 98), SW(78, 47, 70, 72), P_HOLD, 66, P_GATE, 55, P_CLICK, 104, P_TUNE, 27,
        DR(46, 24, 60, 90, 84, 30, 100), P_VOL, 66, END}, {{0}}},
    {"KICK SOMBRE", ENG_KICK, F_TRIBE, {S1(42, 124, 108), S2(42, 40, 66), S3(42, 80, 106), SW(95, 90, 74, 104), P_HOLD, 80, P_GATE, 62, P_CLICK, 24, P_TUNE, 21,
        DR(34, 48, 56, 76, 52, 22, 74), P_TAIL, 56, P_TSWL, 94, P_REV, 14, P_VOL, 64, END}, {{0}}},
    {"LARSEN MENTAL", ENG_SINE4, F_LEAD, {P_ALGO, 1, S1(42, 92, 104), S2(64, 72, 100), S3(42, 78, 104), S4(55, 60, 100), ON(W_SAW, 0, W_SQR, 0), FIN(60, 64, 68, 64), X(2, O_FB, 70), SUS(100, 100, 96, 90), REL(58),
        P_CUT, 104, P_RES, 24, P_DTYPE, 1, P_DAMT, 40, P_L1SYNC, 9, P_L1WAVE, 4, P_L2RATE, 66, P_GLIDE, 84, P_LARS, 92, P_LTON, 48, P_WIDE, 70, P_REV, 26, P_ECHO, 24, P_VOL, 64, END}, {{SRC_LFO1, DST_LTON, 34}, {SRC_LFO2, 5, 40}, {SRC_LFO1, 13, 30}, {SRC_KICK, DST_VOL, -45}}},
    {"LARSEN CRI", ENG_SINE4, F_LEAD, {P_ALGO, 0, S1(42, 100, 108), S2(42, 58, 100), S3(64, 40, 96), S4(42, 20, 88), ON(W_SAW, 0, 0, 0), SUS(108, 96, 80, 60), REL(62), X(2, O_FB, 50),
        P_CUT, 114, P_RES, 12, P_DTYPE, 2, P_DAMT, 18, P_L1RATE, 78, P_L2RATE, 46, P_GLIDE, 72, P_LARS, 112, P_LTON, 25, P_WIDE, 40, P_REV, 50, P_ECHO, 40, P_VOL, 41, END}, {{SRC_LFO1, 0, 1}, {SRC_LFO2, DST_LTON, 16}, {SRC_LFO2, 5, 25}, {SRC_KICK, DST_VOL, -35}}},
    {"GRINCEMENT", ENG_SINE4, F_LEAD, {P_ALGO, 3, S1(42, 108, 100), S2(55, 84, 100), S3(64, 70, 96), S4(21, 92, 104), ON(W_SAW, W_SQR, W_SAW, 0), X(4, O_FB, 86), SUS(100, 96, 84, 100), REL(50),
        P_FTYPE, FT_VOWEL, P_CUT, 58, P_RES, 92, P_DTYPE, 2, P_DAMT, 62, P_MDEC, 68, P_L1SYNC, 9, P_L1WAVE, 4, P_GLIDE, 92, P_LARS, 58, P_LTON, 30, P_WIDE, 90, P_ECHO, 20, P_REV, 16, P_VOL, 82, END}, {{SRC_LFO1, DST_CUT, 26}, {SRC_MENV, DST_LTON, 40}, {SRC_LFO1, 13, 40}, {SRC_KICK, DST_VOL, -50}}},
    {"BOURDON LARSEN", ENG_SINE4, F_LEAD, {P_ALGO, 6, S1(42, 70, 120), S2(42, 70, 120), S3(55, 40, 120), S4(21, 60, 120), ON(W_SAW, W_SAW, W_SAW, W_SQR), FIN(60, 69, 64, 64), SUS(118, 118, 112, 118), REL(92), ATT(50),
        P_CUT, 90, P_RES, 20, P_DAMT, 34, P_L1RATE, 30, P_L2RATE, 44, P_LARS, 66, P_LTON, 14, P_WIDE, 110, P_REV, 60, P_VOL, 52, END}, {{SRC_LFO1, DST_LTON, 22}, {SRC_LFO2, 9, 40}, {SRC_LFO1, DST_CUT, 16}, {SRC_KICK, DST_VOL, -60}}},
    {"MUR LARGE", ENG_SINE4, F_LEAD, {P_ALGO, 3, S1(42, 104, 120), S2(55, 96, 120), S3(64, 92, 120), S4(91, 84, 120), ON(W_SAW, W_SAW, W_SQR, 0), FIN(60, 68, 62, 64), X(4, O_FB, 82), SUS(118, 118, 118, 116), REL(90), ATT(44),
        P_CUT, 92, P_RES, 34, P_DTYPE, 1, P_DAMT, 46, P_L1RATE, 27, P_L2SYNC, 8, P_L2WAVE, 1, P_LARS, 24, P_LTON, 60, P_WIDE, 127, P_REV, 40, P_VOL, 61, END}, {{SRC_LFO1, 13, 60}, {SRC_LFO1, DST_CUT, 26}, {SRC_LFO2, DST_VOL, 25}, {SRC_LFO2, 15, 30}, {SRC_KICK, DST_VOL, -55}}},
    {"TOM QUI TOMBE", ENG_PERC, F_PERC, {S1(42, 122, 86), S2(42, 34, 60), P_SW1, 34, P_T1, 92, P_NOISE, 8, P_NDEC, 34, P_NFREQ, 74, P_TUNE, 12, P_CUT, 86, P_DAMT, 34, P_WIDE, 24, P_REV, 34, P_VOL, 120, END}, {{SRC_RAND, 0, 3}}},
};
const int PRESET_N = (int)(sizeof D / sizeof D[0]);
int preset_get(int i, patch_t *o)
{
    const def_t *d; int k;
    if (i < 0 || i >= PRESET_N) return 0;
    d = &D[i];
    patch_init(o, d->engine), o->family = d->family;
    for (k = 0; k < 16; k++) o->name[k] = 0;
    for (k = 0; k < 15 && d->name[k]; k++) o->name[k] = d->name[k];
    for (k = 0; d->v[k] != END; k += 2) o->p[d->v[k]] = d->v[k + 1];
    for (k = 0; k < 6; k++) o->c[k] = d->c[k];
    return 1;
}
