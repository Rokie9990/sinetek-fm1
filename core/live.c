/* SPDX-License-Identifier: MPL-2.0 */
#include "live.h"
#define PAS16 8000                       /* +-4 tient dans 16 bits */
void fx_init(fx_t *f, uint32_t seed)
{
    int i;
    for (i = 0; i < 2; i++) f->f[i].s1 = f->f[i].s2 = f->off[i] = f->last[i] = 0;
    f->rn.s1 = f->rn.s2 = 0, svf_set(&f->rn, 400, 1), svf_set(&f->f[0], 18000, 1), f->f[1] = f->f[0];
    f->dj = f->x = f->wet = f->hz = 0, f->st = f->cap = f->len = f->at = f->jump = f->haut = 0;
    f->rg = f->rs = f->ph = f->inc = f->imp = f->hole = 0, f->hs = 1, f->seed = seed ? seed : 1;
}
void fx_stutter(fx_t *f, int n)
{
    if (!n) { if (f->st == 3) f->jump = 1; f->st = 0; return; }
    if (f->st == 3 || (f->st == 2 && f->cap >= n)) {
        if (n <= f->cap) { if (f->st == 2 || f->at >= n) f->at = 0, f->jump = 1; f->st = 3; }    /* plus court : dans la meme tranche */
        else f->st = 1, f->jump = 1;                                                             /* plus long : une autre */
    } else if (!f->st) f->st = 1;
    f->len = n;
}
void fx_capture(fx_t *f) { if (f->st == 1) f->st = 2, f->cap = f->at = 0; }
void fx_tick(fx_t *f, float rise, int hole)
{
    float x = f->dj, to, hz; int haut = x > 0;
    if (rise >= 0 && x >= 0 && x < .5f * rise) x = .5f * rise, haut = 1;                         /* la montee vide les graves */
    if (x < 0) x = -x;
    if (haut != f->haut) { if (f->wet > 0) x = 0; else f->haut = haut, f->x = 0; }               /* on ne change de cote qu'une fois le filtre sorti */
    f->x += .05f * (x - f->x);
    to = f->x < .01f ? 0 : clampf((f->x - .01f) * 25, 0, 1);
    f->wet += .08f * (to - f->wet);
    if (to <= 0 && f->wet < .01f) f->wet = 0, f->f[0].s1 = f->f[0].s2 = f->f[1].s1 = f->f[1].s2 = 0;
    hz = f->haut ? 20 * p2(8.6f * f->x) : 18000 * p2(-8.2f * f->x);
    if (hz != f->hz) svf_set(&f->f[0], f->hz = hz, 1.1f), f->f[1].a1 = f->f[0].a1, f->f[1].a2 = f->f[0].a2, f->f[1].a3 = f->f[0].a3, f->f[1].k = f->f[0].k;
    f->hole = hole ? 0 : 1;
    f->rg = rise >= 0 ? .03f + .22f * rise * rise : 0;
    if (rise >= 0) svf_set(&f->rn, 400 * p2(4.5f * rise), 1.2f), f->inc = 110 * p2(3.5f * rise) / SR;
    else {
        if (f->imp > 0) svf_set(&f->rn, 700 + 6000 * f->imp, .8f);
        if (f->rs < 1e-5f) f->rs = 0;
        if (f->imp < 1e-4f) f->imp = 0;
    }
}
void fx_run(fx_t *f, float *l, float *r, int n)
{
    int i, c;
    for (i = 0; i < n; i++) {
        float x[2], bp, hp, y; int st = f->st;
        x[0] = l[i], x[1] = r[i];
        if (st == 2) {
            for (c = 0; c < 2; c++) f->b[c][f->cap] = (int16_t)(clampf(x[c], -4, 4) * PAS16);
            if (++f->cap >= f->len) f->st = 3, f->at = 0;
        } else if (st == 3) {
            if (!f->at) f->jump = 1;
            x[0] = f->b[0][f->at] * (1.0f / PAS16), x[1] = f->b[1][f->at] * (1.0f / PAS16);
            if (++f->at >= f->len) f->at = 0;
        }
        for (c = 0; c < 2; c++) {
            if (f->jump) f->off[c] = f->last[c] - x[c];
            x[c] += f->off[c], f->last[c] = x[c];
            f->off[c] = f->off[c] > 1e-7f || f->off[c] < -1e-7f ? f->off[c] * .975f : 0;
            if (f->wet > 0) y = svf_run(&f->f[c], x[c], &bp, &hp), x[c] += f->wet * ((f->haut ? hp : y) - x[c]);
        }
        f->jump = 0;
        if (f->rs > 0 || f->rg > 0 || f->imp > 0) {
            f->rs += .005f * (f->rg - f->rs), f->imp *= .99985f;
            if ((f->ph += f->inc) >= 1) f->ph -= 1;
            svf_run(&f->rn, nz(&f->seed), &bp, &hp), y = bp * (f->rs + .3f * f->imp) + .35f * f->rs * sin1(f->ph);
            x[0] += y, x[1] += y;
        }
        if (f->hs != f->hole) { f->hs += (f->hole > f->hs ? .1f : .02f) * (f->hole - f->hs); if (f->hs > .99999f) f->hs = 1; }
        l[i] = x[0] * f->hs, r[i] = x[1] * f->hs;
    }
}