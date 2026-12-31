/* SPDX-License-Identifier: MPL-2.0 */
/* Les reglages d'un son. Chaque potard est un entier de 0 a 127, comme sur la machine. */
#pragma once
#include "dsp.h"

enum { ENG_SINE4, ENG_KICK, ENG_PERC, ENG_SNARE, ENG_SAMPLE, ENG_N };
enum { O_RATIO, O_FINE, O_FIXED, O_LEVEL, O_ATT, O_DEC, O_SUS, O_REL, O_SHAPE, O_FB, O_N };      /* un sinus */
enum { P_MORD, P_METAL, P_PLIE, P_BOUGE, P_S1, P_ALGO = P_S1 + 4 * O_N, P_DIRTY,
       P_CUT, P_RES, P_DTYPE, P_DAMT, P_VOL, P_PAN, P_GLIDE,
       P_L1RATE, P_L1SYNC, P_L1WAVE, P_L2RATE, P_L2SYNC, P_L2WAVE, P_MATT, P_MDEC,
       P_TUNE, P_SW1, P_T1, P_SW2, P_T2, P_HOLD, P_GATE, P_CLICK, P_FOLLOW,
       P_D1, P_EQ1F, P_EQ1G, P_EQ2F, P_EQ2G, P_D2, P_LP, P_NOISE, P_NDEC, P_NFREQ,
       P_SMP, P_SST, P_SEND, P_SLICES, P_SLICE, P_SREV, P_SMODE,
       P_W1, P_W2, P_W3, P_W4, P_ECHO,
       P_FTYPE, P_LARS, P_LTON, P_WIDE, P_REV, P_TAIL, P_TSWL,
       P_N, P_OLD = P_SMP, P_MID = P_W1, P_WAV = P_FTYPE };                      /* P_OLD : le nombre de reglages avant les samples ; P_MID : avant les ondes ; P_WAV : avant le larsen */
enum { FT_LOW, FT_BAND, FT_HIGH, FT_VOWEL, FT_N };       /* le filtre ; le passe-bas est avant la distorsion, les autres apres */
enum { W_SIN, W_TRI, W_SAW, W_SQR, W_N };                /* l'onde de depart d'un sinus */
enum { SRC_OFF, SRC_LFO1, SRC_LFO2, SRC_MENV, SRC_VEL, SRC_RAND, SRC_KICK, SRC_N };
enum { M_PITCH, M_LEVEL, M_SHAPE, M_FB };                /* 4 destinations par sinus, puis les communes */
enum { DST_S1 = 0, DST_CUT = 16, DST_RES, DST_DIST, DST_PAN, DST_VOL, DST_L1RATE, DST_L2RATE, DST_L1AMT, DST_L2AMT, DST_LARS, DST_LTON, DST_N };

typedef struct { uint8_t src, dst; int8_t amt; } conn_t;                        /* amt : -100 a 100 */
typedef struct { char name[16]; uint8_t engine, family, p[P_N]; conn_t c[6]; } patch_t;
typedef struct { const char *id, *label, *unit; uint8_t def, steps, engines, curve; float lo, hi; } param_t;
typedef struct { patch_t t; float v[P_N]; } sound_t;     /* un son et ses valeurs reelles, recalculees quand il change */

extern const param_t PARAMS[P_N];        /* steps : nombre de choix, 0 si continu ; engines : masque des moteurs */
extern const char *const SRC_NAMES[SRC_N], *const DST_NAMES[DST_N], *const ENG_NAMES[ENG_N], *const WAVE_NAMES[W_N], *const FT_NAMES[FT_N];
int divi(int a, int b);                  /* une division hors du code chaud : la puce de la FM-1 supporte mal les multiplications 64 bits qu'une division par une constante y glisserait */
int param_max(int id);
float param_val(int id, uint8_t v);      /* Hz, ms, rapport, demi-tons, 0..1 */
void patch_init(patch_t *p, int engine);
void sound_load(sound_t *s, const patch_t *p);
void sound_set(sound_t *s, int id, int v);               /* borne v, ignore un id inconnu */
float osc_hz(const sound_t *s, int n, float note);       /* sinus n ; O_FIXED : O_RATIO regle 1 a 8000 Hz */
