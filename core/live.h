/* SPDX-License-Identifier: MPL-2.0 */
/* Le live : les gestes, et les effets sur la sortie (stutter, filtre DJ, montee). */
#pragma once
#include "seq.h"
enum { LN_DROP, LN_LEFT, LN_MUTE, LN_STUT, LN_WANT };
void EXPORT(live_mute)(int mask, int bar);               /* bar : a la prochaine mesure, sinon tout de suite */
void EXPORT(live_drop)(int bars, int rise);              /* 1, 2, 4 ou 8 mesures a partir de la prochaine ; 0 : annule, ou revient a la prochaine */
void EXPORT(live_stutter)(int d);                        /* 1 a 4 : 1/8, 1/16, 1/32, 1/64, tenu a partir du pas suivant ; 0 : lache */
void EXPORT(live_filter)(int v);                         /* 0 a 127 : coupe les aigus sous 64, les graves au-dessus */
int EXPORT(live_now)(int what);                          /* drop : 0 rien, 1 attend, 2 en cours ; pas restants ; mutes ; stutter ; mutes demandes */

enum { STUT_MAX = 8192 };
typedef struct {
    svf_t f[2], rn;
    float dj, x, wet, hz;                /* filtre : demande, position lissee, melange */
    float off[2], last[2];               /* le saut du stutter, qui fond */
    int st, cap, len, at, jump, haut;    /* st : 0 rien, 1 attend, 2 enregistre, 3 boucle ; haut : le filtre coupe les graves */
    float rg, rs, ph, inc, imp, hole, hs;        /* montee : niveau voulu et lisse, sinus ; impact ; trou */
    uint32_t seed;
    int16_t b[2][STUT_MAX];
} fx_t;
void fx_init(fx_t *f, uint32_t seed);
void fx_tick(fx_t *f, float rise, int hole);             /* toutes les 16 trames ; rise < 0 : pas de montee */
void fx_stutter(fx_t *f, int frames);                    /* la longueur voulue ; 0 : lache */
void fx_capture(fx_t *f);                                /* le pas est arrive : enregistre a partir d'ici */
void fx_run(fx_t *f, float *l, float *r, int n);