/* SPDX-License-Identifier: MPL-2.0 */
/* KICK : S1 le CORPS, S2 le MOD qui tord sa phase, S3 le SUB. Le SUB sort a part : aucune distorsion ne le touche. */
#pragma once
#include "osc.h"

typedef struct {
    osc_t o[3];
    float f1, f2;                        /* les frequences du CORPS et du MOD, en cycles par trame */
    float root, vel, e1, e2, hold, left, gate, ck, dc, dcx;
    ramp_t g1, g2, n1, n2, b1, b2;         /* gains, leur compensation, cloches */
    svf_t q1, q2, lp, cf;
    float h1, h2, hl;                    /* ce que les filtres ont, pour ne les regler que s'ils changent */
    dek_t dk, ds;
    uint32_t rnd;
    uint8_t on, fresh;
} kick3_t;

static inline int kick3_active(const kick3_t *k) { return k->on; }
static inline void kick3_hit(kick3_t *k, float root, float vel)
{
    int i;
    dek_hit(&k->dk), dek_hit(&k->ds);
    for (i = 0; i < 3; i++) osc_reset(&k->o[i]), env_on(&k->o[i].env);
    k->root = root, k->vel = vel, k->e1 = k->e2 = 1, k->gate = 1, k->ck = 1;
    k->q1.s1 = k->q1.s2 = k->q2.s1 = k->q2.s2 = k->lp.s1 = k->lp.s2 = k->cf.s1 = k->cf.s2 = k->dc = k->dcx = 0;
    k->hold = k->left = -1;
    k->rnd = 0x1234567u;                 /* le meme clic a chaque coup */
    k->on = k->fresh = 1;
}
static inline float drive_gain(float a) { return 1 + 23 * a * a; }
static inline void kick3_tick(kick3_t *k, const sound_t *s, const mod_t *m)
{
    const float *v = s->v, *b = &v[P_S1], *q = b + O_N, *u = q + O_N;
    float sw, h1, h2, d1 = v[P_D1] + .6f * v[P_PLIE] * (1 - v[P_D1]);
    int snap = k->fresh;
    if (!k->on) return;
    if (snap) {
        k->hold = v[P_HOLD] * .001f * SR, k->left = v[P_GATE] * .001f * SR, k->ck = v[P_CLICK];
        svf_set(&k->cf, 3400, .8f);
    }
    sw = p2((v[P_SW1] * k->e1 + v[P_SW2] * k->e2) / 12);
    k->e1 *= kdec(v[P_T1] * 2.2f), k->e2 *= kdec(v[P_T2] * 2.2f);
    h1 = osc_hz(s, 0, k->root) * (b[O_FIXED] > 0 ? 1 : sw);
    h2 = osc_hz(s, 1, k->root) * (v[P_FOLLOW] > 0 && q[O_FIXED] == 0 ? sw : 1);
    osc_tick(&k->o[0], s, m, 0, h1, 0, snap);
    osc_tick(&k->o[1], s, m, 1, h2, 0, snap);
    osc_tick(&k->o[2], s, m, 2, osc_hz(s, 2, k->root) * (u[O_FIXED] > 0 ? 1 : sw), 1, snap);
    osc_index(&k->o[1], s, h1, h2, snap);
    k->hold -= CTLN;
    env_tick(&k->o[0].env, b[O_ATT], k->hold > 0 ? 1e6f : b[O_DEC], 0, 1);
    env_tick(&k->o[1].env, q[O_ATT], q[O_DEC], 0, 1);
    env_tick(&k->o[2].env, u[O_ATT], k->hold > 0 ? 1e6f : u[O_DEC], 0, 1);
    sw = drive_gain(d1), ramp_to(&k->g1, sw, snap), ramp_to(&k->n1, 1 / sat(sw), snap);
    sw = drive_gain(v[P_D2]), ramp_to(&k->g2, sw, snap), ramp_to(&k->n2, 1 / sat(sw), snap);
    if (snap || k->h1 != v[P_EQ1F]) svf_set(&k->q1, k->h1 = v[P_EQ1F], 1.1f);
    if (snap || k->h2 != v[P_EQ2F]) svf_set(&k->q2, k->h2 = v[P_EQ2F], 1.1f);
    if (snap || k->hl != v[P_LP]) svf_set(&k->lp, k->hl = v[P_LP], .707f);
    ramp_to(&k->b1, (p2(v[P_EQ1G] / 6.0206f) - 1) * k->q1.k, snap);
    ramp_to(&k->b2, (p2(v[P_EQ2G] / 6.0206f) - 1) * k->q2.k, snap);
    if ((k->left < 0 && k->gate < .0003f) || (env_dead(&k->o[0].env) && env_dead(&k->o[2].env))) k->on = 0, dek_hit(&k->dk), dek_hit(&k->ds);        /* le reste fond */
    k->fresh = 0;
}
/* n trames dans b->x, et le SUB dans b->sub ; au bit pres comme kick3_run */
static inline void kick3_block(kick3_t *k, work_t *b, const float *const *ml, const float *const *lv, int n)
{
    svf_t q1 = k->q1, q2 = k->q2, lp = k->lp; float g1 = k->g1.v, g2 = k->g2.v, n1 = k->n1.v, n2 = k->n2.v, b1 = k->b1.v, b2 = k->b2.v, ck = k->ck, dc = k->dc, dcx = k->dcx, left = k->left, gate = k->gate, bp, hp; int j;
    if (!k->on) { for (j = 0; j < n; j++) b->sub[j] = dek(&k->ds, 0), b->x[j] = dek(&k->dk, 0); return; }
    osc_block(&k->o[1], n, ml[1], lv[1], 0, 1, b->o[1]);
    osc_block(&k->o[0], n, ml[0], lv[0], b->o[1], 0, b->x);
    osc_block(&k->o[2], n, ml[2], lv[2], 0, 0, b->sub);
    for (j = 0; j < n; j++) {
        float y = b->x[j], c = 0, amp;
        if (ck > .0005f) { c = nz(&k->rnd) * ck; y += c * .6f; ck *= .9915f; svf_run(&k->cf, c, &c, &hp); }
        y = sat(y * (g1 += k->g1.d)) * (n1 += k->n1.d);
        svf_run(&q1, y, &bp, &hp), y += bp * (b1 += k->b1.d);
        svf_run(&q2, y, &bp, &hp), y += bp * (b2 += k->b2.d);
        y = sat(y * (g2 += k->g2.d)) * (n2 += k->n2.d);
        y = svf_run(&lp, y, &bp, &hp) + c * 1.2f;
        dc = y - dcx + .9975f * dc, dcx = y;
        if ((left -= 1) < 0) gate *= .994f;
        amp = gate * k->vel;
        b->sub[j] = dek(&k->ds, b->sub[j] * amp * .8f), b->x[j] = dek(&k->dk, dc * amp * .7f);
    }
    k->f1 = k->o[0].inc.v, k->f2 = k->o[1].inc.v;
    k->q1 = q1, k->q2 = q2, k->lp = lp, k->g1.v = g1, k->g2.v = g2, k->n1.v = n1, k->n2.v = n2, k->b1.v = b1, k->b2.v = b2, k->ck = ck, k->dc = dc, k->dcx = dcx, k->left = left, k->gate = gate;
}
/* rend le CORPS ; *sub recoit le SUB */
static inline float kick3_run(kick3_t *k, const mod_t *m, float *sub)
{
    float s, e, y, c = 0, bp, hp, amp;
    if (!k->on) { *sub = dek(&k->ds, 0); return dek(&k->dk, 0); }
    s = osc_run(&k->o[1], m, 1, 0), e = env_run(&k->o[1].env);
    k->f2 = k->o[1].inc.v;
    s = osc_run(&k->o[0], m, 0, osc_pm(&k->o[1], s * e));
    k->f1 = k->o[0].inc.v;
    y = s * env_run(&k->o[0].env) * k->o[0].x;
    if (k->ck > .0005f) { c = nz(&k->rnd) * k->ck; y += c * .6f; k->ck *= .9915f; svf_run(&k->cf, c, &c, &hp); }
    y = sat(y * ramp_run(&k->g1)) * ramp_run(&k->n1);
    svf_run(&k->q1, y, &bp, &hp), y += bp * ramp_run(&k->b1);
    svf_run(&k->q2, y, &bp, &hp), y += bp * ramp_run(&k->b2);
    y = sat(y * ramp_run(&k->g2)) * ramp_run(&k->n2);
    y = svf_run(&k->lp, y, &bp, &hp) + c * 1.2f;
    k->dc = y - k->dcx + .9975f * k->dc, k->dcx = y;
    if ((k->left -= 1) < 0) k->gate *= .994f;
    amp = k->gate * k->vel;
    s = osc_run(&k->o[2], m, 2, 0);
    *sub = dek(&k->ds, s * env_run(&k->o[2].env) * k->o[2].x * amp * .8f);
    return dek(&k->dk, k->dc * amp * .7f);
}
