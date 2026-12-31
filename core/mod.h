/* SPDX-License-Identifier: MPL-2.0 */
/* Les modulations d'une piste : deux LFO, une enveloppe, velocite, hasard, suiveur du kick, six connexions.
 * Un LFO module la hauteur et le niveau d'un sinus a chaque trame, jusqu'a 200 Hz. Ailleurs il est plafonne a 30 Hz. */
#pragma once
#include "params.h"

typedef struct { float ph, inc, cph, cinc, rnd, nrnd, crnd, sm; } lfo_t;         /* cph : la phase plafonnee ; nrnd : le prochain hasard */
typedef struct {
    float out[DST_N];                    /* ce que lisent les moteurs */
    uint32_t has;                        /* bit d : la destination d est reliee */
    float sl[DST_N];                     /* la pente de out */
    ramp_t slow[DST_N];                  /* destinations rapides : la part des sources lentes */
    lfo_t l[2];
    uint8_t act[12], nact, nfast, fd[6], fl[6];          /* destinations actives ; connexions rapides : destination et LFO */
    float fa[6], mul[4];                 /* rapides : quantite ; mul : rapport de hauteur de chaque sinus */
    uint8_t lused;
    uint32_t fmask;                      /* bit d : un LFO rapide agit sur d */
    int age;                             /* trames depuis le dernier mod_tick, qui peut venir en avance */
    env_t env;
    float vel, rnd;
    uint32_t seed;
} mod_t;

static inline float lfo_wave(int w, float p, float r)
{
    switch (w) {
    case 0: return sin1(p);
    case 1: return p < .25f ? 4 * p : p < .75f ? 2 - 4 * p : 4 * p - 4;
    case 2: return 1 - 2 * p;
    case 3: return p < .5f ? 1.0f : -1.0f;
    default: return r;
    }
}
static inline void mod_init(mod_t *m, uint32_t seed)
{
    int i;
    for (i = 0; i < DST_N; i++) m->out[i] = m->sl[i] = m->slow[i].v = m->slow[i].d = 0;
    for (i = 0; i < 2; i++) m->l[i].ph = m->l[i].cph = m->l[i].inc = m->l[i].cinc = m->l[i].rnd = m->l[i].nrnd = m->l[i].crnd = m->l[i].sm = 0;
    for (i = 0; i < 4; i++) m->mul[i] = 1;
    m->has = m->fmask = 0, m->nact = m->nfast = m->lused = 0, m->age = 0;
    m->env.e = m->env.a = 0, m->env.gate = m->env.stage = 0;
    m->vel = m->rnd = 0;
    m->seed = seed * 2654435761u ^ 0x9E3779B9u;
    if (!m->seed) m->seed = 1;
    for (i = 0; i < 4; i++) nz(&m->seed);
    for (i = 0; i < 2; i++) m->l[i].nrnd = nz(&m->seed);
}
static inline void mod_restart(mod_t *m) { int i; for (i = 0; i < 2; i++) m->l[i].ph = m->l[i].cph = 0; }       /* les LFO repartent avec la mesure */
static inline void mod_note(mod_t *m, float vel)
{
    m->vel = vel, m->rnd = nz(&m->seed);
    env_on(&m->env);
}
APART void mod_tick(mod_t *m, const sound_t *s, float bpm, float kick)
{
    static const float BARS[11] = {0, 16, 8, 4, 2, 1, .5f, .25f, .125f, .0625f, .03125f};
    float amt[2], src[SRC_N], to[DST_N];
    uint32_t has = 0, fast = 0, old = m->has, w;
    int i;
    for (i = 0; i < 2; i++) {
        const float *v = &s->v[i ? P_L2RATE : P_L1RATE];
        lfo_t *l = &m->l[i];
        float hz = v[1] > 0 ? bpm / 240 / BARS[(int)v[1]] : v[0];
        hz = clampf(hz * p2(4 * m->out[DST_L1RATE + i]), .01f, 200);
        /* les phases avancent du temps vraiment passe */
        if ((l->ph += l->inc * (float)m->age) >= 1) l->ph -= 1, l->rnd = l->nrnd, l->nrnd = nz(&m->seed);
        if (l->inc == l->cinc) l->cph = l->ph, l->crnd = l->rnd;
        else if ((l->cph += l->cinc * (float)m->age) >= 1) l->cph -= 1, l->crnd = nz(&m->seed);
        l->inc = hz / SR, l->cinc = (hz > 30 ? 30 : hz) / SR;
        amt[i] = s->v[P_BOUGE] * clampf(1 + m->out[DST_L1AMT + i], 0, 2);
        src[SRC_LFO1 + i] = lfo_wave((int)v[2], l->cph, l->crnd);
    }
    env_tick(&m->env, s->v[P_MATT], s->v[P_MDEC], 0, 50);
    src[SRC_OFF] = 0, src[SRC_MENV] = m->env.e, src[SRC_VEL] = m->vel, src[SRC_RAND] = m->rnd, src[SRC_KICK] = kick;
    m->env.e += m->env.a * CTLN;
    for (i = 0; i < DST_N; i++) to[i] = 0;
    m->nfast = m->lused = 0, m->age = 0;
    for (i = 0; i < 6; i++) {
        const conn_t *c = &s->t.c[i];
        int lfo = c->src == SRC_LFO1 ? 0 : c->src == SRC_LFO2 ? 1 : -1;
        float a = (float)c->amt * .01f;
        if (!c->src || !c->amt || (lfo >= 0 && (c->dst == DST_L1RATE + lfo || c->dst == DST_L1AMT + lfo))) continue;
        has |= 1u << c->dst;
        if (lfo >= 0) a *= amt[lfo];
        if (lfo >= 0 && c->dst < DST_CUT && (c->dst & 3) <= M_LEVEL)
            fast |= 1u << c->dst, m->lused |= (uint8_t)(1 << lfo), m->fd[m->nfast] = c->dst, m->fl[m->nfast] = (uint8_t)lfo, m->fa[m->nfast++] = a;
        else
            to[c->dst] += a * src[c->src];
    }
    for (i = 0; i < m->nact; i++) if (!((has | old) >> m->act[i] & 1)) m->out[m->act[i]] = m->sl[m->act[i]] = 0;             /* les autres sont deja a zero */
    m->nact = 0;
    for (i = 0, w = has | old; w; i++, w >>= 1) {
        if (!(w & 1)) continue;
        m->act[m->nact++] = (uint8_t)i;  /* six connexions avant, six apres : 12 au plus */
        if (fast >> i & 1) {
            if (!(m->fmask >> i & 1)) m->slow[i].v = m->out[i];
            ramp_to(&m->slow[i], to[i], 0);
        } else m->sl[i] = (to[i] - m->out[i]) / CTLN;
    }
    m->fmask = fast;
    m->has = has;
}
static inline void mod_skip(mod_t *m, int n)             /* n trames d'un coup, quand la piste se tait */
{
    int i, j, k;                         /* trame par trame : le resultat ne depend pas de la taille des blocs */
    for (k = 0; k < m->nact; k++) for (i = m->act[k], j = 0; j < n; j++) m->out[i] += m->sl[i];
    m->age += n;
}
static __attribute__((noinline, unused)) void mod_head(mod_t *m, const sound_t *s)
{
    int i, k;
    {                 /* les LFO rapides : une valeur toutes les 4 trames, une ligne droite entre deux */
        for (i = 0; i < 2; i++) if (m->lused >> i & 1) {
            lfo_t *l = &m->l[i];
            float p = l->ph + l->inc * (float)m->age, h = l->rnd;
            if (p >= 1) p -= 1, h = l->nrnd;
            l->sm += .34f * (lfo_wave((int)s->v[i ? P_L2WAVE : P_L1WAVE], p, h) - l->sm);       /* arrondit les sauts */
        }
        for (k = 0; k < m->nfast; k++) { int d = m->fd[k]; m->sl[d] = m->slow[d].v + 4 * m->slow[d].d - m->out[d]; }
        for (k = 0; k < m->nfast; k++) m->sl[m->fd[k]] += m->fa[k] * m->l[m->fl[k]].sm;
        { uint32_t w = m->fmask; for (i = 0; w; i++, w >>= 1) if (w & 1) m->sl[i] *= .25f, m->slow[i].v += 4 * m->slow[i].d; }
        if (m->has & 0x1111u << M_PITCH) for (i = 0; i < 4; i++) if (m->has >> (4 * i + M_PITCH) & 1) m->mul[i] = p2(2 * m->out[4 * i + M_PITCH]);
    }
}
static inline void mod_run(mod_t *m, const sound_t *s)
{
    int i, k;
    if (!(m->age & 3)) mod_head(m, s);
    for (k = 0; k < m->nact; k++) i = m->act[k], m->out[i] += m->sl[i];
    m->age++;
}
/* n trames d'un coup ; ml, lv : ou noter, trame par trame, le rapport de hauteur et le niveau ajoute de chaque sinus (0 : pas la peine) */
static inline void mod_block(mod_t *m, const sound_t *s, float *const *ml, float *const *lv, int n)
{
    int i, j, k, c, at;
    for (at = 0; at < n; at += c) {
        if (!(m->age & 3)) mod_head(m, s);
        c = 4 - (m->age & 3), c = c > n - at ? n - at : c;
        for (k = 0; k < m->nact; k++) {
            float v, d; i = m->act[k], v = m->out[i], d = m->sl[i];
            if (i < DST_CUT && (i & 3) == M_LEVEL && lv[i >> 2]) { float *o = lv[i >> 2] + at; for (j = 0; j < c; j++) o[j] = v += d; } else for (j = 0; j < c; j++) v += d;
            m->out[i] = v;
        }
        for (i = 0; i < 4; i++) if (ml[i]) { float *o = ml[i] + at, v = m->mul[i]; for (j = 0; j < c; j++) o[j] = v; }
        m->age += c;
    }
}