/* SPDX-License-Identifier: MPL-2.0 */
/* L'echo : trois pas de retard, a gauche puis a droite, de plus en plus sourd. Il tourne une trame sur deux ; muet, il ne coute rien. */
#pragma once
#include "dsp.h"
enum { ECHO_MAX = 8192 };
typedef struct {
    int16_t b[2][ECHO_MAX];
    int w, len, n, quiet;                /* quiet : depuis combien de tours il n'y a plus rien d'audible dedans */
    float in, lp[2], a[2], d[2];
    uint8_t odd;
} echo_t;
static inline int echo_len(int bpm)      /* une croche pointee ; une croche, puis une double, si le tempo est trop lent */
{
    int k = 3, n;
    do n = 330750 * k / bpm; while (n >= ECHO_MAX && --k);
    return n >= ECHO_MAX ? ECHO_MAX - 1 : n;
}
static inline void echo_init(echo_t *e)
{
    volatile uint8_t *p = (volatile uint8_t *)e; uint32_t i;
    for (i = 0; i < sizeof *e; i++) p[i] = 0;
    e->quiet = ECHO_MAX;
}
static inline void echo_run(echo_t *e, const float *s, float *l, float *r, int n, int len)
{
    int i, any = 0;
    for (i = 0; i < n; i++) if (s[i] != 0) any = 1;
    if (!any && e->quiet >= ECHO_MAX) { e->len = len, e->in = e->lp[0] = e->lp[1] = e->a[0] = e->a[1] = e->d[0] = e->d[1] = 0; return; }
    if (!e->len) e->len = len;
    for (i = 0; i < n; i++) {
        e->in += s[i];
        if ((e->odd ^= 1) == 0) {
            const int at = (e->w - e->len) & (ECHO_MAX - 1); int x, y;
            if (!(++e->n & 3)) e->len += e->len < len ? 1 : e->len > len ? -1 : 0;       /* le tempo change : il glisse, comme une bande */
            e->lp[0] += .5f * ((float)e->b[0][at] / 8192 - e->lp[0]), e->lp[1] += .5f * ((float)e->b[1][at] / 8192 - e->lp[1]);
            x = (int)(clampf(.5f * e->in + .5f * e->lp[1], -3.9f, 3.9f) * 8192), y = (int)(clampf(.8f * e->lp[0], -3.9f, 3.9f) * 8192);
            e->b[0][e->w] = (int16_t)x, e->b[1][e->w] = (int16_t)y, e->w = (e->w + 1) & (ECHO_MAX - 1), e->in = 0;
            if (x > 2 || x < -2 || y > 2 || y < -2) e->quiet = 0; else if (e->quiet < ECHO_MAX) e->quiet++;
            e->d[0] = .5f * (e->lp[0] - e->a[0]), e->d[1] = .5f * (e->lp[1] - e->a[1]);
        }
        e->a[0] += e->d[0], e->a[1] += e->d[1];
        l[i] += e->a[0], r[i] += e->a[1];
    }
}
