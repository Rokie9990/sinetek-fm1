/* SPDX-License-Identifier: MPL-2.0 */
/* SINUS : quatre sinus qui se modulent, huit cablages. */
#pragma once
#include "osc.h"

typedef struct { uint8_t mod[4], out, ring; } algo_t;    /* bit 0 = S1 .. bit 3 = S4 */
static const algo_t ALGOS[8] = {
    {{2, 4, 8, 0}, 1, 0},                /* S4>S3>S2>S1 */
    {{2, 0, 8, 0}, 5, 0},                /* S2>S1  S4>S3 */
    {{14, 0, 0, 0}, 1, 0},               /* S2+S3+S4 > S1 */
    {{8, 8, 8, 0}, 7, 0},                /* S4 > (S1, S2, S3) */
    {{2, 4, 0, 0}, 9, 0},                /* S3>S2>S1  +S4 */
    {{0, 0, 0, 0}, 0, 1},                /* S1xS2  S3xS4 */
    {{0, 0, 0, 0}, 15, 0},               /* tout s'entend */
    {{2, 13, 0, 0}, 1, 0},               /* boucle S1>S2>S1, S3 et S4 dedans */
};
typedef struct { osc_t o[4]; float note, to; const algo_t *g; float gain, pm[4], w[11]; uint8_t gate, fresh, used; } sine4_t;

static inline int sine4_active(const sine4_t *y)
{
    int i, w = !y->g || y->g->ring ? 15 : y->g->out;
    if (y->gate) return 1;
    for (i = 0; i < 4; i++) if ((w >> i & 1) && y->o[i].env.e > .0003f) return 1;
    return 0;
}
static inline void sine4_on(sine4_t *y, float note, float vel, int slide)
{
    int i, on = sine4_active(y) && y->g, held = y->gate && y->g;
    (void)vel;                           /* la velocite passe par la piste et par les connexions */
    y->to = note, y->gate = 1;
    if (slide && held) return;            /* lie : la hauteur glisse, les enveloppes continuent */
    y->note = note;
    if (!on) { for (i = 0; i < 4; i++) osc_reset(&y->o[i]), y->pm[i] = 0; y->fresh = 1; }
    for (i = 0; i < 4; i++) env_on(&y->o[i].env);
}
static inline void sine4_off(sine4_t *y) { int i; y->gate = 0; for (i = 0; i < 4; i++) env_off(&y->o[i].env); }
static inline void sine4_tick(sine4_t *y, const sound_t *s, const mod_t *m)
{
    float hz[4]; int i, j, snap = y->fresh;
    y->g = &ALGOS[(int)s->v[P_ALGO] - 1];
    y->gain = y->g->ring ? .8f : y->g->out == 15 ? .5f : y->g->out == 7 ? .577f : y->g->out == 1 ? 1 : .707f;
    {   const uint8_t *q = y->g->mod;
        y->w[0] = (float)(q[2] >> 3 & 1), y->w[1] = (float)(q[1] & 1), y->w[2] = (float)(q[1] >> 2 & 1), y->w[3] = (float)(q[1] >> 3 & 1);
        y->w[4] = (float)(q[0] >> 1 & 1), y->w[5] = (float)(q[0] >> 2 & 1), y->w[6] = (float)(q[0] >> 3 & 1);
        for (i = 0; i < 4; i++) y->w[7 + i] = (float)(y->g->out >> i & 1);
    }
    y->used = y->g->mod[0] | y->g->mod[1] | y->g->mod[2];
    if (y->note != y->to) {
        y->note += (y->to - y->note) * (1 - p2(-4.3f * CTLN / (SR * .001f * s->v[P_GLIDE])));
        if (y->to - y->note < .002f && y->note - y->to < .002f) y->note = y->to;
    }
    for (i = 0; i < 4; i++) {
        const float *v = &s->v[P_S1 + i * O_N];
        hz[i] = osc_hz(s, i, y->note);
        osc_tick(&y->o[i], s, m, i, hz[i], 0, snap);
        y->o[i].mute = y->o[i].lev.v == 0 && y->o[i].lev.d == 0 && !(m->has >> (4 * i + M_LEVEL) & 1);
        env_tick(&y->o[i].env, v[O_ATT], v[O_DEC], v[O_SUS], v[O_REL]);
    }
    for (j = 0; j < 4; j++) {            /* le plafond de chaque modulateur : son porteur le plus aigu */
        float fc = 0; int used = 0;
        for (i = 0; i < 4; i++) if (y->g->mod[i] >> j & 1) { used = 1; if (hz[i] > fc) fc = hz[i]; }
        if (used) osc_index(&y->o[j], s, fc, hz[j], snap);
    }
    y->fresh = 0;
}
/* n trames, sinus par sinus, du plus haut modulateur au porteur ; le cablage en boucle, lui, se calcule trame par trame */
static inline int sine4_can(const sine4_t *y) { return y->g && !(y->g->mod[1] & 1); }
static inline void sine4_block(sine4_t *y, work_t *b, const float *const *ml, const float *const *lv, int n)
{
    const algo_t *g = y->g; const float G = y->gain; int i, j, c;
    for (i = 3; i >= 0; i--) {
        osc_t *o = &y->o[i]; float *p = 0; const int used = y->used >> i & 1;
        if (o->mute) {
            float z = 0;
            for (j = 0; j < n; j++) { float f = o->inc.v += o->inc.d; if (ml[i]) { f *= ml[i][j]; if (f > .45f) f = .45f; } if ((o->ph += f) >= 1) o->ph -= 1; o->env.e += o->env.a, b->o[i][j] = z; }
            o->x = 0;
        } else {
            for (j = i + 1; j < 4; j++) if (g->mod[i] >> j & 1) {
                if (!p) p = b->o[j]; else { if (p != b->pm) for (c = 0; c < n; c++) b->pm[c] = p[c]; p = b->pm; for (c = 0; c < n; c++) p[c] += b->o[j][c]; }
            }
            osc_block(o, n, ml[i], lv[i], p, used, b->o[i]);
        }
        if (used) y->pm[i] = b->o[i][n - 1];
    }
    if (g->ring) { for (j = 0; j < n; j++) b->x[j] = (b->o[0][j] * b->o[1][j] + b->o[2][j] * b->o[3][j]) * G; return; }
    if (g->out == 15) { for (j = 0; j < n; j++) b->x[j] = (b->o[0][j] + b->o[1][j] + b->o[2][j] + b->o[3][j]) * G; return; }
    for (j = 0; j < n; j++) b->x[j] = b->o[0][j];
    for (i = 1; i < 4; i++) if (g->out >> i & 1) for (j = 0; j < n; j++) b->x[j] += b->o[i][j];
    for (j = 0; j < n; j++) b->x[j] *= G;
}
static inline float sine4_run(sine4_t *y, const mod_t *m)
{
    const algo_t *g = y->g;
    const float *w = y->w;
    float a[4]; int i;
    if (!g) return 0;

    for (i = 3; i >= 0; i--) {           /* w : qui module qui, prepare par sine4_tick */
        float p = i == 3 ? 0 : i == 2 ? w[0] * y->pm[3] : i == 1 ? w[1] * y->pm[0] + w[2] * y->pm[2] + w[3] * y->pm[3] : w[4] * y->pm[1] + w[5] * y->pm[2] + w[6] * y->pm[3];
        float s = osc_run(&y->o[i], m, i, p) * env_run(&y->o[i].env);
        a[i] = s * y->o[i].x;
        if (y->used >> i & 1) y->pm[i] = osc_pm(&y->o[i], s);
    }
    if (g->ring) return (a[0] * a[1] + a[2] * a[3]) * y->gain;
    return (a[0] * w[7] + a[1] * w[8] + a[2] * w[9] + a[3] * w[10]) * y->gain;
}
