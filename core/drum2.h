/* SPDX-License-Identifier: MPL-2.0 */
/* PERC : S1 tordu par S2. SNARE : S1 et S2 tordus par S3. Plus un bruit filtre, avec sa duree. */
#pragma once
#include "osc.h"

typedef struct {
    osc_t o[3];
    float note, vel, pe, ne, na, hn;
    ramp_t nl;
    svf_t bf;
    dek_t dk;
    uint32_t rnd;
    uint8_t engine, on, fresh;
} drum2_t;

static inline int drum2_active(const drum2_t *d) { return d->on; }
static inline void drum2_hit(drum2_t *d, int engine, float note, float vel)
{
    int i;
    dek_hit(&d->dk);
    for (i = 0; i < 3; i++) osc_reset(&d->o[i]), env_on(&d->o[i].env);
    if (!d->rnd) d->rnd = 0xBADC0DEu;
    d->bf.s1 = d->bf.s2 = 0;
    d->engine = (uint8_t)engine, d->note = note, d->vel = vel, d->pe = d->ne = 1, d->na = 0;
    d->on = d->fresh = 1;
}
static inline void drum2_tick(drum2_t *d, const sound_t *s, const mod_t *m)
{
    const float *v = s->v;
    float hz[3], sw, live = 0;
    int i, n = d->engine == ENG_SNARE ? 3 : 2, snap = d->fresh;
    if (!d->on) return;
    sw = p2(v[P_SW1] * d->pe / 12), d->pe *= kdec(v[P_T1] * 2.2f);
    for (i = 0; i < n; i++) {
        const float *q = &v[P_S1 + i * O_N];
        hz[i] = osc_hz(s, i, d->note) * (q[O_FIXED] > 0 ? 1 : sw);
        osc_tick(&d->o[i], s, m, i, hz[i], 0, snap);
        env_tick(&d->o[i].env, q[O_ATT], q[O_DEC], 0, 1);
        if (i != n - 1 && !env_dead(&d->o[i].env)) live = 1;
    }
    osc_index(&d->o[n - 1], s, n == 3 && hz[1] > hz[0] ? hz[1] : hz[0], hz[n - 1], snap);
    d->na = snap ? 0 : d->ne * (kdec(v[P_NDEC]) - 1) / CTLN;
    ramp_to(&d->nl, v[P_NOISE], snap);
    if (snap || d->hn != v[P_NFREQ]) svf_set(&d->bf, d->hn = v[P_NFREQ], 1.5f);
    if (!live && d->ne < .0003f) d->on = 0;
    d->fresh = 0;
}
/* n trames dans b->x ; au bit pres comme drum2_run */
static inline void drum2_block(drum2_t *d, work_t *b, const float *const *ml, const float *const *lv, int n)
{
    const int c = d->engine == ENG_SNARE ? 2 : 1; svf_t f = d->bf; float ne = d->ne, nl = d->nl.v, bp, hp; int j;
    if (!d->on) { for (j = 0; j < n; j++) b->x[j] = dek(&d->dk, 0); return; }
    osc_block(&d->o[c], n, ml[c], lv[c], 0, 1, b->pm);
    osc_block(&d->o[0], n, ml[0], lv[0], b->pm, 0, b->x);
    if (c == 2) { osc_block(&d->o[1], n, ml[1], lv[1], b->pm, 0, b->o[1]); for (j = 0; j < n; j++) b->x[j] = .7f * (b->x[j] + b->o[1][j]); }
    for (j = 0; j < n; j++) {
        ne += d->na, svf_run(&f, nz(&d->rnd), &bp, &hp);
        b->x[j] = dek(&d->dk, (b->x[j] + bp * 1.6f * ne * (nl += d->nl.d)) * d->vel * .75f);
    }
    d->bf = f, d->ne = ne, d->nl.v = nl;
}
static inline float drum2_run(drum2_t *d, const mod_t *m)
{
    float x, p, bp, hp;
    int n = d->engine == ENG_SNARE ? 2 : 1;
    if (!d->on) return dek(&d->dk, 0);
    x = osc_run(&d->o[n], m, n, 0), p = osc_pm(&d->o[n], x * env_run(&d->o[n].env));
    x = osc_run(&d->o[0], m, 0, p) * env_run(&d->o[0].env) * d->o[0].x;
    if (n == 2) x = .7f * (x + osc_run(&d->o[1], m, 1, p) * env_run(&d->o[1].env) * d->o[1].x);
    d->ne += d->na;
    svf_run(&d->bf, nz(&d->rnd), &bp, &hp);
    return dek(&d->dk, (x + bp * 1.6f * d->ne * ramp_run(&d->nl)) * d->vel * .75f);
}
