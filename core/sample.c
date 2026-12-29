/* SPDX-License-Identifier: MPL-2.0 */
/* ADPCM : les tables publiques IMA (norme de 1992). */
#include "sample.h"
const int16_t ADPCM_STEP[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
#ifdef SMP_FLASH                         /* la machine lit la banque sur place, dans la flash : elle n'ecrit rien ici */
static struct { smp_slot_t s[SMP_N]; int used; const uint8_t *d[SMP_N]; } B;
#include "reserve.h"
static const uint8_t *const *MAP;        /* les secteurs de la reserve */
static const uint8_t *data(int i, int b) { int o, k; if (B.d[i]) return B.d[i] + b * SMP_BB; k = res_spot(B.s[i].at + b, &o); return MAP[k] + o; }
#define DATA(i, b) data(i, b)
#else
static struct { smp_slot_t s[SMP_N]; int used; uint8_t d[SMP_BLOCKS * SMP_BB]; } B;
#define DATA(i, b) (&B.d[(B.s[i].at + (b)) * SMP_BB])
#endif

int adpcm_next(int *p, int *k, int c)
{
    static const int8_t IX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
    int s = ADPCM_STEP[*k], d = s >> 3;
    if (c & 4) d += s;
    if (c & 2) d += s >> 1;
    if (c & 1) d += s >> 2;
    *p += c & 8 ? -d : d, *p = *p < -32768 ? -32768 : *p > 32767 ? 32767 : *p;
    *k += IX[c & 7], *k = *k < 0 ? 0 : *k > 88 ? 88 : *k;
    return *p;
}
static int blocks(int n) { return (n + SMP_BLOCK - 1) / SMP_BLOCK; }
const smp_slot_t *smp_slot(int i) { return i >= 0 && i < SMP_N ? &B.s[i] : 0; }
int smp_blocks(void) { return B.used; }
void smp_get(int i, int b, int16_t *o)
{
    const uint8_t *d; int p, k, j;
    if (i < 0 || i >= SMP_N || b < 0 || b >= blocks(B.s[i].n)) { for (j = 0; j < SMP_BLOCK; j++) o[j] = 0; return; }
    d = DATA(i, b), p = (int16_t)(d[0] | d[1] << 8), k = d[2] > 88 ? 88 : d[2], d += 4;
    for (j = 0; j < SMP_BLOCK; j++) o[j] = (int16_t)adpcm_next(&p, &k, d[j >> 1] >> (j & 1 ? 4 : 0) & 15);
}
static void name_in(char *o, const uint8_t *in)          /* un nom sur, quoi qu'il arrive */
{
    int i, e = 0;
    for (i = 0; i < 16; i++) { uint8_t c = in[i]; if (!c || i == 15) e = 1; o[i] = e ? 0 : c < 32 || c > 126 || c == '<' || c == '>' || c == '&' || c == '"' || c == '\'' || c == '\\' ? '?' : (char)c; if (e) { for (; i < 16; i++) o[i] = 0; } }
    if (!o[0]) o[0] = '?';
}
int smp_store(int i, const char *name, const uint8_t *data, int n)
{
    int b = blocks(n), j;
    if (i < 0 || i >= SMP_N || B.s[i].n || n < 1 || n > SMP_BLOCKS * SMP_BLOCK || B.used + b > SMP_BLOCKS) return 0;
    for (j = 0; j < b; j++) if (data[j * SMP_BB + 2] > 88) return 0;
#ifdef SMP_FLASH
    B.d[i] = data;
#else
    for (j = 0; j < b * SMP_BB; j++) B.d[B.used * SMP_BB + j] = data[j];
#endif
    name_in(B.s[i].name, (const uint8_t *)name);
    B.s[i].at = B.used, B.s[i].n = n, B.s[i].gen++, B.used += b;
    return 1;
}
#ifndef SMP_FLASH
void smp_drop(int i)                     /* les suivants se tassent ; leurs numeros ne changent pas */
{
    int b, at, j;
    if (i < 0 || i >= SMP_N || !B.s[i].n) return;
    b = blocks(B.s[i].n), at = B.s[i].at;
    for (j = at * SMP_BB; j < (B.used - b) * SMP_BB; j++) B.d[j] = B.d[j + b * SMP_BB];
    for (j = 0; j < SMP_N; j++) if (B.s[j].n && B.s[j].at > at) B.s[j].at -= b;
    B.used -= b, B.s[i].n = 0, B.s[i].gen++;
    for (j = 0; j < 16; j++) B.s[i].name[j] = 0;
}
int smp_bank_write(uint8_t *o)
{
    uint8_t *q = o; int i, j;
    *q++ = 'S', *q++ = 'Q', *q++ = 'B', *q++ = '1';
    for (i = 0; i < SMP_N; i++) {
        const smp_slot_t *s = &B.s[i];
        if (!s->n) continue;
        *q++ = (uint8_t)i;
        for (j = 0; j < 16; j++) *q++ = (uint8_t)s->name[j];
        for (j = 0; j < 4; j++) *q++ = (uint8_t)(s->n >> (8 * j));
        for (j = 0; j < blocks(s->n) * SMP_BB; j++) *q++ = B.d[s->at * SMP_BB + j];
    }
    return (int)(q - o);
}
#endif
static int bank(const uint8_t *in, int len, int apply)   /* un premier passage verifie tout, le second applique */
{
    uint32_t seen = 0; int at = 4, used = 0, j;
    if (len < 4 || in[0] != 'S' || in[1] != 'Q' || in[2] != 'B' || in[3] != '1') return 0;
    if (apply) { int k; B.used = 0; for (j = 0; j < SMP_N; j++) { B.s[j].n = 0, B.s[j].gen++; for (k = 0; k < 16; k++) B.s[j].name[k] = 0; } }
    while (at < len) {
        uint32_t n; int i, b;
        if (len - at < 21) return 0;
        i = in[at], n = in[at + 17] | (uint32_t)in[at + 18] << 8 | (uint32_t)in[at + 19] << 16 | (uint32_t)in[at + 20] << 24;
        if (i >= SMP_N || seen >> i & 1 || n < 1 || n > SMP_BLOCKS * SMP_BLOCK) return 0;
        seen |= 1u << i, b = blocks((int)n), used += b;
        if (used > SMP_BLOCKS || len - at - 21 < b * SMP_BB) return 0;
        for (j = 0; j < b; j++) if (in[at + 21 + j * SMP_BB + 2] > 88) return 0;
        if (apply) smp_store(i, (const char *)in + at + 1, in + at + 21, (int)n);
        at += 21 + b * SMP_BB;
    }
    return 1;
}
int smp_bank_read(const uint8_t *in, int len) { return bank(in, len, 0) && bank(in, len, 1); }
#ifdef SMP_FLASH
void smp_map(const uint8_t *dir, int n, const uint8_t *const *map)       /* la reserve remplace tout ; elle est deja verifiee */
{
    int i, k;
    MAP = map, B.used = 0;
    for (i = 0; i < SMP_N; i++) { B.s[i].n = 0, B.s[i].gen++; for (k = 0; k < 16; k++) B.s[i].name[k] = 0; }
    for (; n-- > 0; dir += 21) {
        i = dir[0] & (SMP_N - 1), k = dir[17] | dir[18] << 8 | dir[19] << 16;
        name_in(B.s[i].name, dir + 1), B.d[i] = 0, B.s[i].at = B.used, B.s[i].n = k, B.used += blocks(k);
    }
}
#endif

/* ---- la voix ---- */
static float fetch(smp_t *z, int i)
{
    int b = i / SMP_BLOCK;
    if (b != z->blk) { if (B.s[z->slot].gen != z->gen) { z->on = 0; return 0; } smp_get(z->slot, z->blk = b, z->b); }
    return z->b[i % SMP_BLOCK] * (1 / 32768.0f);
}
float smp_next(smp_t *z)
{
    float x, was = z->h[2];
    if (z->rev ? z->i < z->lo : z->i >= z->hi) {
        if (z->mode != SMP_LOOP) { z->on = 0; return 0; }
        z->i = z->rev ? z->hi - 1 : z->lo;
        x = fetch(z, z->i), z->off = was - x;
    } else x = fetch(z, z->i), z->off *= .95f;
    z->i += z->rev ? -1 : 1;
    return x + z->off;
}
void smp_hit(smp_t *z, const sound_t *s, float note)
{
    const float *v = s->v; const smp_slot_t *q = &B.s[(int)v[P_SMP] & (SMP_N - 1)];
    int k = 1 << (int)v[P_SLICES], c = (int)v[P_SLICE] & (k - 1), a = (int)(v[P_SST] * q->n), e = (int)(v[P_SEND] * q->n), j, min;
    dek_hit(&z->dk), z->on = 0;
    if (!q->n) return;
    if (a > e) j = a, a = e, e = j;
    z->mode = (uint8_t)v[P_SMODE], z->rev = v[P_SREV] > 0, z->slot = (uint8_t)(q - B.s), z->gen = q->gen, z->blk = -1;
    z->lo = a + (int)((float)(e - a) * (float)c / (float)k), z->hi = a + (int)((float)(e - a) * (float)(c + 1) / (float)k);
    min = z->mode == SMP_LOOP ? 128 : 16;                 /* une boucle plus courte couterait trop cher */
    if (z->hi < z->lo + min) z->hi = z->lo + min;
    if (z->hi > q->n) z->hi = q->n, z->lo = z->lo > q->n - min ? (q->n > min ? q->n - min : 0) : z->lo;
    z->i = z->rev ? z->hi - 1 : z->lo;
    z->on = 1, z->off = z->fr = 0, z->h[2] = 0, z->h[1] = smp_next(z), z->h[0] = z->h[1], z->h[2] = z->h[1], z->h[2] = smp_next(z), z->h[3] = smp_next(z);
    if (!z->on) return;                                  /* un sample de deux trames */
    z->note = note, z->pe = 1, z->kill = 0, z->fresh = 1;
    z->env.e = z->env.a = 0, env_on(&z->env), osc_reset(&z->o), env_on(&z->o.env);
}
void smp_off(smp_t *z) { if (z->mode != SMP_ONCE) env_off(&z->env); }
void smp_choke(smp_t *z) { env_off(&z->env), z->kill = 1; }
void smp_tick(smp_t *z, const sound_t *s, const mod_t *m)
{
    const float *v = s->v, *q = &v[P_S1], *w = &v[P_S1 + O_N]; int snap = z->fresh;
    if (!z->on) return;
    if (B.s[z->slot].gen != z->gen) { z->on = 0, dek_hit(&z->dk); return; }
    ramp_to(&z->rate, clampf(.5f * p2((z->note - 57 + v[P_TUNE] + q[O_FINE] + v[P_SW1] * z->pe) / 12), 0, 4), snap)             /* trois octaves au plus : le cout suit la vitesse */, z->pe *= kdec(v[P_T1] * 2.2f);
    ramp_to(&z->lev, q[O_LEVEL], snap);
    ramp_to(&z->shp, clampf(q[O_SHAPE] + v[P_PLIE] * (1 - q[O_SHAPE]) + m->out[M_SHAPE], 0, 1), snap);
    env_tick(&z->env, q[O_ATT], q[O_DEC], q[O_SUS], z->kill ? 40 : q[O_REL]);
    if (q[O_ATT] < 1 && snap) z->env.e = z->env.stage = 1, z->env.a = 0;         /* l'attaque du sample reste intacte */
    if (!z->env.gate && z->env.e < .0003f) z->on = 0;
    z->ring = v[P_MORD] > 0 && (w[O_LEVEL] > 0 || (m->has >> 4 & 2));
    if (z->ring) osc_tick(&z->o, s, m, 1, osc_hz(s, 1, z->note), 0, snap), env_tick(&z->o.env, w[O_ATT], w[O_DEC], w[O_SUS], 100), z->o.k.v = v[P_MORD];
    z->fresh = 0;
}