/* SPDX-License-Identifier: MPL-2.0 */
/* La distorsion (dist) est reprise de FTEK-1 (sound/voices.h, commit a141f51, MPL-2.0), sans le crush. */
#include "track.h"

const char *const FAM_NAMES[F_N] = {"TRIBE", "HARDTEK", "MENTAL", "MENTALCORE", "ACIDCORE", "GABBER", "FRENCHCORE", "UPTEMPO", "BASSE", "LEAD", "PERC", "SNARE", "SAMPLE", "SYNTHÉ"};

static void zero(void *p, uint32_t n) { volatile uint8_t *b = p; while (n--) *b++ = 0; }
void track_init(track_t *t, uint32_t seed)
{
    patch_t p;
    zero(t, sizeof *t);
    mod_init(&t->m, seed);
    t->vel = 1, t->cut = 18000;
    patch_init(&p, ENG_SINE4);
    sound_load(&t->s, &p);
}
/* un reglage change d'un coup : il s'applique a la prochaine trame, et le saut fond */
static void cut(track_t *t) { t->jump = 1, t->n = 0; }
void track_patch(track_t *t, const patch_t *p)
{
    if (p->engine != t->s.t.engine)      /* l'ancien moteur se tait */
        zero(&t->y, sizeof t->y), zero(&t->k, sizeof t->k), zero(&t->d, sizeof t->d), zero(&t->z, sizeof t->z);
    cut(t);
    sound_load(&t->s, p);
}
void track_set(track_t *t, int id, int v)
{
    if (id < 0 || id >= P_N) return;
    if (PARAMS[id].steps) cut(t);
    sound_set(&t->s, id, v);
}
float patch_root(const patch_t *p) { return p->engine == ENG_KICK || (p->engine == ENG_SINE4 && p->family == F_BASS) ? 31 : p->engine == ENG_SINE4 ? 55 : 57; }
int conn_ok(conn_t c) { return c.src < SRC_N && c.dst < DST_N && c.amt >= -100 && c.amt <= 100; }
void track_conn(track_t *t, int i, conn_t c)
{
    if (i < 0 || i > 5 || !conn_ok(c)) return;
    if (t->s.t.c[i].src != c.src || t->s.t.c[i].dst != c.dst) cut(t);
    t->s.t.c[i] = c;
}
void track_on(track_t *t, float note, float vel, int slide)
{
    int e = t->s.t.engine, tied = slide && e == ENG_SINE4 && t->y.gate && t->y.g;
    t->vel = .35f + .65f * clampf(vel, 0, 1);
    if (!tied) mod_note(&t->m, vel);
    if (e == ENG_SINE4) sine4_on(&t->y, note, vel, slide);
    else if (e == ENG_KICK) kick3_hit(&t->k, note, 1);
    else if (e == ENG_SAMPLE) smp_hit(&t->z, &t->s, note);
    else drum2_hit(&t->d, e, note, 1);
    t->loud = 1, t->still = 0;
    t->n = 0;                            /* la frappe commence a cette trame, pas au bloc suivant */
}
void track_off(track_t *t) { sine4_off(&t->y), smp_off(&t->z); }
void track_choke(track_t *t) { sine4_off(&t->y), smp_choke(&t->z); }
void patch_sample(patch_t *p, int slot, const char *n)
{
    int i, e = 0;
    patch_init(p, ENG_SAMPLE), p->family = F_SAMPLE, p->p[P_SMP] = (uint8_t)(slot & (SMP_N - 1));
    for (i = 0; i < 16; i++) { if (i == 15 || !n[i]) e = 1; p->name[i] = e ? 0 : n[i]; if (e) while (++i < 16) p->name[i] = 0; }
}
static void tick(track_t *t, float bpm, float kick)
{
    const float *v = t->s.v;
    float c, q, a, p, g;
    int e = t->s.t.engine;
    mod_tick(&t->m, &t->s, bpm, kick);
    if (e == ENG_SINE4) { if (!t->still || sine4_active(&t->y)) sine4_tick(&t->y, &t->s, &t->m); }                 /* muet : la prochaine note remettra tout a neuf */
    else if (e == ENG_KICK) kick3_tick(&t->k, &t->s, &t->m);
    else if (e == ENG_SAMPLE) smp_tick(&t->z, &t->s, &t->m);
    else drum2_tick(&t->d, &t->s, &t->m);
    c = clampf(v[P_CUT] * p2(4 * t->m.out[DST_CUT]), 30, 18000);
    t->cut += .35f * (c - t->cut);
    q = clampf(v[P_RES] + t->m.out[DST_RES], 0, 1), t->res += .35f * (q - t->res);
    if (t->cut != t->cset || t->res != t->rset) svf_set(&t->lp, t->cset = t->cut, .707f + 9 * t->res * t->res), t->rset = t->res;
    a = clampf(v[P_DAMT] + .6f * v[P_PLIE] * (1 - v[P_DAMT]) + t->m.out[DST_DIST], 0, 1);
    ramp_to(&t->amt, a, 0);
    t->type = (uint8_t)v[P_DTYPE];
    g = v[P_VOL] * clampf(1 + t->m.out[DST_VOL], 0, 2) * t->vel, p = clampf(v[P_PAN] + t->m.out[DST_PAN], -1, 1);
    ramp_to(&t->l, g * (p > 0 ? 1 - p : 1), 0), ramp_to(&t->r, g * (p < 0 ? 1 + p : 1), 0);
}
static int alive(const track_t *t)
{
    int e = t->s.t.engine;
    return e == ENG_SINE4 ? sine4_active(&t->y) : e == ENG_KICK ? t->k.on : e == ENG_SAMPLE ? t->z.on : t->d.on;
}
/* le moteur : k trames dans b->x */
static void source(track_t *t, work_t *b, int k)
{
    const int e = t->s.t.engine; const uint32_t h = t->m.has & 0x3333u; float *ml[4], *lv[4]; int i, j;
    if (e == ENG_SAMPLE) { for (j = 0; j < k; j++) mod_run(&t->m, &t->s), b->x[j] = smp_run(&t->z, &t->m); return; }
    if (e == ENG_SINE4 && !sine4_can(&t->y)) { for (j = 0; j < k; j++) mod_run(&t->m, &t->s), b->x[j] = sine4_run(&t->y, &t->m); return; }
    for (i = 0; i < 4; i++) ml[i] = h >> (4 * i) & 1 ? b->ml[i] : 0, lv[i] = h >> (4 * i) & 2 ? b->lv[i] : 0;
    if (!t->m.nfast && !h) mod_skip(&t->m, k); else mod_block(&t->m, &t->s, ml, lv, k);          /* ce qui bouge dans le bloc : la hauteur et le niveau de chaque sinus */
    {   const float *const *a = (const float *const *)ml, *const *c = (const float *const *)lv;
        if (e == ENG_SINE4) sine4_block(&t->y, b, a, c, k); else if (e == ENG_KICK) kick3_block(&t->k, b, a, c, k); else drum2_block(&t->d, b, a, c, k);
    }
}
/* 0 DRIVE ; 1 DISTO : dure, de travers ; 2 FUZZ : presque un carre ; 3 FOLD */
static void dist_block(track_t *t, float *b, int k)
{
    float ddc = t->ddc, ddx = t->ddx, dlp = t->dlp, a = t->amt.v; const float d = t->amt.d; const int type = t->type; int j;
    for (j = 0; j < k; j++) {
        float x = b[j], g, y;
        if ((a += d) <= 0) continue;
        g = 1 + a * a * 40, y = x * g;
        if (type == 0) y = sat(y);
        else if (type == 1) y = clampf(y * 1.5f + .1f, -.8f, 1) - .1f;
        else if (type == 2) y = sat(8 * sat(y * 2 + .25f) - 1.6f);
        else y = y * .5f + .25f, y = wrapf(y), y = 1 - 4 * (y < .5f ? .5f - y : y - .5f);
        ddc = y - ddx + .9975f * ddc, ddx = y, y = ddc;
        dlp += (.75f - .35f * a) * (y - dlp);
        b[j] = x + (dlp * (.75f - .3f * a) - x) * clampf(a * 4, 0, 1);
    }
    t->ddc = ddc, t->ddx = ddx, t->dlp = dlp, t->amt.v = a;
}
/* apres le moteur : filtre, distorsion, sorties. Une petite boucle par etape : tout tient dans les registres */
static void after(track_t *t, work_t *w, float *l, float *r, int k)
{
    float *b = w->x, x, o; int j;
    o = t->jump ? (t->ek.last - b[0]) / .975f : t->ek.off;
    if (o > 1e-7f || o < -1e-7f) for (j = 0; j < k; j++) { if (o > 1e-7f || o < -1e-7f) o *= .975f, b[j] += o; else o = 0; } else o = 0;
    t->ek.off = o, t->ek.last = b[k - 1];
    {   const float a1 = t->lp.a1, a2 = t->lp.a2, a3 = t->lp.a3; float s1 = t->lp.s1, s2 = t->lp.s2;
        for (j = 0; j < k; j++) { float v3 = b[j] - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3; s1 = 2 * v1 - s1, s2 = 2 * v2 - s2, b[j] = v2; }
        t->lp.s1 = s1, t->lp.s2 = s2;
    }
    if (t->amt.v <= 0 && t->amt.d <= 0) for (j = 0; j < k; j++) ramp_run(&t->amt); else dist_block(t, b, k);
    if (t->s.t.engine == ENG_KICK) for (j = 0; j < k; j++) b[j] += w->sub[j];             /* le SUB reste propre */
    {   float dc = t->dc, dcx = t->dcx;
        for (j = 0; j < k; j++) x = b[j], dc = x - dcx + .9975f * dc, dcx = x, b[j] = dc;
        t->dc = dc, t->dcx = dcx;
    }
    o = t->jump ? (t->dk.last - b[0]) / .975f : t->dk.off;
    if (o > 1e-7f || o < -1e-7f) for (j = 0; j < k; j++) { if (o > 1e-7f || o < -1e-7f) o *= .975f, b[j] += o; else o = 0; } else o = 0;
    t->dk.off = o, t->dk.last = b[k - 1], t->jump = 0;
    if (!t->loud) for (j = 0; j < k; j++) if (b[j] > 1e-5f || b[j] < -1e-5f) { t->loud = 1; break; }
    {   float g = t->l.v, h = t->r.v; const float dg = t->l.d, dh = t->r.d;
        if (g == h && dg == dh) { for (j = 0; j < k; j++) l[j] = r[j] = softlim(b[j] * (g += dg)); h = g; }       /* au milieu : les deux cotes sont les memes */
        else { for (j = 0; j < k; j++) l[j] = softlim(b[j] * (g += dg)); for (j = 0; j < k; j++) r[j] = softlim(b[j] * (h += dh)); }
        t->l.v = g, t->r.v = h;
    }
}
void track_render_w(track_t *t, float *l, float *r, int n, float bpm, float kick, work_t *b)
{
    int i, j, k;
    for (i = 0; i < n; i += k) {
        if (!t->n) t->n = CTLN, tick(t, bpm, kick), t->still = !t->loud && !alive(t), t->loud = 0;
        k = n - i < t->n ? n - i : t->n;
        if (t->still) {                  /* seuls les controles lents avancent */
            if (t->m.nfast) { static float *const NON[4]; mod_block(&t->m, &t->s, NON, NON, k); } else mod_skip(&t->m, k);          /* un LFO rapide garde sa place */
            for (j = 0; j < k; j++) ramp_run(&t->amt), ramp_run(&t->l), ramp_run(&t->r), l[i + j] = r[i + j] = 0;
            t->jump = 0, t->n -= k;
            continue;
        }
        if (k > BLK) k = BLK;
        t->n -= k, source(t, b, k);
        after(t, b, l + i, r + i, k);
    }
}void track_render(track_t *t, float *l, float *r, int n, float bpm, float kick) { static work_t b; track_render_w(t, l, r, n, bpm, kick, &b); }

/* ---- hasard ---- */
typedef struct { uint8_t m0, m1, md0, md1, d0, d1, g0, g1, f0, f1, len0, len1; } krange_t;
static const krange_t KR[8] = {          /* MOD niveau et declin ; disto ; gain et frequence d'EQ ; longueur */
    {15, 45, 35, 70, 10, 40, 40, 60, 15, 45, 50, 75},            /* tribe */
    {30, 65, 35, 70, 40, 70, 50, 75, 25, 60, 42, 56},            /* hardtek */
    {40, 80, 35, 65, 50, 85, 60, 90, 45, 85, 35, 50},            /* mental */
    {50, 95, 60, 95, 70, 110, 70, 105, 40, 80, 50, 65},          /* mentalcore */
    {30, 60, 30, 55, 40, 75, 50, 75, 30, 65, 36, 50},            /* acidcore */
    {50, 90, 65, 100, 90, 127, 75, 115, 45, 85, 58, 75},         /* gabber */
    {40, 80, 55, 90, 70, 110, 65, 100, 35, 75, 50, 64},          /* frenchcore */
    {65, 110, 50, 85, 90, 127, 80, 120, 60, 100, 42, 56},        /* uptempo */
};
static __attribute__((noinline)) int rnd(uint32_t *s, int a, int b) { nz(s); return a + (int)((*s >> 7) % (uint32_t)(b - a + 1)); }
void patch_random(patch_t *p, uint32_t seed)
{
    static const uint8_t RT[12] = {21, 42, 42, 55, 64, 64, 76, 85, 91, 102, 113, 127};
    uint32_t s = seed * 2654435761u ^ 0x5EEDu;
    int e = p->engine, f = p->family, i;
    uint8_t *v = p->p, keep[P_N - P_SMP];
#define OS(n, o) v[P_S1 + (n - 1) * O_N + (o)]
#define R(a, b) (uint8_t)rnd(&s, a, b)
    if (!s) s = 1;
    for (i = 0; i < 4; i++) nz(&s);
    for (i = P_SMP; i < P_N; i++) keep[i - P_SMP] = v[i];
    patch_init(p, e), p->family = (uint8_t)f;
    { const char *n = "HASARD"; for (i = 0; i < 16; i++) p->name[i] = i < 6 ? n[i] : 0; }
    for (i = 1; i <= 4; i++) {
        OS(i, O_RATIO) = i == 1 ? 42 : RT[rnd(&s, 0, 11)], OS(i, O_FINE) = R(0, 3) ? 64 : R(52, 76);
        OS(i, O_LEVEL) = i == 1 ? 105 : R(25, 95), OS(i, O_DEC) = R(60, 105), OS(i, O_SUS) = R(20, 120);
        if (!rnd(&s, 0, 2) && i > 1) OS(i, O_FB) = R(30, 90);
        if (!rnd(&s, 0, 2)) OS(i, O_SHAPE) = R(10, 80);
    }
    p->c[0].src = R(SRC_LFO1, SRC_MENV), p->c[0].dst = (uint8_t)(4 + 4 * (e == ENG_SINE4 ? rnd(&s, 0, 2) : 0) + rnd(&s, 0, 3)), p->c[0].amt = (int8_t)(rnd(&s, 15, 80) * (rnd(&s, 0, 1) ? 1 : -1));
    v[P_L1RATE] = R(30, 115), v[P_L2RATE] = R(20, 80), v[P_L1WAVE] = R(0, 4), v[P_L2WAVE] = R(0, 4), v[P_MDEC] = R(50, 100);
    if (rnd(&s, 0, 1)) v[P_L1SYNC] = R(4, 10);
    if (e == ENG_KICK) {
        const krange_t *k = &KR[f < 8 ? f : 1];
        OS(1, O_LEVEL) = 115, OS(1, O_DEC) = R(85, 108), OS(1, O_FINE) = 64, OS(1, O_SHAPE) = f >= F_MCORE ? R(0, 50) : 0;
        OS(2, O_LEVEL) = R(k->m0, k->m1), OS(2, O_DEC) = R(k->md0, k->md1);
        OS(3, O_RATIO) = 42, OS(3, O_FINE) = 64, OS(3, O_LEVEL) = R(35, 75), OS(3, O_DEC) = R(85, 105);
        v[P_D1] = R(k->d0, k->d1), v[P_D2] = R(k->d0 / 2, k->d1 * 3 / 4), v[P_EQ1G] = R(k->g0, k->g1), v[P_EQ1F] = R(k->f0, k->f1);
        v[P_EQ2G] = R(k->g0, k->g1), v[P_EQ2F] = R(k->f1, 110), v[P_GATE] = R(k->len0, k->len1), v[P_LP] = R(85, 118);
        v[P_SW1] = R(60, 105), v[P_T1] = R(48, 72), v[P_SW2] = R(15, 60), v[P_T2] = R(60, 95), v[P_CLICK] = R(20, 110), v[P_FOLLOW] = R(0, 1);
        p->c[0].amt /= 2;                /* un kick reste un kick */
        if (rnd(&s, 0, 1)) v[P_W1] = R(0, W_N - 1), v[P_W2] = R(0, W_N - 1);
    } else if (e == ENG_SINE4) {
        v[P_ALGO] = R(0, 7), v[P_DTYPE] = R(0, 3), v[P_DAMT] = rnd(&s, 0, 1) ? R(15, 70) : 0;
        v[P_CUT] = f == F_BASS ? R(45, 95) : R(75, 127), v[P_RES] = R(0, 70);
        p->c[1].src = R(SRC_LFO1, SRC_MENV), p->c[1].dst = rnd(&s, 0, 1) ? DST_CUT : (uint8_t)(rnd(&s, 1, 3) * 4 + M_LEVEL), p->c[1].amt = (int8_t)rnd(&s, 15, 70);
        if (v[P_ALGO] == 5) OS(2, O_LEVEL) = 110;
        if (rnd(&s, 0, 1)) for (i = 0; i < 4; i++) v[P_W1 + i] = R(0, W_N - 1);
        if (f == F_SYNTHE) {             /* toujours juste : des octaves, une quinte au plus, a peine desaccordees */
            static const uint8_t JU[5] = {42, 42, 64, 21, 55};
            v[P_ALGO] = 6, v[P_DTYPE] = 0, v[P_DAMT] = R(0, 30), v[P_CUT] = R(55, 105), v[P_RES] = R(0, 60), v[P_L1RATE] = R(55, 78), v[P_L1SYNC] = 0, v[P_L1WAVE] = 0, v[P_ECHO] = R(20, 80);
            for (i = 1; i <= 4; i++) {
                OS(i, O_RATIO) = i == 1 ? 42 : JU[rnd(&s, 0, 4)], OS(i, O_FINE) = R(59, 69), OS(i, O_FB) = OS(i, O_SHAPE) = 0, OS(i, O_LEVEL) = i == 1 ? 105 : R(50, 100);
                OS(i, O_SUS) = R(40, 115), OS(i, O_REL) = R(60, 95), v[P_W1 + i - 1] = R(W_TRI, W_SQR);
            }
            p->c[0].src = SRC_MENV, p->c[0].dst = DST_CUT, p->c[0].amt = (int8_t)rnd(&s, 10, 55), p->c[1].src = SRC_LFO1, p->c[1].dst = 0, p->c[1].amt = 1;
        }
    } else if (e == ENG_SAMPLE) {        /* le meme sample, traite autrement */
        for (i = P_SMP; i < P_N; i++) v[i] = keep[i - P_SMP];
        OS(1, O_LEVEL) = 110, OS(1, O_SUS) = 127, OS(1, O_SHAPE) = rnd(&s, 0, 2) ? 0 : R(8, 50), OS(1, O_FINE) = 64;
        OS(2, O_LEVEL) = rnd(&s, 0, 1) ? R(20, 110) : 0;
        v[P_SW1] = rnd(&s, 0, 2) ? 0 : R(10, 60), v[P_T1] = R(40, 90), v[P_SREV] = !rnd(&s, 0, 4), v[P_TUNE] = R(19, 29);
        v[P_CUT] = R(75, 127), v[P_RES] = R(0, 70), v[P_DTYPE] = R(0, 3), v[P_DAMT] = R(0, 70);
    } else {
        for (i = 1; i <= 3; i++) OS(i, O_DEC) = R(50, 88);
        if (e == ENG_SNARE) OS(2, O_LEVEL) = R(50, 100), v[P_NOISE] = R(60, 120), v[P_NDEC] = R(55, 85);
        else v[P_NOISE] = R(0, 60);
        v[P_SW1] = R(0, 60), v[P_T1] = R(40, 80), v[P_NFREQ] = R(60, 110), v[P_DAMT] = R(0, 50);
    }
#undef R
#undef OS
}

/* ---- un son en octets ---- */
void patch_write(const patch_t *p, uint8_t *o)
{
    int i;
    *o++ = 'S', *o++ = 'T', *o++ = 'K', *o++ = '1';
    for (i = 0; i < 16; i++) *o++ = (uint8_t)p->name[i];
    *o++ = p->engine, *o++ = p->family;
    for (i = 0; i < P_N; i++) *o++ = p->p[i];
    for (i = 0; i < 6; i++) *o++ = p->c[i].src, *o++ = p->c[i].dst, *o++ = (uint8_t)p->c[i].amt;
}
int patch_read(patch_t *p, const uint8_t *in, int len)
{
    patch_t q; int i, e = 0;
    if ((len != PATCH_BYTES && len != PATCH_OLD && len != PATCH_MID) || in[0] != 'S' || in[1] != 'T' || in[2] != 'K' || in[3] != '1') return 0;
    in += 4;
    for (i = 0; i < 16; i++) {           /* un nom sur, quoi qu'il arrive */
        uint8_t c = *in++;
        if (!c || i == 15) e = 1;
        q.name[i] = e ? 0 : c < 32 || c > 126 || c == '<' || c == '>' || c == '&' || c == '"' || c == '\'' ? '?' : (char)c;
    }
    q.engine = *in++, q.family = *in++;
    if (q.engine >= (len == PATCH_OLD ? ENG_SAMPLE : ENG_N) || q.family >= F_N) return 0;
    for (i = P_OLD; i < P_N; i++) q.p[i] = PARAMS[i].def;
    for (i = 0; i < (len == PATCH_OLD ? P_OLD : len == PATCH_MID ? P_MID : P_N); i++) if ((q.p[i] = *in++) > param_max(i)) return 0;
    for (i = 0; i < 6; i++) {
        q.c[i].src = *in++, q.c[i].dst = *in++, q.c[i].amt = (int8_t)*in++;
        if (!conn_ok(q.c[i])) return 0;
    }
    *p = q;
    return 1;
}
