/* SPDX-License-Identifier: MPL-2.0 */
/* La reverb sombre : quatre retards qui se melangent, une trame sur quatre, environ deux secondes. Muette, elle ne coute rien. */
#pragma once
#include "dsp.h"
enum { REV_L = 1024, REV_B = 1021 + 907 + 773 + 641, REV_D = 113 + 71 };              /* les retards se suivent, sans place perdue */
typedef struct {
    int16_t b[REV_B], d[REV_D];
    float in, lo, hi, z[4], a[2], s[2], to[2];
    int w[4], e[2], quiet; uint8_t n;
} reverb_t;
static inline void reverb_init(reverb_t *r)
{
    volatile uint8_t *p = (volatile uint8_t *)r; uint32_t i;
    for (i = 0; i < sizeof *r; i++) p[i] = 0;
    r->quiet = REV_L;
}
static inline int16_t rev_i(float x) { return (int16_t)(clampf(x, -3.9f, 3.9f) * 8192); }
/* duck : combien le kick la creuse, trame par trame */
APART void reverb_run(reverb_t *r, const float *s, const float *duck, float *l, float *q, int n)
{
    static const int LEN[4] = {1021, 907, 773, 641}, AT[4] = {0, 1021, 1928, 2701}, DIF[2] = {113, 71}, DAT[2] = {0, 113}; int i, k, any = 0;
    for (i = 0; i < n; i++) if (s[i] != 0) any = 1;
    if (!any && r->quiet >= REV_L) { r->in = r->lo = r->hi = r->a[0] = r->a[1] = r->s[0] = r->s[1] = r->to[0] = r->to[1] = 0; for (k = 0; k < 4; k++) r->z[k] = 0; return; }
    for (i = 0; i < n; i++) {
        r->in += s[i];
        if (!(++r->n & 3)) {
            float x = .25f * r->in, m = 0; int loud = 0;
            r->in = 0, r->hi += .5f * (x - r->hi), r->lo += .07f * (r->hi - r->lo), x = r->hi - r->lo;          /* ni sifflantes, ni grave du kick */
            for (k = 0; k < 2; k++) { int16_t *d = &r->d[DAT[k] + r->e[k]]; const float o = (float)*d / 8192, v = x + .6f * o; *d = rev_i(v), x = o - .6f * v; if (++r->e[k] == DIF[k]) r->e[k] = 0; }
            for (k = 0; k < 4; k++) r->z[k] += .72f * ((float)r->b[AT[k] + r->w[k]] / 8192 - r->z[k]), m += r->z[k];
            for (k = 0; k < 4; k++) { const int16_t v = rev_i(x + .87f * (.5f * m - r->z[k])); r->b[AT[k] + r->w[k]] = v; if (++r->w[k] == LEN[k]) r->w[k] = 0; if (v > 2 || v < -2) loud = 1; }
            if (loud) r->quiet = 0; else if (r->quiet < REV_L) r->quiet++;
            r->a[0] = r->to[0], r->a[1] = r->to[1], r->to[0] = r->z[0] - r->z[2], r->to[1] = r->z[1] - r->z[3];
            for (k = 0; k < 2; k++) r->s[k] = .25f * (r->to[k] - r->a[k]);
        }
        r->a[0] += r->s[0], r->a[1] += r->s[1];
        {   const float g = 2.6f * (1 - .55f * duck[i]); l[i] += g * r->a[0], q[i] += g * r->a[1]; }
    }
}
