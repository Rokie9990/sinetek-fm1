/* SPDX-License-Identifier: MPL-2.0 */
/* The voices and effects: plain C99, float, no allocation. Made for the FM-1, rendered as is on the computer. */
#pragma once
#include <stdint.h>
#if !defined SND_IN_APP || defined PLAT_HOST                      /* in the app, the platform has them */
#include <string.h>
#endif

#define SR 44100.0f
#define ISR (1.0f / SR)
#define I15 (1.0f / 32767.0f)
#define CTLN 32                          /* envelopes and coefficients move every CTLN samples */

/* ---- helpers ---- */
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
static inline float sat(float x)         /* a tanh, near enough: +-1 at +-3 */
{
    float q;
    x = clampf(x, -3.0f, 3.0f);
    q = x * x;
    return x * (27.0f + q) / (27.0f + 9.0f * q);
}
static inline float sin1(float p)        /* sin(2 pi p), p 0..1 */
{
    float x = p - 0.5f, a = x < 0 ? -x : x, y = -16.0f * x * (0.5f - a), b = y < 0 ? -y : y;
    return y * (0.775f + 0.225f * b);
}
static inline float nz(uint32_t *s)      /* white noise, +-1 */
{
    uint32_t x = *s;
    x ^= x << 13, x ^= x >> 17, x ^= x << 5;
    *s = x;
    return (float)(int32_t)x * 4.6566e-10f;
}
static inline float kdec(float ms) { return p2(-9.97f * (float)CTLN / (SR * 0.001f * (ms < 1 ? 1 : ms))); }   /* -60 dB in ms, a block */
static inline float mtof(float n) { return 440.0f * p2((n - 69.0f) / 12.0f); }

typedef struct { float a1, a2, a3, k, s1, s2; } svf_t;
static inline void svf_set(svf_t *f, float hz, float q)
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
/* a new hit starts where the last one was: the step fades in ~2 ms instead of clicking */
typedef struct { float last, off; } dek_t;
static inline void dek_hit(dek_t *d) { d->off = d->last; }
static inline float dek(dek_t *d, float x) { d->off *= 0.975f; return d->last = x + d->off; }

/* ---- KICK: sine with two pitch drops -> drive -> mid bell -> second drive -> low-pass, a clean sub beside it,
 * and a gate (len) that leaves the bass its place ---- */
typedef struct {
    const char *name;
    float tune, sw1, t1, sw2, t2;        /* semitones from the root; pitch drops: semitones, ms */
    float hold, dec, len;                /* body: ms at full, decay ms; gate ms */
    float click, d1, mf, mg, d2;         /* click; drive 1; the bell: Hz, gain; drive 2 */
    float asym, lp, sub, lvl;            /* even harmonics; low-pass Hz; clean sub; level */
} kickp_t;
typedef struct {
    const kickp_t *p;
    float ph, f, df, e1, e2, a, da, ck, hold, left, g, v, dc, dcx, root;
    svf_t bell, lpf, ckf;
    dek_t dk;
    uint32_t rnd, n, on;
} kick_t;
static void kick_hit(kick_t *k, const kickp_t *p, float root, float vel)
{
    dek_hit(&k->dk);
    k->p = p, k->root = root + p->tune, k->v = vel;
    k->ph = 0, k->e1 = k->e2 = 1, k->a = 1, k->ck = p->click;
    k->hold = p->hold * 0.001f * SR, k->left = p->len * 0.001f * SR, k->g = 1;
    k->n = 0, k->on = 1, k->f = 0;
    k->bell.s1 = k->bell.s2 = k->lpf.s1 = k->lpf.s2 = k->dc = k->dcx = 0;
    k->rnd = 0x1234567u;
    svf_set(&k->bell, p->mf, 1.1f);
    svf_set(&k->lpf, p->lp, 0.707f);
    svf_set(&k->ckf, 3400, 0.8f), k->ckf.s1 = k->ckf.s2 = 0;
}
static inline float kick_run(kick_t *k)
{
    const kickp_t *p = k->p;
    float x, y, bp, hp, s, c = 0;
    if (!k->on)
        return dek(&k->dk, 0);
    if (!(k->n++ % CTLN)) {
        float to = mtof(k->root) * p2((p->sw1 * k->e1 + p->sw2 * k->e2) / 12.0f) / SR;
        if (k->n == 1)
            k->f = to;
        k->df = (to - k->f) / CTLN;
        k->e1 *= kdec(p->t1 * 2.2f), k->e2 *= kdec(p->t2 * 2.2f);
        k->da = k->hold > 0 ? 0 : (k->a * kdec(p->dec) - k->a) / CTLN;
        k->hold -= CTLN;
    }
    k->f += k->df, k->a += k->da;
    k->ph += k->f;
    if (k->ph >= 1) k->ph -= 1;
    s = sin1(k->ph) * k->a;
    x = s;
    if (k->ck > 0.0005f) { c = nz(&k->rnd) * k->ck; x += c * 0.6f; k->ck *= 0.9915f; }
    svf_run(&k->ckf, c, &c, &hp);              /* the beater: a band at 3.4 kHz, ~12 ms, beside the body */
    y = sat(x * p->d1 + p->asym) - sat(p->asym);
    svf_run(&k->bell, y, &bp, &hp);
    y = sat((y + bp * p->mg) * p->d2);
    y = svf_run(&k->lpf, y, &bp, &hp) + s * p->sub + c * 1.5f;
    k->dc = y - k->dcx + 0.9975f * k->dc, k->dcx = y;      /* DC out (~18 Hz) */
    if ((k->left -= 1) < 0 && (k->g *= 0.9965f) < 0.0005f) k->on = 0;
    return dek(&k->dk, k->dc * k->g * k->v * p->lvl);
}

/* ---- HAT / RIDE: six squares at metal ratios, ring and noise, two filters, a fast and a slow decay ---- */
typedef struct {
    const char *name;
    float f, metal, ring, noise;         /* base Hz; levels */
    float hp, pk, pkg;                   /* high-pass Hz; a bright peak: Hz, gain */
    float att, d1, d2, mix;              /* attack ms; fast and slow decay ms; the slow one's share */
    float drive, lvl;
} hatp_t;
typedef struct {
    const hatp_t *p;
    float ph[6], in[6], da, e1, e2, k1, k2, at, v, cg, tn;
    svf_t h1, h2, pk;
    dek_t dk;
    uint32_t rnd, n, on, ch;
} hat_t;
static const float HAT_R[6] = {1.0f, 1.3420f, 1.2312f, 1.6532f, 1.9523f, 2.1523f};
static void hat_hit(hat_t *h, const hatp_t *p, float vel)
{
    int i;
    dek_hit(&h->dk);
    if (!h->rnd) h->rnd = 0x9E3779B9u;
    h->p = p, h->e1 = h->e2 = 1, h->at = 0, h->on = 1, h->ch = 0, h->cg = 1, h->n = 0;
    h->tn = 1.0f + 0.012f * nz(&h->rnd);                    /* no two hits quite the same */
    h->v = vel * (1.0f + 0.08f * nz(&h->rnd));
    h->k1 = kdec(p->d1), h->k2 = kdec(p->d2);
    for (i = 0; i < 6; i++) h->in[i] = p->f * HAT_R[i] * h->tn * ISR;
    h->da = 1000.0f * ISR / (p->att < 0.05f ? 0.05f : p->att);
    svf_set(&h->h1, p->hp, 0.8f), svf_set(&h->h2, p->hp, 0.6f), svf_set(&h->pk, p->pk, 2.2f);
}
static inline float hat_run(hat_t *h)
{
    const hatp_t *p = h->p;
    float m = 0, x, bp, hp, t, e;
    int i;
    if (!h->on)
        return dek(&h->dk, 0);
    for (i = 0; i < 6; i++) {
        h->ph[i] += h->in[i];
        if (h->ph[i] >= 1) h->ph[i] -= 1;
        m += h->ph[i] < 0.5f ? 1.0f : -1.0f;
    }
    x = m * 0.2f * p->metal + ((h->ph[0] < 0.5f) == (h->ph[5] < 0.5f) ? p->ring : -p->ring) * 0.5f + nz(&h->rnd) * p->noise;
    svf_run(&h->h1, x, &bp, &hp);
    svf_run(&h->h2, hp, &bp, &hp);
    svf_run(&h->pk, hp, &bp, &t);
    x = sat((hp + bp * p->pkg) * p->drive);
    if (!(h->n++ % CTLN)) {
        h->e1 *= h->k1, h->e2 *= h->k2;
        if (h->e1 + h->e2 * p->mix < 0.0008f) h->on = 0;
    }
    h->at = clampf(h->at + h->da, 0, 1);
    if (h->ch && (h->cg *= 0.992f) < 0.001f) h->on = 0;
    e = (h->e1 * (1 - p->mix) + h->e2 * p->mix) * h->at * h->cg;
    return dek(&h->dk, x * e * h->v * p->lvl * 1.4f);
}

/* ---- SNARE / CLAP: noise in a band (bursts for a clap), a body of two sines, drive ---- */
typedef struct {
    const char *name;
    float bursts, gap, body, f, sw;      /* bursts, ms between; body level, Hz, pitch drop */
    float bdec, noise, nf, nq, ndec;     /* body decay; noise level, band Hz, Q, decay */
    float hp, drive, lvl;
} snp_t;
typedef struct { const snp_t *p; float p1, p2, b, ne, t, v, pe; int left; svf_t bf, hf; dek_t dk; uint32_t rnd, n, on; } sn_t;
static void sn_hit(sn_t *s, const snp_t *p, float vel)
{
    dek_hit(&s->dk);
    if (!s->rnd) s->rnd = 0xBADC0DEu;
    s->p = p, s->p1 = s->p2 = 0, s->b = s->ne = s->pe = 1, s->t = 0, s->v = vel, s->left = (int)p->bursts, s->n = 0, s->on = 1;
    svf_set(&s->bf, p->nf, p->nq), svf_set(&s->hf, p->hp, 0.7f);
}
static inline float sn_run(sn_t *s)
{
    const snp_t *p = s->p;
    float n, bp, hp, x;
    if (!s->on)
        return dek(&s->dk, 0);
    if (!(s->n++ % CTLN)) {
        s->b *= kdec(p->bdec), s->pe *= kdec(40);
        s->ne *= kdec(s->left > 0 ? p->gap * 2.2f : p->ndec);
        if (s->ne < 0.0006f && s->b < 0.0006f && s->left <= 0) s->on = 0;
    }
    if (s->left > 0 && (s->t += 1) > p->gap * 0.001f * SR) s->t = 0, s->ne = 1, s->left--;
    x = p->f * (1 + p->sw * s->pe) * ISR, s->p1 += x, s->p2 += 1.62f * x;
    if (s->p1 >= 1) s->p1 -= 1;
    if (s->p2 >= 1) s->p2 -= 1;
    n = nz(&s->rnd);
    svf_run(&s->bf, n, &bp, &hp);
    x = (bp * 1.6f + hp * 0.25f) * p->noise * s->ne + (sin1(s->p1) + 0.5f * sin1(s->p2)) * p->body * s->b;
    x = sat(x * p->drive);
    svf_run(&s->hf, x, &bp, &hp);
    return dek(&s->dk, hp * s->v * p->lvl);
}

/* ---- PERC: a sine bent by another (skins, wood, metal, zaps), a slap of noise ---- */
typedef struct { const char *name; float f, sw, st, ratio, fm, fdec, dec, slap, drive, lvl; } percp_t;
typedef struct { const percp_t *p; float p1, p2, e, pe, fe, sl, v, tn; dek_t dk; uint32_t rnd, n, on; } perc_t;
static void perc_hit(perc_t *s, const percp_t *p, float vel, float semi)
{
    dek_hit(&s->dk);
    if (!s->rnd) s->rnd = 0x51ED270Bu;
    s->p = p, s->p1 = s->p2 = 0, s->e = s->pe = s->fe = 1, s->sl = p->slap, s->v = vel, s->n = 0, s->on = 1, s->tn = p2(semi / 12.0f);
}
static inline float perc_run(perc_t *s)
{
    const percp_t *p = s->p;
    float f, x, q;
    if (!s->on)
        return dek(&s->dk, 0);
    if (!(s->n++ % CTLN)) {
        s->e *= kdec(p->dec), s->pe *= kdec(p->st), s->fe *= kdec(p->fdec);
        if (s->e < 0.0006f) s->on = 0;
    }
    f = p->f * s->tn * (1 + p->sw * s->pe) * ISR;
    s->p2 += f * p->ratio;
    s->p2 -= (float)(int32_t)s->p2;
    s->p1 += f;
    if (s->p1 >= 1) s->p1 -= 1;
    q = s->p1 + sin1(s->p2) * p->fm * s->fe + 8.0f;
    q -= (float)(int32_t)q;
    x = sin1(q) * s->e;
    if (s->sl > 0.0005f) { x += nz(&s->rnd) * s->sl; s->sl *= 0.9945f; }
    return dek(&s->dk, sat(x * p->drive) * s->v * p->lvl);
}

/* ---- SYNTH: up to 7 oscillators (unison or a chord) and a sub, a driven 4-pole ladder run twice a sample, a drive
 * after it. Acid is the same voice with the accent circuit, short sweeps and real slides ---- */
typedef struct {
    const char *name;
    uint8_t wave, uni, nch;              /* 0 saw, 1 pulse, 2 triangle; oscillators; notes of the chord */
    int8_t ch[4];
    float det, pw, sub, noise;           /* spread in cents; pulse width; sub (an octave down); noise */
    float cut, res, env, fdec;           /* Hz; 0..1.1; octaves; ms */
    float att, dec, sus, rel;            /* ms, ms, 0..1, ms */
    float drive, hp, glide, acc;         /* after the filter; high-pass Hz; ms; accent 0..1 */
    float lfo, lfoc, lfop, pen, pdec;    /* LFO Hz -> cutoff (octaves), pitch (semitones); pitch envelope: semitones, ms */
    float lvl;
} synp_t;
typedef struct {
    const synp_t *p;
    float ph[7], inc[7], iinc[7], sp, sinc, note, to, e, fe, ac, cap, pe, lp, g, gt, s1, s2, s3, s4, fb, cmul, bend, ampa;
    svf_t hpf;
    uint32_t rnd, n;
    uint8_t gate, accd, stage;
} syn_t;
static void syn_on(syn_t *s, const synp_t *p, float note, int accent, int slide)
{
    if (!s->rnd) {
        int i;
        s->rnd = 0xC0FFEEu;
        for (i = 0; i < 7; i++) s->ph[i] = (float)((i * 37) % 100) * 0.01f;
    }
    s->p = p, s->to = note, s->gate = 1;
    if (slide && s->e > 0.01f)
        return;                          /* tied: the pitch glides, the envelopes go on */
    s->note = note, s->accd = (uint8_t)accent, s->fe = 1, s->pe = 1, s->stage = 0;
    if (accent) s->ac = 1;
    svf_set(&s->hpf, p->hp < 16 ? 16 : p->hp, 0.7f);
}
static inline float blep(float t, float dt, float idt)
{
    if (t < dt) { t *= idt; return t + t - t * t - 1; }
    if (t > 1 - dt) { t = (t - 1) * idt; return t * t + t + t + 1; }
    return 0;
}
static inline float syn_run(syn_t *s)
{
    const synp_t *p = s->p;
    float x = 0, bp, hp, r, y;
    int i, o, N;
    if (!p || (!s->gate && s->e < 0.0003f)) { s->e = 0; return 0; }
    N = p->uni;
    if (!(s->n++ % CTLN)) {
        float l, c, fc, ea;
        s->lp += p->lfo * CTLN / SR;
        if (s->lp >= 1) s->lp -= 1;
        l = sin1(s->lp);
        s->note += (s->to - s->note) * (p->glide > 1 ? 1 - p2(-4.3f * CTLN / (SR * 0.001f * p->glide)) : 1);
        for (i = 0; i < N; i++) {
            float sp = N > p->nch ? ((float)i / (float)(N - 1) - 0.5f) * 2 * p->det * 0.01f : (float)(i & 1) * p->det * 0.01f;
            s->inc[i] = mtof(s->note + s->bend + p->ch[i % p->nch] + sp + l * p->lfop + p->pen * s->pe) * ISR;
            s->iinc[i] = 1 / s->inc[i];
        }
        s->sinc = mtof(s->note + s->bend - 12) / SR;
        s->pe *= kdec(p->pdec);
        s->fe *= kdec(s->accd ? p->fdec * 0.7f : p->fdec);
        s->ac *= kdec(160);
        s->cap += (s->ac - s->cap) * (s->ac > s->cap ? 0.03f : 0.006f);   /* accents in a row open it further */
        c = p->env * s->fe * (s->accd ? 1 + 0.5f * p->acc : 1) + p->acc * s->cap * 1.6f + l * p->lfoc;
        fc = clampf(p->cut * (s->cmul > 0 ? s->cmul : 1) * p2(c), 25, 11000);
        s->gt = 1 - p2(-9.0647f * fc / (2 * SR));                         /* 1 - exp(-2 pi fc / 2 SR) */
        if (s->g == 0) s->g = s->gt;
        ea = s->e;
        if (!s->gate) ea *= kdec(p->rel);
        else if (!s->stage) { ea += 1000.0f * CTLN / (SR * (p->att < 0.8f ? 0.8f : p->att)); if (ea >= 1) ea = 1, s->stage = 1; }
        else ea = p->sus + (ea - p->sus) * kdec(p->dec);
        s->ampa = (ea - s->e) / CTLN;
    }
    s->e += s->ampa;
    s->g += (s->gt - s->g) * 0.06f;
    for (i = 0; i < N; i++) {
        float t = s->ph[i] += s->inc[i], a;
        if (t >= 1) t = s->ph[i] -= 1;
        if (p->wave == 2) { a = t - 0.5f; x += 4 * (a < 0 ? -a : a) - 1; continue; }
        a = 2 * t - 1 - blep(t, s->inc[i], s->iinc[i]);
        if (p->wave == 1) {
            float u = t + p->pw;
            if (u >= 1) u -= 1;
            a -= 2 * u - 1 - blep(u, s->inc[i], s->iinc[i]);
        }
        x += a;
    }
    s->sp += s->sinc;
    if (s->sp >= 1) s->sp -= 1;
    x = x * (N < 2 ? 1.0f : N < 4 ? 0.6f : 0.42f) + sin1(s->sp) * p->sub + nz(&s->rnd) * p->noise;
    r = 4.2f * clampf(p->res, 0, 1.1f);
    x *= 0.6f * (1 + 0.35f * r);
    for (o = 0; o < 2; o++) {            /* the feedback loses some lows, so high resonance keeps the bass */
        s->fb += 0.011f * (s->s4 - s->fb);
        y = sat(x - r * (s->s4 - s->fb * 0.6f));
        s->s1 += s->g * (y - s->s1);
        s->s2 += s->g * (s->s1 - s->s2);
        s->s3 += s->g * (s->s2 - s->s3);
        s->s4 += s->g * (s->s3 - s->s4);
    }
    y = s->s4 * 1.4f * s->e * (1 + 0.6f * p->acc * s->ac);
    if (p->drive > 0) y = sat(y * (1 + 9 * p->drive)) * (1 - 0.35f * p->drive);
    svf_run(&s->hpf, y, &bp, &hp);
    return hp * p->lvl;
}

/* ---- part effects ---- */
enum { D_DRIVE, D_DISTO, D_FUZZ, D_FOLD };
/* FX page 1: the distortion (type, amount 0..1), then CRUSH (0..1). The level is held as the amount goes up */
typedef struct { float dc, dcx, lp, hold, cnt, cr, q, iq; } dist_t;
static inline float dist_run(dist_t *d, float x, int type, float amt, float crush)
{
    if (amt > 0) {
        float g = 1 + amt * amt * 40, y = x * g;
        switch (type) {
        case D_DRIVE: y = sat(y); break;
        case D_DISTO: y = clampf(y * 1.5f + 0.1f, -0.8f, 1.0f) - 0.1f; break;        /* hard, lopsided */
        case D_FUZZ: y = sat(8 * sat(y * 2 + 0.25f) - 1.6f); break;                  /* nearly a square */
        default: y = y * 0.5f + 0.25f; y -= (float)(int32_t)(y + 64) - 64; y = 1 - 4 * (y < 0.5f ? 0.5f - y : y - 0.5f);
        }
        d->dc = y - d->dcx + 0.9975f * d->dc, d->dcx = y, y = d->dc;                  /* lopsided shapes: DC out */
        d->lp += (0.75f - 0.35f * amt) * (y - d->lp);                                 /* takes the fizz off */
        x = x + (d->lp * (0.75f - 0.3f * amt) - x) * clampf(amt * 4, 0, 1);
    }
    if (crush > 0) {
        if (crush != d->cr) d->cr = crush, d->q = p2(11 - 8 * crush), d->iq = 1 / d->q;
        if ((d->cnt += 1) >= 1 + crush * crush * 14) {
            d->cnt = 0;
            d->hold = ((float)(int32_t)(x * d->q + 4096.5f) - 4096) * d->iq;
        }
        x = d->hold;
    }
    return x;
}
#define DLY_MAX 12000                    /* 22 kHz, 16 bit: 24 KB, 544 ms */
typedef struct { int16_t b[DLY_MAX]; uint32_t w, odd; float in, o0, o1, lp, hp; } dly_t;
static inline float dly_run(dly_t *d, float x, float t, float fb)      /* t: samples at 22 kHz */
{
    float out;
    if (!(d->odd ^= 1)) {
        uint32_t k = d->w + DLY_MAX - (uint32_t)clampf(t, 1, DLY_MAX - 1);
        float y = (float)d->b[k >= DLY_MAX ? k - DLY_MAX : k] * I15, z;
        d->lp += 0.45f * (y - d->lp), d->hp += 0.05f * (d->lp - d->hp);    /* each repeat darker and thinner */
        z = sat((d->in + x) * 0.5f + (d->lp - d->hp) * fb);
        d->b[d->w] = (int16_t)(z * 32767.0f);
        if (++d->w >= DLY_MAX) d->w = 0;
        d->o0 = d->o1, d->o1 = d->lp - d->hp;
        out = d->o0;
    } else
        out = 0.5f * (d->o0 + d->o1);
    d->in = x;
    return out;
}
#define CHO_MAX 1024                     /* 2 KB: a short TIME flanges, a long one choruses */
typedef struct { int16_t b[CHO_MAX]; uint32_t w, n; float ph, fb, t[2], dt[2]; } cho_t;
static inline void cho_run(cho_t *c, float x, float ms, float depth, float fb, float *l, float *r)
{
    float o[2];
    int i;
    if (!(c->n++ % CTLN)) {              /* the sweep moves in straight lines, CTLN samples each */
        c->ph += (ms < 5 ? 0.18f : 0.7f) * CTLN * ISR;
        if (c->ph >= 1) c->ph -= 1;
        for (i = 0; i < 2; i++) {
            float q = c->ph + 0.25f * (float)i, t;
            if (q >= 1) q -= 1;
            t = clampf(ms * 0.001f * SR * (1 + (ms < 5 ? 0.85f : 0.2f) * sin1(q)), 1, CHO_MAX - 3);
            if (c->n == 1) c->t[i] = t;
            c->dt[i] = (t - c->t[i]) / CTLN;
        }
    }
    c->b[c->w] = (int16_t)(sat(x + c->fb * fb) * 32767.0f);
    for (i = 0; i < 2; i++) {
        float t = c->t[i] += c->dt[i], a, b;
        uint32_t k = (uint32_t)t;
        a = c->b[(c->w - k) & (CHO_MAX - 1)], b = c->b[(c->w - k - 1) & (CHO_MAX - 1)];
        o[i] = (a + (b - a) * (t - (float)k)) * I15;
    }
    c->w = (c->w + 1) & (CHO_MAX - 1);
    c->fb = o[0];
    *l = 0.8f * (x + depth * o[0]), *r = 0.8f * (x + depth * o[1]);
}

/* ---- master: a small dark reverb, the "tubes", a limiter ---- */
typedef struct { int16_t c[4][1800], a[2][600]; uint32_t i[4], j[2]; float lp[4], pre; } rev_t;
static inline void rev_run(rev_t *r, float x, float *l, float *rr)
{
    static const uint32_t N[4] = {1117, 1277, 1453, 1699}, M[2] = {241, 557};
    float y[4], s = 0, z;
    int k;
    r->pre += 0.4f * (x - r->pre);
    z = r->pre * 0.5f;
    for (k = 0; k < 2; k++) {
        float d = r->a[k][r->j[k]] * I15, v = clampf(z - 0.6f * d, -1, 1);
        r->a[k][r->j[k]] = (int16_t)(v * 32767.0f);
        if (++r->j[k] >= M[k]) r->j[k] = 0;
        z = d + 0.6f * v;
    }
    for (k = 0; k < 4; k++) {
        r->lp[k] += 0.35f * (r->c[k][r->i[k]] * I15 - r->lp[k]);
        s += y[k] = r->lp[k];
    }
    for (k = 0; k < 4; k++) {
        r->c[k][r->i[k]] = (int16_t)(clampf(z + 0.86f * (y[k] - 0.5f * s), -1, 1) * 32767.0f);
        if (++r->i[k] >= N[k]) r->i[k] = 0;
    }
    *l = y[0] + y[2], *rr = y[1] + y[3];
}
typedef struct { float g; } lim_t;
static inline void tubes(lim_t *m, float *l, float *r, float tube)
{
    float a = sat(*l * tube + 0.06f) - 0.06f, b = sat(*r * tube + 0.06f) - 0.06f, p;   /* a little even, as a valve */
    p = __builtin_fabsf(a) > __builtin_fabsf(b) ? __builtin_fabsf(a) : __builtin_fabsf(b);
    if (m->g == 0) m->g = 1;
    if (p * m->g > 0.93f) m->g = 0.93f / p; else m->g += (1 - m->g) * 0.00012f;
    *l = a * m->g, *r = b * m->g;
}
