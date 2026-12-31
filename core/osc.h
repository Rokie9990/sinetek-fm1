/* SPDX-License-Identifier: MPL-2.0 */
/* Un sinus : hauteur, niveau, forme et feedback, tous modulables. Partage par tous les moteurs. */
#pragma once
#include "mod.h"

typedef struct {
    float ph, y1, y2, x;                 /* x : le niveau du moment, 0..1 */
    ramp_t inc, lev, shp, fb, k, lim;    /* k, lim : intensite quand ce sinus module, et son plafond */
    env_t env;
    uint8_t w, mute;                     /* l'onde : W_SIN... ; mute : niveau nul, et rien ne le bouge */
} osc_t;
/* arrondit un saut de 2 sur une trame de chaque cote (polyBLEP) : moins de repliement ; d : l'avance de la phase */
static inline float blep(float p, float d)
{
    if (p < d) { p /= d; return p + p - p * p - 1; }
    if (p > 1 - d) { p = (p - 1) / d; return p * p + p + p + 1; }
    return 0;
}
static inline float wave(int w, float p, float d)        /* p de 0 a 1 ; toutes partent de zero, sauf le carre */
{
    float q = p < .5f ? p + .5f : p - .5f;
    if (w == W_TRI) return p < .25f ? 4 * p : p < .75f ? 2 - 4 * p : 4 * p - 4;
    if (w == W_SAW) return 2 * q - 1 - blep(q, d);
    return .8f * ((p < .5f ? 1.0f : -1.0f) + blep(p, d) - blep(q, d));
}

static inline void osc_reset(osc_t *o) { o->ph = o->y1 = o->y2 = o->x = 0; o->env.e = o->env.a = 0; }
/* pur : ni repli ni feedback (le SUB d'un kick) */
static inline void osc_tick(osc_t *o, const sound_t *s, const mod_t *m, int i, float hz, int pur, int snap)
{
    const float *v = &s->v[P_S1 + i * O_N], *out = &m->out[i * 4];
    float f = clampf(v[O_SHAPE] + s->v[P_PLIE] * (1 - v[O_SHAPE]) + out[M_SHAPE], 0, 1), b = clampf(v[O_FB] + out[M_FB], 0, 1);
    ramp_to(&o->inc, clampf(hz / SR, 0, .45f), snap);
    ramp_to(&o->lev, v[O_LEVEL], snap);
    o->w = pur ? W_SIN : (uint8_t)s->v[P_W1 + i];
    ramp_to(&o->shp, pur ? 0 : f, snap);
    ramp_to(&o->fb, pur ? 0 : clampf(.6f * b * b * s->v[P_MORD], 0, 1.2f) * .5f, snap);
}
/* a appeler si ce sinus en module un autre, a la frequence fc */
APART void osc_index(osc_t *o, const sound_t *s, float fc, float fm, int snap)
{
    ramp_to(&o->k, 1.5f * s->v[P_MORD], snap);
    ramp_to(&o->lim, s->v[P_DIRTY] > 0 ? 4 : pm_limit(fc, fm), snap);
}
static inline float osc_run(osc_t *o, const mod_t *m, int i, float pm)
{
    float f = ramp_run(&o->inc), x = ramp_run(&o->lev), a = ramp_run(&o->shp), b = ramp_run(&o->fb), s;
    uint32_t h = m->has >> (i * 4) & 3;
    if (h & 1) { f *= m->mul[i]; if (f > .45f) f = .45f; }
    if (h & 2) x = clampf(x + m->out[i * 4 + M_LEVEL], 0, 1);
    o->x = x;
    if ((o->ph += f) >= 1) o->ph -= 1;
    s = o->ph + pm;
    if (b > 0) s += b * (o->y1 + o->y2);
    s = wrapf(s), s = o->w ? wave(o->w, s, f) : sin1(s);
    if (a > .0005f) s = foldf(s, a);
    o->y2 = o->y1, o->y1 = s;
    return s;
}
/* Le meme sinus, n trames d'un coup : tout reste dans les registres. ml, lv : rapport de hauteur et niveau ajoute, trame par
 * trame, ou 0 ; pm : la phase recue, ou 0 ; mod : rend la phase a ajouter au sinus module, sinon le son. Au bit pres comme osc_run. */
enum { BLK = 16 };
typedef struct { float x[BLK], sub[BLK], ml[4][BLK], lv[4][BLK], o[4][BLK], pm[BLK]; } work_t;
#define ALWAYS static inline __attribute__((always_inline))
/* W onde autre que sinus, B feedback, F forme, M ml ou lv, D mod : connus a la compilation, une boucle courte par cas courant */
ALWAYS void osc_core(osc_t *o, int n, const float *ml, const float *lv, const float *pm, float *out, const int W, const int B, const int F, const int M, const int D)
{
    float ph = o->ph, y1 = o->y1, y2 = o->y2, x = o->x, inc = o->inc.v, lev = o->lev.v, shp = o->shp.v, fb = o->fb.v, e = o->env.e, k = o->k.v, l = o->lim.v;
    const float di = o->inc.d, dl = o->lev.d, ds = o->shp.d, df = o->fb.d, de = o->env.a, dk = o->k.d, dm = o->lim.d; const int w = o->w; int j;
    for (j = 0; j < n; j++) {
        float f = inc += di, s;
        x = lev += dl, e += de;
        if (M && ml) { f *= ml[j]; if (f > .45f) f = .45f; }
        if (M && lv) x = clampf(x + lv[j], 0, 1);
        if ((ph += f) >= 1) ph -= 1;
        s = ph;
        if (pm) s += pm[j];
        if (B && (fb += df) > 0) s += fb * (y1 + y2);
        if (B || pm) s = wrapf(s);       /* sinon la phase est deja entre 0 et 1 */
        s = W && w ? wave(w, s, f) : sin1(s);
        if (F && (shp += ds) > .0005f) s = foldf(s, shp);
        y2 = y1, y1 = s, s *= e;
        if (D) { float q = (k += dk) * x * x; l += dm, out[j] = (q > l ? l : q) * s; } else out[j] = s * x;
    }
    o->ph = ph, o->y1 = y1, o->y2 = y2, o->x = x, o->inc.v = inc, o->lev.v = lev, o->shp.v = shp, o->fb.v = fb, o->env.e = e, o->k.v = k, o->lim.v = l;
}
/* les cas qui reviennent le plus dans un morceau charge, chacun sa boucle, dans sa fonction */
APART void osc_wpm(osc_t *o, int n, const float *pm, float *out) { osc_core(o, n, 0, 0, pm, out, 1, 0, 0, 0, 0); }                                     /* une onde modulee */
APART void osc_mlv(osc_t *o, int n, const float *ml, const float *lv, float *out) { osc_core(o, n, ml, lv, 0, out, 0, 0, 0, 1, 1); }                   /* un modulateur qui bouge */
APART void osc_mfb(osc_t *o, int n, const float *ml, const float *lv, float *out) { osc_core(o, n, ml, lv, 0, out, 0, 1, 0, 1, 1); }                   /* le meme, avec feedback */
static __attribute__((noinline, unused)) void osc_block(osc_t *o, int n, const float *ml, const float *lv, const float *pm, int mod, float *out)
{
    const int f = o->shp.v != 0 || o->shp.d != 0, b = o->fb.v != 0 || o->fb.d != 0, m = ml || lv;
    if (!f && !b && !m) {
        if (!o->w) { if (mod) { if (!pm) { osc_core(o, n, 0, 0, 0, out, 0, 0, 0, 0, 1); return; } } else if (pm) { osc_core(o, n, 0, 0, pm, out, 0, 0, 0, 0, 0); return; } else { osc_core(o, n, 0, 0, 0, out, 0, 0, 0, 0, 0); return; } }
        else if (!mod && !pm) { osc_core(o, n, 0, 0, 0, out, 1, 0, 0, 0, 0); return; }
    }
    if (!f && b && !m && !o->w && !mod && !pm) { osc_core(o, n, 0, 0, 0, out, 0, 1, 0, 0, 0); return; }          /* la scie acide */
    if (!f && !b && !mod && !pm) { osc_core(o, n, ml, lv, 0, out, 1, 0, 0, 1, 0); return; }                        /* un synthe qui vibre */
    if (!f && !b && !m && !mod) { osc_wpm(o, n, pm, out); return; }              /* ici o->w n'est pas un sinus, et pm existe */
    if (!f && !pm && !o->w && mod) { if (b) osc_mfb(o, n, ml, lv, out); else osc_mlv(o, n, ml, lv, out); return; }
    if (mod) osc_core(o, n, ml, lv, pm, out, 1, 1, 1, 1, 1); else osc_core(o, n, ml, lv, pm, out, 1, 1, 1, 1, 0);
}
/* la phase ajoutee au sinus module, en cycles */
static inline float osc_pm(osc_t *o, float s)
{
    float q = ramp_run(&o->k) * o->x * o->x, l = ramp_run(&o->lim);
    return (q > l ? l : q) * s;
}
