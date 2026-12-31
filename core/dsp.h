/* SPDX-License-Identifier: MPL-2.0 */
/* Briques de base du son. De clampf a dek : repris de FTEK-1 (cryptinq/ftek-1, sound/voices.h, commit a141f51, MPL-2.0).
 * Le repli, la limite FM, les rampes et l'enveloppe sont de SINETEK. */
#pragma once
#include <stdint.h>

#define SR 44100.0f
/* une etape dans sa propre fonction : tout reuni en une seule, le compilateur manque de registres, et la FM-1 perd un sixieme de son temps */
#define APART static __attribute__((noinline, unused))
#define CTLN 32                          /* les controles lents bougent toutes les CTLN trames */

static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float p2(float x)          /* 2^x */
{
    union { float f; int32_t i; } u;
    int32_t n;
    float f;
    x = clampf(x, -30.0f, 30.0f);
    n = (int32_t)(x + 64.0f) - 64;
    f = x - (float)n;
    u.f = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013333f))));
    u.i += n * (1 << 23);
    return u.f;
}
static inline float sat(float x)         /* proche de tanh : +-1 a +-3 */
{
    float q;
    x = clampf(x, -3.0f, 3.0f);
    q = x * x;
    return x * (27.0f + q) / (27.0f + 9.0f * q);
}
static inline float sin1(float p)        /* sin(2 pi p), p de 0 a 1 */
{
    float x = p - 0.5f, a = x < 0 ? -x : x, y = -16.0f * x * (0.5f - a), b = y < 0 ? -y : y;
    return y * (0.775f + 0.225f * b);
}
static inline float nz(uint32_t *s)      /* bruit blanc, +-1 */
{
    uint32_t x = *s;
    x ^= x << 13, x ^= x >> 17, x ^= x << 5;
    *s = x;
    return (float)(int32_t)x * 4.6566e-10f;
}
static inline float kdec(float ms) { return p2(-9.97f * (float)CTLN / (SR * 0.001f * (ms < 1 ? 1 : ms))); }   /* -60 dB en ms, par bloc */
static inline float mtof(float n) { return 440.0f * p2((n - 69.0f) / 12.0f); }

typedef struct { float a1, a2, a3, k, s1, s2; } svf_t;
APART void svf_set(svf_t *f, float hz, float q)
{
    float w = 3.1415927f * clampf(hz, 15.0f, 18000.0f) / SR, w2 = w * w;
    float g = w * (1.0f + w2 * (0.3333333f + w2 * (0.1333333f + w2 * (0.0539683f + w2 * 0.06f))));
    f->k = 1.0f / q;
    f->a1 = 1.0f / (1.0f + g * (g + f->k));
    f->a2 = g * f->a1;
    f->a3 = g * f->a2;
}
static inline float svf_run(svf_t *f, float x, float *bp, float *hp)
{
    float v3 = x - f->s2, v1 = f->a1 * f->s1 + f->a2 * v3, v2 = f->s2 + f->a2 * f->s1 + f->a3 * v3;
    f->s1 = 2.0f * v1 - f->s1;
    f->s2 = 2.0f * v2 - f->s2;
    *bp = v1;
    *hp = x - f->k * v1 - v2;
    return v2;
}
/* une nouvelle frappe part de la ou etait la precedente : le saut fond en ~2 ms au lieu de claquer */
typedef struct { float last, off; } dek_t;
static inline void dek_hit(dek_t *d) { d->off = d->last; }
static inline float dek(dek_t *d, float x) { if (d->off > 1e-7f || d->off < -1e-7f) d->off *= 0.975f; else d->off = 0; return d->last = x + d->off; }

/* ---- SINETEK ---- */
static inline float wrapf(float p) { p -= (float)(int32_t)p; return p < 0 ? p + 1 : p; }
static inline float foldf(float x, float a)      /* repli : fondu vers sin(2 pi x (0.25 + 1.25 a)) */
{
    float y;
    if (a <= 0) return x;
    y = sin1(wrapf(x * (0.25f + 1.25f * a)));
    return a >= 0.125f ? y : x + (y - x) * a * 8;
}
static inline float pm_limit(float fc, float fm)         /* intensite FM maximale, en cycles (Carson, 20 kHz) */
{
    if (fm < 0.01f) return 4;
    return clampf(((20000.0f - fc) / fm - 1) * 0.1591549f, 0, 4);
}
typedef struct { float v, d; } ramp_t;                   /* une valeur lente, en ligne droite d'un bloc a l'autre */
static inline void ramp_to(ramp_t *r, float to, int snap) { if (snap) r->v = to; r->d = (to - r->v) / CTLN; }
static inline float ramp_run(ramp_t *r) { return r->v += r->d; }

typedef struct { float e, a; uint8_t gate, stage; } env_t;
static inline void env_on(env_t *v) { v->gate = 1, v->stage = 0; }
static inline void env_off(env_t *v) { v->gate = 0; }
APART void env_tick(env_t *v, float a_ms, float d_ms, float s, float r_ms)
{
    float t = v->e;
    if (!v->gate) t *= kdec(r_ms);
    else if (!v->stage) { t += 1000.0f * CTLN / (SR * (a_ms < 0.7f ? 0.7f : a_ms)); if (t >= 1) t = 1, v->stage = 1; }
    else t = s + (t - s) * kdec(d_ms);
    v->a = (t - v->e) / CTLN;
}
/* finie : l'attaque est passee, le niveau est nul et ne remonte pas */
static inline int env_dead(const env_t *v) { return v->stage && v->e < .0003f && v->a <= 0; }
static inline float env_run(env_t *v) { return v->e += v->a; }
