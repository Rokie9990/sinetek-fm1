/* SPDX-License-Identifier: MPL-2.0 */
/* Ce qu'une piste peut ajouter a son moteur : le LARSEN, la QUEUE d'un kick, la LARGEUR. A zero, rien ne se calcule. */
#pragma once
#include "params.h"

/* ---- LARSEN : six modes accordes sur les harmoniques de la note, dans une boucle qui sature. Ils se disputent la meme energie :
 * celui que TON favorise enfle et etouffe les autres. La note reste, l'harmonique saute, comme devant un ampli. */
enum { LAR_N = 6 };
typedef struct {
    float a[LAR_N], b[LAR_N], e[LAR_N], g[LAR_N];        /* l'etat de chaque mode ; e : son pas ; g : ce qu'il gagne par trame */
    float ton, jit, jto, pull;
    ramp_t mix, dry;
    uint32_t rnd;
    int wait;
    uint8_t on, fed, run;                /* bits : les modes que le son alimente ; ceux qui se calculent */
} larsen_t;
static inline void larsen_hit(larsen_t *l) { if (!l->rnd) l->rnd = 0x51AE77u; l->pull = nz(&l->rnd) > -.3f ? .05f : -.045f; }        /* il attaque a cote de la note, puis s'y pose */
APART void larsen_tick(larsen_t *l, float amt, float ton, float hz, int gate)
{
    static const float H[LAR_N] = {2, 3, 4, 6, 8, 12};
    const float A = 7 + 115 * amt * amt; float E = 0, fresh, bend; int i;
    if (amt <= 0 && !l->on) return;
    if (!l->rnd) l->rnd = 0x51AE77u;
    if (!l->on) { for (i = 0; i < LAR_N; i++) l->a[i] = l->b[i] = 0; l->ton = 5 * ton, l->mix.v = 0, l->dry.v = 1, l->on = 1; }
    l->ton += .2f * (5 * ton - l->ton);
    if (--l->wait <= 0) nz(&l->rnd), l->wait = 40 + (int)(l->rnd >> 26), l->jto = .013f * nz(&l->rnd);                  /* un tremblement irregulier, une dizaine de fois par seconde */
    l->jit += .05f * (l->jto - l->jit);
    for (i = 0; i < LAR_N; i++) E += l->a[i] * l->a[i] + l->b[i] * l->b[i];
    if (!(E < 1e6f)) { for (i = 0; i < LAR_N; i++) l->a[i] = l->b[i] = 0; E = 0; }
    fresh = clampf(1 - E, 0, 1), l->fed = l->run = 0;
    bend = 1 + l->jit + l->pull * fresh;
    for (i = 0; i < LAR_N; i++) {
        float d = l->ton - (float)i, w, r; const float m = l->a[i] * l->a[i] + l->b[i] * l->b[i];
        if (d < 0) d = -d;
        if (amt > 0 && d < 1.8f) l->fed |= (uint8_t)(1u << i);                   /* celui que TON favorise et ses voisins */
        else if (m < 1e-5f) { l->a[i] = l->b[i] = 0; continue; }                 /* les autres finissent de sonner, puis ne coutent rien */
        l->run |= (uint8_t)(1u << i);
        w = clampf(hz * H[i] * bend, 20, 9000) * (3.1415927f / SR);
        l->e[i] = 2 * w * (1 - w * w * (.1666667f - w * w * .0083333f));
        r = gate && amt > 0 ? A * (1 - .8f * d - E) : -28;
        l->g[i] = 1 + clampf(r, -700, 200) * (1.f / SR);
        if (gate && (l->fed >> i & 1) && E < .02f) l->a[i] += .006f * nz(&l->rnd);                    /* le souffle qui le reveille */
    }
    ramp_to(&l->mix, amt > 0 ? .62f * clampf(4 * amt, 0, 1) : l->mix.v, 0), ramp_to(&l->dry, 1 - .75f * amt, 0);
    if (amt <= 0 && E < 1e-6f) l->on = 0;
}
APART void larsen_block(larsen_t *l, float *x, int n)
{
    float s[16]; int i, j;
    for (j = 0; j < n; j++) s[j] = 0;
    for (i = 0; i < LAR_N; i++) if (l->run >> i & 1) {
        float a = l->a[i], b = l->b[i]; const float e = l->e[i], g = l->g[i], k = l->fed >> i & 1 ? .12f * e : 0;
        for (j = 0; j < n; j++) a = (a + e * b + k * x[j]) * g, b = (b - e * a) * g, s[j] += a;
        l->a[i] = a, l->b[i] = b;
    }
    for (j = 0; j < n; j++) x[j] = x[j] * (l->dry.v += l->dry.d) + (sat(2.4f * s[j] + .4f) - .38201f) * (l->mix.v += l->mix.d);
}

/* ---- QUEUE : la note grave du kick remonte entre les coups, et la frappe suivante l'ecrase ---- */
typedef struct { float ph, inc, e, to, lev; int age; dek_t dk; uint8_t on; } queue_t;
static inline void queue_hit(queue_t *q) { dek_hit(&q->dk), q->age = 0, q->to = q->e = 0, q->on = 1; }
APART void queue_tick(queue_t *q, float lev, float ms)
{
    float x = (float)q->age * 1000 * CTLN / (SR * ms);
    if (!q->on) return;
    q->lev = lev, q->to = x < 1 ? x * x * (3 - 2 * x) : p2(-2.2f * (x - 1));
    if (q->age < 1 << 20) q->age++;
    if (lev <= 0 || (x > 1 && q->to < .0006f)) q->on = 0, q->to = q->e = 0, dek_hit(&q->dk);
}
APART void queue_block(queue_t *q, float *b, int n, int follow, float ph, float inc)       /* follow : le SUB du kick joue, elle garde sa phase */
{
    int j; float e = q->e, p = q->ph;
    if (follow) p = ph, q->inc = inc;
    if (!q->on) { if (q->dk.off != 0) for (j = 0; j < n; j++) b[j] += dek(&q->dk, 0); return; }
    for (j = 0; j < n; j++) {
        float s;
        if ((p += q->inc) >= 1) p -= 1;
        e += .008f * (q->to - e);
        s = sin1(p) + .8f * sin1(wrapf(2 * p)) + .5f * sin1(wrapf(3 * p));
        b[j] += dek(&q->dk, sat(s * (.5f + 2.2f * e)) * e * q->lev * .62f);
    }
    q->ph = p, q->e = e;
}

/* ---- LARGEUR : les cotes recoivent le son, tourne en phase. Le grave reste au centre, et en mono rien ne disparait ---- */
typedef struct { float c[4], x[4], y[4], lo, ph; ramp_t w; uint8_t on, n; } wide_t;
APART void wide_tick(wide_t *w, float amt)
{
    static const float F[4] = {190, 640, 2100, 6200}; float k; int i;
    if (amt <= 0 && !w->on) return;
    if (!w->on) { for (i = 0; i < 4; i++) w->x[i] = w->y[i] = 0; w->lo = 0, w->w.v = 0, w->on = 1, w->n = 0; }
    if (!(w->n++ & 7)) {                 /* les cotes bougent lentement */
        if ((w->ph += 8 * .17f * CTLN / SR) >= 1) w->ph -= 1;
        k = 3.1415927f / SR * (1 + .3f * sin1(w->ph));
        for (i = 0; i < 4; i++) { float t = F[i] * k; t *= 1 + t * t * .3333f, w->c[i] = (t - 1) / (t + 1); }
    }
    ramp_to(&w->w, 1.25f * amt, 0);
    if (amt <= 0 && w->w.v < 1e-4f) w->on = 0;
}
APART void wide_block(wide_t *w, const float *b, float *s, int n)
{
    float lo = w->lo; int i, j;
    for (j = 0; j < n; j++) s[j] = b[j];
    for (i = 0; i < 4; i++) {
        float x = w->x[i], y = w->y[i]; const float c = w->c[i];
        for (j = 0; j < n; j++) y = c * (s[j] - y) + x, x = s[j], s[j] = y;
        w->x[i] = x, w->y[i] = y;
    }
    for (j = 0; j < n; j++) lo += .024f * (s[j] - lo), s[j] = (s[j] - lo) * (w->w.v += w->w.d);
    w->lo = lo;
}
