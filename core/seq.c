/* SPDX-License-Identifier: MPL-2.0 */
#include "live.h"
#include "echo.h"
#include "reverb.h"

const char *const SEQ_TRACKS[SEQ_T] = {"KICK", "KICK 2", "SNARE", "CLAP", "HAT", "OPEN HAT", "PERC", "SAMPLE", "ACID", "BASSE", "STAB", "LEAD"};
static const char *const KIT[SEQ_T] = {"HARDTEK SEC", "GABBER 95", "SNARE TEK", "CLAP RAVE", "CHARLEY SALE", "CHARLEY OUVERT", "CONGA TRIBE", "", "ACIDE SCIE", "OFFBEAT RONDE", "STAB RAVE", "SYNTHE RAVE"};
static const uint8_t LEVELS[SEQ_T] = {104, 102, 104, 100, 92, 88, 100, 98, 98, 108, 88, 82};
/* l'horloge est entiere : un pas vaut STEP unites, et chaque trame avance d'exactement S.bpm unites ; elle deborde sans mal, on ne compare que des ecarts */
typedef uint32_t clk_t;
enum { STEP = 661500 };                  /* 15 fois 44100 */
_Static_assert((int)SR * 15 == STEP, "STEP suit la frequence");
static const int LENS[7] = {8 * STEP, 4 * STEP, 2 * STEP, 4 * STEP / 3, STEP, 2 * STEP / 3, STEP / 2};         /* un pas de piste, par vitesse : 1/8 a 2 */
static const step_t EMPTY = {0, 0, 5, 0, 0};
_Static_assert(sizeof(step_t) == 5 && sizeof(((pat_t *)0)->s) <= 4000 && sizeof(pat_t) - sizeof(((pat_t *)0)->s) <= 4000, "un pattern tient dans deux secteurs de 4 Ko");

/* les dates sont comptees en pas de l'horloge generale : changer de tempo ne decale rien */
typedef struct { clk_t next, off, rnext; int rlen, step, iter, rleft, hits; float note, vel, g, ec, rc; long last; uint8_t lk[(LOCK_N + 7) / 8], play, held, skip; } run_t; /* held : off est a venir ; skip : le prochain pas vient d'etre joue a la main */
#ifndef SEQ_BUF
#define SEQ_BUF 140000
#endif
#ifndef BIG
#define BIG                              /* la machine range ici les gros tampons */
#endif
static struct {
    pat_t p[SEQ_P];
    patch_t kit[SEQ_T];
    uint8_t lev[SEQ_T], side[SEQ_T];     /* side : combien le kick creuse la piste */
    int dmask;                           /* les pistes que le drop coupe */
    line_t song[SEQ_SONG];
    int bpm;
    /* la lecture */
    track_t t[SEQ_T];
    run_t r[SEQ_T];
    int mode, cur, want, line, rep, fill, mute;
    uint32_t pos;                        /* en trames */
    clk_t now, start;                    /* start : le debut du pattern */
    fx_t fx;
    echo_t echo;
    reverb_t rev;
    clk_t dfrom, dto, roll, mat, stat;   /* le drop, le prochain coup du roulement, le mute et le stutter attendus */
    int drop, drise, mwant, mpend;       /* drop : 0 rien, 1 attend, 2 en cours */
    float sk, sg, sd;                    /* sidechain : le suiveur, et le meme adouci */
    float kf, kb, kd;                    /* suiveur du kick ; kb : sa valeur au dernier multiple de 16 trames */
    uint32_t seed, seed0;
    int tk, tt, tp, tlast, ron, rt, rk, rp;                                      /* la prise : etat, piste, pattern, dernier pas ; la note tenue : piste, pas, pattern */
    clk_t t0, rat;                       /* le debut de la prise, celui de la note */
    float out[2 * SEQ_MAX];
    uint8_t buf[SEQ_BUF];
} S BIG;

/* ---- le projet ---- */
#define IN(x, n) ((x) >= 0 && (x) < (n))
static int same(const step_t *a, const step_t *b) { return a->f == b->f && a->note == b->note && a->gate == b->gate && a->cond == b->cond && a->micro == b->micro; }
static int cond_ok(int c) { return c <= C_NFILL || (c >= C_AB && c < C_AB + C_ABN) || (c >= C_NAB && c < C_NAB + C_ABN); }
static int step_ok(const step_t *s) { return !(s->f & 128) && (s->f >> 3) <= 8 && s->note >= -36 && s->note <= 60 && s->gate >= 1 && s->gate <= 128 && cond_ok(s->cond) && s->micro >= -23 && s->micro <= 23; }
static int lock_ok(int id, int v) { return IN(id, LOCK_N) && v >= 0 && v <= (id < P_N ? param_max(id) : 200); }
void seq_clear(int p)
{
    int t, s; pat_t *q;
    if (!IN(p, SEQ_P)) return;
    q = &S.p[p];
    for (t = 0; t < SEQ_T; t++) { q->len[t] = 16, q->spd[t] = 4; for (s = 0; s < SEQ_S; s++) q->s[t][s] = EMPTY; }
    q->plen = 16, q->swing = 50, q->nl = 0;
}
/* les verrous ranges gardent les numeros d'avant les ondes : les reglages, les six connexions, puis les ondes */
static int id_out(int id) { return id < P_MID ? id : id >= P_N ? id - P_N + P_MID : id + 6; }
static int id_in(int id) { return id < P_MID ? id : id < P_MID + 6 ? id - P_MID + P_N : id < LOCK_N ? id - 6 : 255; }
void seq_pat_swap(int p, pat_t *o) { uint8_t *a = (uint8_t *)&S.p[p], *b = (uint8_t *)o, c; uint32_t i; if (IN(p, SEQ_P)) for (i = 0; i < sizeof *o; i++) c = a[i], a[i] = b[i], b[i] = c; }
const pat_t *seq_pat_at(int p) { return &S.p[IN(p, SEQ_P) ? p : 0]; }
void seq_copy(int a, int b) { if (IN(a, SEQ_P) && IN(b, SEQ_P) && a != b) S.p[b] = S.p[a]; }
int seq_used(int p)
{
    int t, s;
    if (!IN(p, SEQ_P)) return 0;
    if (S.p[p].nl) return 1;
    for (t = 0; t < SEQ_T; t++) for (s = 0; s < SEQ_S; s++) if (S.p[p].s[t][s].f & SF_ON) return 1;
    return 0;
}
void seq_step_set(int p, int t, int s, int k, int v)
{
    step_t q;
    if (!IN(p, SEQ_P) || !IN(t, SEQ_T) || !IN(s, SEQ_S) || v < -128 || v > 255) return;
    q = S.p[p].s[t][s];
    switch (k) {
    case SK_FLAGS: if (v < 0 || v > 7) return; q.f = (uint8_t)((q.f & 0x78) | v); break;
    case SK_NOTE: q.note = (int8_t)(v > 127 ? 127 : v); break;
    case SK_GATE: if (v < 0) return; q.gate = (uint8_t)v; break;
    case SK_COND: if (v < 0) return; q.cond = (uint8_t)v; break;
    case SK_ROLL: if (v < 0 || v > 8) return; q.f = (uint8_t)((q.f & 7) | v << 3); break;
    case SK_MICRO: q.micro = (int8_t)(v > 127 ? 127 : v); break;
    default: return;
    }
    if (step_ok(&q)) S.p[p].s[t][s] = q;
}
int seq_step_get(int p, int t, int s, int k)
{
    const step_t *q;
    if (!IN(p, SEQ_P) || !IN(t, SEQ_T) || !IN(s, SEQ_S)) return 0;
    q = &S.p[p].s[t][s];
    return k == SK_FLAGS ? q->f & 7 : k == SK_NOTE ? q->note : k == SK_GATE ? q->gate : k == SK_COND ? q->cond : k == SK_ROLL ? q->f >> 3 : k == SK_MICRO ? q->micro : 0;
}
int seq_lock(int p, int t, int s, int id, int v)
{
    pat_t *q; int i;
    if (!IN(p, SEQ_P) || !IN(t, SEQ_T) || !IN(s, SEQ_S) || !IN(id, LOCK_N)) return 0;
    q = &S.p[p];
    for (i = 0; i < q->nl && !(q->l[i].t == t && q->l[i].s == s && q->l[i].id == id); i++) {}
    if (v < 0) { if (i < q->nl) q->l[i] = q->l[--q->nl]; return 1; }
    if (!lock_ok(id, v)) return 0;
    if (i == q->nl) { if (q->nl >= SEQ_L) return 0; q->nl++, q->l[i].t = (uint8_t)t, q->l[i].s = (uint8_t)s, q->l[i].id = (uint8_t)id; }
    q->l[i].v = (uint8_t)v;
    return 1;
}
int seq_lock_get(int p, int t, int s, int id)
{
    int i;
    if (IN(p, SEQ_P)) for (i = 0; i < S.p[p].nl; i++) { const lock_t *l = &S.p[p].l[i]; if (l->t == t && l->s == s && l->id == id) return l->v; }
    return -1;
}
int seq_locks(int p, int t, int s)
{
    int i, n = 0;
    if (!IN(p, SEQ_P)) return 0;
    if (s < 0) return S.p[p].nl;
    for (i = 0; i < S.p[p].nl; i++) n += S.p[p].l[i].t == t && S.p[p].l[i].s == s;
    return n;
}
void seq_track_set(int p, int t, int k, int v)
{
    if (!IN(p, SEQ_P) || !IN(t, SEQ_T)) return;
    if (k == TK_LEN && v >= 1 && v <= SEQ_S) S.p[p].len[t] = (uint8_t)v;
    if (k == TK_SPEED && IN(v, 7)) S.p[p].spd[t] = (uint8_t)v;
}
int seq_track_get(int p, int t, int k) { return !IN(p, SEQ_P) || !IN(t, SEQ_T) ? 0 : k == TK_LEN ? S.p[p].len[t] : S.p[p].spd[t]; }
void seq_pat_set(int p, int k, int v)
{
    if (!IN(p, SEQ_P)) return;
    if (k == PK_LEN && v >= 1 && v <= SEQ_S) S.p[p].plen = (uint8_t)v;
    if (k == PK_SWING && v >= 50 && v <= 75) S.p[p].swing = (uint8_t)v;
}
int seq_pat_get(int p, int k) { return !IN(p, SEQ_P) ? 0 : k == PK_LEN ? S.p[p].plen : S.p[p].swing; }
void seq_level(int t, int v) { if (IN(t, SEQ_T) && IN(v, 128)) S.lev[t] = (uint8_t)v; }
int seq_level_get(int t) { return IN(t, SEQ_T) ? S.lev[t] : 0; }
void seq_side(int t, int v) { if (IN(t, SEQ_T) && IN(v, 128)) S.side[t] = (uint8_t)v; }
int seq_side_get(int t) { return IN(t, SEQ_T) ? S.side[t] : 0; }
void seq_cut(int m) { S.dmask = m & 4095; }
int seq_cut_get(void) { return S.dmask; }
#define CUT0 (1 | 2 | 1 << 9)            /* KICK, KICK 2, BASSE */
static void live_reset(void) { S.drop = 0, fx_stutter(&S.fx, 0); if (S.mpend) S.mute = S.mwant, S.mpend = 0; }
void seq_song_set(int i, int pat, int rep, int mute)
{
    if (!IN(i, SEQ_SONG) || !IN(pat, SEQ_P) || !IN(rep, 100) || !IN(mute, 4096)) return;
    S.song[i].pat = (uint8_t)pat, S.song[i].rep = (uint8_t)rep, S.song[i].mute = (uint16_t)mute;
}
int seq_song_get(int i, int k) { return !IN(i, SEQ_SONG) ? 0 : k == 0 ? S.song[i].pat : k == 1 ? S.song[i].rep : S.song[i].mute; }
static int gap(clk_t a, clk_t b) { return (int)(int32_t)(b - a); }               /* de a jusqu'a b */
void seq_bpm(int b) { S.bpm = b < 40 ? 40 : b > 300 ? 300 : b; }
int seq_bpm_get(void) { return S.bpm; }
track_t *seq_track(int t) { return &S.t[IN(t, SEQ_T) ? t : 0]; }
patch_t *seq_kit(int t) { return &S.kit[IN(t, SEQ_T) ? t : 0]; }
static int preset_named(const char *n, patch_t *p)
{
    int i, k;
    for (i = 0; preset_get(i, p); i++) { for (k = 0; n[k] && n[k] == p->name[k]; k++) {} if (n[k] == p->name[k]) return 1; }
    return 0;
}
void seq_init(uint32_t seed)
{
    int i, k; patch_t p;
    S.seed0 = seed * 2654435761u ^ 0x51E9u; if (!S.seed0) S.seed0 = 1;
    for (i = 0; i < SEQ_P; i++) seq_clear(i);
    for (i = 0; i < SEQ_T; i++) {
        track_init(&S.t[i], seed + 10 + (uint32_t)i);
        if (!KIT[i][0]) patch_sample(&p, 0, "BREAK MAISON"), p.p[P_SLICES] = 4, S.kit[i] = p, track_patch(&S.t[i], &p);
        else if (preset_named(KIT[i], &p)) S.kit[i] = p, track_patch(&S.t[i], &p);
        S.lev[i] = LEVELS[i], S.side[i] = 0, S.r[i].g = S.r[i].ec = S.r[i].rc = 0, S.r[i].rleft = S.r[i].hits = 0, S.r[i].held = 0, S.r[i].play = 0;
        for (k = 0; k < (int)sizeof S.r[i].lk; k++) S.r[i].lk[k] = 0;
    }
    for (i = 0; i < SEQ_SONG; i++) S.song[i].pat = S.song[i].rep = 0, S.song[i].mute = 0;
    S.bpm = 175, S.mode = S.cur = S.want = S.line = S.rep = S.fill = S.mute = 0;
    S.dmask = CUT0, S.drop = S.drise = S.mwant = S.mpend = 0, S.sk = S.sg = 0, S.sd = p2(-9.97f / (.45f * SR)), fx_init(&S.fx, S.seed0 ^ 0xA5A5), echo_init(&S.echo), reverb_init(&S.rev);
    S.tk = S.ron = 0, S.rt = -1, S.pos = S.now = S.start = 0, S.kf = S.kb = 0, S.kd = p2(-9.97f / (.3f * SR)), S.seed = S.seed0;
}

/* ---- le projet en octets : seulement ce qui n'est pas vide ---- */
uint8_t *seq_buffer(void) { return S.buf; }
_Static_assert(SEQ_BUF >= SEQ_FULL, "un projet plein tient dans le tampon");
int seq_write(void)
{
    uint8_t *o = S.buf; int p, t, s, i, n;
#define B(x) *o++ = (uint8_t)(x)
#define W(x) B((x) & 255), B((x) >> 8)
    B('S'), B('Q'), B('T'), B('5'), W(S.bpm);
    for (t = 0; t < SEQ_T; t++) patch_write(&S.kit[t], o), o += PATCH_BYTES, B(S.lev[t]);
    for (p = 0; p < SEQ_P; p++) {
        const pat_t *q = &S.p[p]; uint8_t *at;
        B(q->plen), B(q->swing);
        for (t = 0; t < SEQ_T; t++) B(q->len[t]), B(q->spd[t]);
        at = o, o += 2, n = 0;
        for (t = 0; t < SEQ_T; t++) for (s = 0; s < SEQ_S; s++) {
            const step_t *c = &q->s[t][s];
            if (same(c, &EMPTY)) continue;
            B(t), B(s), B(c->f), B(c->note), B(c->gate), B(c->cond), B(c->micro), n++;
        }
        at[0] = (uint8_t)(n & 255), at[1] = (uint8_t)(n >> 8);
        W(q->nl);
        for (i = 0; i < q->nl; i++) B(q->l[i].t), B(q->l[i].s), B(id_out(q->l[i].id)), B(q->l[i].v);
    }
    for (i = 0; i < SEQ_SONG; i++) B(S.song[i].pat), B(S.song[i].rep), W(S.song[i].mute);
    for (t = 0; t < SEQ_T; t++) B(S.side[t]);
    W(S.dmask);
#undef B
#undef W
    return (int)(o - S.buf);
}
static int patch_same(const patch_t *a, const patch_t *b)
{
    int i;
    if (a->engine != b->engine || a->family != b->family) return 0;
    for (i = 0; i < P_N; i++) if (a->p[i] != b->p[i]) return 0;
    for (i = 0; i < 6; i++) if (a->c[i].src != b->c[i].src || a->c[i].dst != b->c[i].dst || a->c[i].amt != b->c[i].amt) return 0;
    return 1;
}
static int parse(int len, int apply)     /* un premier passage verifie tout, le second applique */
{
    const uint8_t *b = S.buf; int at = 0, p, t, i, n, pb = PATCH_BYTES, old, live; patch_t k;          /* old : SQT1, d'avant les samples ; live : SQT3, avec le sidechain ; SQT4 : les ondes ; SQT5 : le larsen */
#define NEED(x) if (at + (x) > len) return 0
    NEED(6);
    if (b[0] != 'S' || b[1] != 'Q' || b[2] != 'T' || b[3] < '1' || b[3] > '5') return 0;
    old = b[3] == '1', live = b[3] >= '3'; if (b[3] < '5') pb = old ? PATCH_OLD : b[3] < '4' ? PATCH_MID : PATCH_WAV;
    n = b[4] | b[5] << 8, at = 6;
    if (n < 40 || n > 300) return 0;
    if (apply) seq_bpm(n);
    for (t = 0; t < SEQ_T; t++) {
        NEED(pb + 1);
        if (!patch_read(&k, b + at, pb) || b[at + pb] > 127) return 0;
        if (apply) { if (!patch_same(&k, &S.kit[t])) track_patch(&S.t[t], &k); S.kit[t] = k, S.lev[t] = b[at + pb]; }
        at += pb + 1;
    }
    for (p = 0; p < SEQ_P; p++) {
        NEED(2 + 2 * SEQ_T + 2);
        if (b[at] < 1 || b[at] > SEQ_S || b[at + 1] < 50 || b[at + 1] > 75) return 0;
        if (apply) seq_clear(p), S.p[p].plen = b[at], S.p[p].swing = b[at + 1];
        for (at += 2, t = 0; t < SEQ_T; t++, at += 2) {
            if (b[at] < 1 || b[at] > SEQ_S || b[at + 1] > 6) return 0;
            if (apply) S.p[p].len[t] = b[at], S.p[p].spd[t] = b[at + 1];
        }
        n = b[at] | b[at + 1] << 8, at += 2;
        if (n > SEQ_T * SEQ_S) return 0;
        NEED(7 * n + 2);
        for (i = 0; i < n; i++, at += 7) {
            step_t s; s.f = b[at + 2], s.note = (int8_t)b[at + 3], s.gate = b[at + 4], s.cond = b[at + 5], s.micro = (int8_t)b[at + 6];
            if (b[at] >= SEQ_T || b[at + 1] >= SEQ_S || !step_ok(&s)) return 0;
            if (apply) S.p[p].s[b[at]][b[at + 1]] = s;
        }
        n = b[at] | b[at + 1] << 8, at += 2;
        if (n > SEQ_L) return 0;
        NEED(4 * n);
        for (i = 0; i < n; i++, at += 4) {
            int id = b[at + 2]; if (old && id >= P_OLD) id = id < P_OLD + 6 ? id + P_MID - P_OLD : 255;       /* les quantites des connexions suivent les reglages */
            id = id_in(id);
            if (b[at] >= SEQ_T || b[at + 1] >= SEQ_S || !lock_ok(id, b[at + 3])) return 0;
            if (apply) seq_lock(p, b[at], b[at + 1], id, b[at + 3]);
        }
    }
    NEED(4 * SEQ_SONG);
    for (i = 0; i < SEQ_SONG; i++, at += 4) {
        int m = b[at + 2] | b[at + 3] << 8;
        if (b[at] >= SEQ_P || b[at + 1] > 99 || m > 4095) return 0;
        if (apply) seq_song_set(i, b[at], b[at + 1], m);
    }
    if (live) {
        NEED(SEQ_T + 2);
        for (t = 0; t < SEQ_T; t++) if (b[at + t] > 127) return 0;
        if (b[at + SEQ_T + 1] > 15) return 0;
    }
    if (apply) { for (t = 0; t < SEQ_T; t++) S.side[t] = live ? b[at + t] : 0; S.dmask = live ? b[at + SEQ_T] | b[at + SEQ_T + 1] << 8 : CUT0; }
    if (live) at += SEQ_T + 2;
#undef NEED
    return at == len;
}
int seq_read(int len) { if (len <= 0 || len > (int)sizeof S.buf || !parse(len, 0)) return 0; S.tk = S.ron = 0; return parse(len, 1); }

/* ---- le projet en blocs ---- */
_Static_assert(SEQ_T * SEQ_S * 5 <= SEQ_BLOB && 28 + 4 * SEQ_L <= SEQ_BLOB && 6 + SEQ_T * (PATCH_BYTES + 2) + 4 * SEQ_SONG + 2 <= SEQ_BLOB, "un bloc tient dans un secteur");
int seq_blob(int i, uint8_t *o)
{
    uint8_t *a = o; int t, k; const pat_t *q;
    if (!IN(i, SEQ_BLOBS)) return 0;
    if (!i) {
        *o++ = 'S', *o++ = 'N', *o++ = 'K', *o++ = '3', *o++ = (uint8_t)S.bpm, *o++ = (uint8_t)(S.bpm >> 8);
        for (t = 0; t < SEQ_T; t++) patch_write(&S.kit[t], o), o += PATCH_BYTES, *o++ = S.lev[t], *o++ = S.side[t];
        for (k = 0; k < SEQ_SONG; k++) *o++ = S.song[k].pat, *o++ = S.song[k].rep, *o++ = (uint8_t)S.song[k].mute, *o++ = (uint8_t)(S.song[k].mute >> 8);
        *o++ = (uint8_t)S.dmask, *o++ = (uint8_t)(S.dmask >> 8);
        return (int)(o - a);
    }
    q = &S.p[(i - 1) >> 1];
    if (i & 1) {
        for (t = 0; t < SEQ_T; t++) for (k = 0; k < SEQ_S; k++) { const step_t *s = &q->s[t][k]; *o++ = s->f, *o++ = (uint8_t)s->note, *o++ = s->gate, *o++ = s->cond, *o++ = (uint8_t)s->micro; }
        return (int)(o - a);
    }
    *o++ = q->plen, *o++ = q->swing;
    for (t = 0; t < SEQ_T; t++) *o++ = q->len[t], *o++ = q->spd[t];
    *o++ = (uint8_t)q->nl, *o++ = (uint8_t)(q->nl >> 8);
    for (k = 0; k < q->nl; k++) *o++ = q->l[k].t, *o++ = q->l[k].s, *o++ = (uint8_t)id_out(q->l[k].id), *o++ = q->l[k].v;
    return (int)(o - a);
}
static step_t step_of(const uint8_t *b) { step_t s; s.f = b[0], s.note = (int8_t)b[1], s.gate = b[2], s.cond = b[3], s.micro = (int8_t)b[4]; return s; }
int seq_unblob(int i, const uint8_t *b, int len)
{
    int t, k, n; patch_t p; pat_t *q;
    if (!IN(i, SEQ_BLOBS)) return 0;
    S.tk = S.ron = 0;
    if (!i) {
        const int pn = len > 3 && b[3] == '1' ? PATCH_MID : len > 3 && b[3] == '2' ? PATCH_WAV : PATCH_BYTES, pb = pn + 2; const uint8_t *g = b + 6 + SEQ_T * pb;                 /* SNK1 : d'avant les ondes ; SNK2 : d'avant le larsen */
        if (len != 6 + SEQ_T * pb + 4 * SEQ_SONG + 2 || b[0] != 'S' || b[1] != 'N' || b[2] != 'K' || b[3] < '1' || b[3] > '3') return 0;
        n = b[4] | b[5] << 8;
        if (n < 40 || n > 300 || g[4 * SEQ_SONG + 1] > 15) return 0;
        for (t = 0; t < SEQ_T; t++) { const uint8_t *z = b + 6 + t * pb; if (!patch_read(&p, z, pn) || z[pb - 2] > 127 || z[pb - 1] > 127) return 0; }
        for (k = 0; k < SEQ_SONG; k++) if (g[4 * k] >= SEQ_P || g[4 * k + 1] > 99 || g[4 * k + 3] > 15) return 0;
        seq_bpm(n);
        for (t = 0; t < SEQ_T; t++) { const uint8_t *z = b + 6 + t * pb; patch_read(&p, z, pn), S.kit[t] = p, track_patch(&S.t[t], &p), S.lev[t] = z[pb - 2], S.side[t] = z[pb - 1]; }
        for (k = 0; k < SEQ_SONG; k++, g += 4) S.song[k].pat = g[0], S.song[k].rep = g[1], S.song[k].mute = (uint16_t)(g[2] | g[3] << 8);
        S.dmask = g[0] | g[1] << 8;
        return 1;
    }
    q = &S.p[(i - 1) >> 1];
    if (i & 1) {
        if (len != SEQ_T * SEQ_S * 5) return 0;
        for (k = 0; k < SEQ_T * SEQ_S; k++) { step_t s = step_of(b + 5 * k); if (!step_ok(&s)) return 0; }
        for (t = 0; t < SEQ_T; t++) for (k = 0; k < SEQ_S; k++, b += 5) q->s[t][k] = step_of(b);
        return 1;
    }
    if (len < 28 || b[0] < 1 || b[0] > SEQ_S || b[1] < 50 || b[1] > 75) return 0;
    n = b[26] | b[27] << 8;
    if (n > SEQ_L || len != 28 + 4 * n) return 0;
    for (t = 0; t < SEQ_T; t++) if (b[2 + 2 * t] < 1 || b[2 + 2 * t] > SEQ_S || b[3 + 2 * t] > 6) return 0;
    for (k = 0; k < n; k++) { const uint8_t *l = b + 28 + 4 * k; if (l[0] >= SEQ_T || l[1] >= SEQ_S || !lock_ok(id_in(l[2]), l[3])) return 0; }
    q->plen = b[0], q->swing = b[1], q->nl = (uint16_t)n;
    for (t = 0; t < SEQ_T; t++) q->len[t] = b[2 + 2 * t], q->spd[t] = b[3 + 2 * t];
    for (k = 0; k < n; k++) { const uint8_t *l = b + 28 + 4 * k; q->l[k].t = l[0], q->l[k].s = l[1], q->l[k].id = (uint8_t)id_in(l[2]), q->l[k].v = l[3]; }
    return 1;
}

/* ---- la lecture ---- */
static void restore(int t)               /* les reglages verrouilles reprennent la valeur du son */
{
    run_t *r = &S.r[t]; int i;
    for (i = 0; i < LOCK_N; i++) if (r->lk[i >> 3] >> (i & 7) & 1) {
        if (i < P_N) track_set(&S.t[t], i, S.kit[t].p[i]); else track_conn(&S.t[t], i - P_N, S.kit[t].c[i - P_N]);
        r->lk[i >> 3] &= (uint8_t)~(1 << (i & 7));
    }
}
/* ---- enregistrer ---- */
static int swing(const pat_t *p, int t, int k) { return k & 1 ? (p->swing - 50) * divi(LENS[p->spd[t]], 50) : 0; }
static int where(const pat_t *p, int t, int k, int o)                            /* o unites apres la place du pas k : en 48es de pas */
{
    const int len = LENS[p->spd[t]]; int x;
    o -= swing(p, t, k), x = divi((o < 0 ? -o : o) * 48 + len / 2, len);
    return o < 0 ? -x : x;
}
static int mag(int x) { return x < 0 ? -x : x; }
static void unlock(pat_t *p, int t, int s) { int i; for (i = p->nl; i-- > 0;) if (p->l[i].t == t && (s < 0 || p->l[i].s == s)) p->l[i] = p->l[--p->nl]; }
void seq_hand(int t, int on)
{
    if (!IN(t, SEQ_T)) return;
    if (on) S.r[t].held = 0, S.r[t].rleft = 0; else if (!S.r[t].held) track_off(&S.t[t]);
}
void seq_rec_end(int tied)
{
    pat_t *p = &S.p[S.rp]; const int t = S.rt; int len, d, g, k; step_t *s, c;
    if (!S.ron) return;
    S.ron = 0, s = &p->s[t][S.rk], len = LENS[p->spd[t]], d = gap(S.rat, S.now);
    if (!(s->f & SF_ON)) return;
    if (d < 0 || d > SEQ_S * len) d = SEQ_S * len;
    g = divi(d + (tied ? len / 8 - 1 : len / 16), len / 8), g = g < 1 ? 1 : g;
    s->gate = (uint8_t)(g > 128 ? 128 : g), c = *s, c.f = SF_ON | SF_SLIDE;
    if (S.tk == 1 && S.tt == t && S.kit[t].engine == ENG_SINE4) for (k = S.rk + 16; (g -= 128) > 0 && k < SEQ_S; k += 16) {          /* plus d'une mesure : elle continue sans refrapper */
        c.gate = (uint8_t)(g > 128 ? 128 : g), p->s[t][k] = c;
        if (k >= p->len[t]) p->len[t] = (uint8_t)((k | 15) + 1);
    }
}
static void take_open(int t)
{
    pat_t *p = &S.p[S.cur]; run_t *r = &S.r[t]; int s;
    restore(t), unlock(p, t, -1);
    for (s = 0; s < SEQ_S; s++) p->s[t][s] = EMPTY;
    S.tk = 1, S.tt = t, S.tp = S.cur, S.t0 = S.now, S.tlast = -1, p->len[t] = S.mode ? SEQ_S : 16;
    if (!S.mode) return;
    if (gap(S.now, r->next) < LENS[p->spd[t]] / 2) r->step &= 15; else r->play &= 15, r->step = r->play + 1;             /* elle garde sa place dans la mesure */
}
static void take_close(void)
{
    pat_t *p = &S.p[S.tp]; run_t *r = &S.r[S.tt]; int s, a, n = 16;
    if (S.tk != 1) return;
    seq_rec_end(0), S.tk = 2;
    for (s = 0; s < SEQ_S; s++) if (p->s[S.tt][s].f & SF_ON) {                   /* des mesures entieres ; la derniere note peut deborder d'un temps */
        a = divi(s * 8 + p->s[S.tt][s].gate + 95, 128) * 16;
        if (a < (s | 15) + 1) a = (s | 15) + 1;
        if (a > n) n = a > SEQ_S ? SEQ_S : a;
    }
    p->len[S.tt] = (uint8_t)n;
    a = divi(n * divi(LENS[p->spd[S.tt]], STEP / 6) + 5, 6), a = a > SEQ_S ? SEQ_S : a;
    if (p->plen < a) p->plen = (uint8_t)a;
    if (S.mode && S.cur == S.tp) { while (r->step >= n) r->step -= n; r->iter = 0; }
}
int seq_take(int k) { if (k == 0 || k == 1) take_close(); if (!k) S.tk = S.ron = 0; return S.tk; }
int seq_rec(int t, int note, int acc)
{
    run_t *r; pat_t *p; int k, m, n, len, u;
    if (!IN(t, SEQ_T) || note < -36 || note > 60) return -1;
    seq_rec_end(1);
    if (S.tk == 1 && (S.tt != t || S.tp != S.cur)) take_close(), S.tk = 0;
    if (!S.mode || t >= SEQ_MEL) { if (S.tk == 2) return -1; if (!S.tk) take_open(t); }
    r = &S.r[t], p = &S.p[S.cur], len = LENS[p->spd[t]];
    if (!S.mode) {
        u = gap(S.t0, S.now), k = divi(u, len);
        m = where(p, t, k, u - k * len), n = where(p, t, k + 1, u - (k + 1) * len);
        if (mag(n) < mag(m)) k++, m = n;
        if (k <= S.tlast) k = S.tlast + 1, m = where(p, t, k, u - k * len);      /* un pas ne porte qu'une note : la suivante se serre contre lui */
        if (k >= SEQ_S) { take_close(); return -1; }
        if (k >= p->len[t]) p->len[t] = (uint8_t)((k | 15) + 1);
        S.tlast = k;
    } else {
        if (r->step >= p->len[t]) r->step = 0;
        u = gap(S.now, r->next), k = r->step, m = where(p, t, k, -u), n = where(p, t, r->play, len - u);
        if (mag(n) < mag(m) && r->play < p->len[t] && !(S.rt == t && S.rk == r->play && S.rp == S.cur && gap(S.rat, S.now) < len)) k = r->play, m = n;
        else r->skip = 1;                /* le pas a venir : il ne rejouera pas la note */
    }
    restore(t), unlock(p, t, k), p->s[t][k] = EMPTY;
    p->s[t][k].f = (uint8_t)(SF_ON | (acc ? SF_ACC : 0)), p->s[t][k].note = (int8_t)note, p->s[t][k].micro = (int8_t)(m < -23 ? -23 : m > 23 ? 23 : m);
    S.rt = t, S.rk = k, S.rp = S.cur, S.rat = S.now, S.ron = 1;
    return k;
}
static void restart(clk_t at)
{
    int t;
    take_close(), S.start = at;
    for (t = 0; t < SEQ_T; t++) S.r[t].next = at, S.r[t].step = S.r[t].iter = S.r[t].rleft = 0, S.r[t].skip = 0, restore(t);
}
static void silence(void) { int t; take_close(), live_reset(); for (t = 0; t < SEQ_T; t++) track_choke(&S.t[t]), S.r[t].held = 0, S.r[t].rleft = 0, restore(t); }
void seq_play(int mode, int line)
{
    int i;
    if (mode < 0 || mode > 2) return;
    if (mode == 2) { S.line = IN(line, SEQ_SONG) ? line : 0, S.rep = 0; if (!S.song[S.line].rep) mode = 0; else S.cur = S.want = S.song[S.line].pat; }
    if (!mode) { S.mode = 0, silence(); return; }
    if (mode == 1) S.cur = S.want;
    if (!S.mode) for (i = 0; i < SEQ_T; i++) S.r[i].g = (float)(S.lev[i] * S.lev[i]) / (127 * 127);
    S.mode = mode, S.seed = S.seed0;
    for (i = 0; i < SEQ_T; i++) S.r[i].hits = 0, mod_restart(&S.t[i].m);
    live_reset(), restart(S.now);
}
void seq_select(int p) { if (IN(p, SEQ_P)) { S.want = p; if (!S.mode) S.cur = p; } }
void seq_mute(int m) { S.mute = S.mwant = m & 4095, S.mpend = 0; }
/* ---- les gestes du live ---- */
static clk_t next_bar(void)              /* la prochaine mesure, comptee depuis le debut du pattern, ou la fin du pattern */
{
    const int len = S.p[S.cur].plen * STEP; clk_t b = S.start + 16u * STEP * (clk_t)(divi(gap(S.start, S.now), 16 * STEP) + 1), e = S.start + (clk_t)len;
    while (gap(S.now, e) <= 0) e += (clk_t)len;
    return gap(b, e) > 0 ? b : e;
}
void live_mute(int m, int bar)
{
    if (!bar || !S.mode) { seq_mute(m); return; }
    S.mwant = m & 4095, S.mpend = 1, S.mat = next_bar();
}
void live_drop(int n, int rise)
{
    if (!S.mode || (n && n != 1 && n != 2 && n != 4 && n != 8)) return;
    if (!n) { if (S.drop == 1) S.drop = 0; else if (S.drop == 2) { clk_t b = next_bar(); if (gap(b, S.dto) > 0) S.dto = b; } return; }
    if (S.drop != 2) S.drop = 1, S.dfrom = next_bar(), S.drise = rise != 0, S.dto = S.dfrom + 16u * STEP * (clk_t)n;
    else S.dto = next_bar() + 16u * STEP * (clk_t)n;
}
void live_stutter(int d)
{
    float n = 4.0f * STEP / (float)S.bpm; int k;
    if (!IN(d, 5)) return;
    for (k = 0; k < d; k++) n *= .5f;
    while (n > STUT_MAX) n *= .5f;        /* tempo lent : la tranche raccourcit pour tenir */
    fx_stutter(&S.fx, d ? (int)(n + .5f) : 0);
    if (S.fx.st == 1) S.stat = S.start + STEP * (clk_t)(divi(gap(S.start, S.now), STEP) + 1);
}
void live_filter(int v) { v = v < 0 ? 0 : v > 127 ? 127 : v, S.fx.dj = v < 64 ? (v - 64) / 64.0f : (v - 64) / 63.0f; }
static int left(clk_t c) { int d = gap(S.now, c), n = d < 0 ? 0 : divi(d, STEP); return d < 0 ? 0 : n + (d - n * STEP > STEP / 1000); }
int live_now(int k)
{
    return k == LN_DROP ? S.drop : k == LN_LEFT ? (S.drop ? left(S.drop == 1 ? S.dfrom : S.dto) : 0) : k == LN_MUTE ? S.mute : k == LN_STUT ? S.fx.st : k == LN_WANT ? S.mwant : 0;
}
void seq_fill(int on) { S.fill = on != 0; }
int seq_mode(void) { return S.mode; }
int seq_now(int k)
{
    if (IN(k, SEQ_T)) return S.mode ? S.r[k].play : -1;
    return k == 12 ? S.cur : k == 13 ? (S.mode == 2 ? S.line : -1) : k == 14 ? S.rep : S.want;
}
int seq_hits(int t) { return S.r[t].hits; }
long seq_last(int t) { return S.r[t].last; }
void seq_kick(void) { S.kf = S.kb = S.sk = 1; }

static int off(int t) { return ((S.mode == 2 ? S.song[S.line].mute : 0) | S.mute) >> t & 1; }
static int muted(int t) { return off(t) || (S.drop == 2 && (S.dmask >> t & 1 || (S.drise && t == 2))); }         /* pendant la montee, la caisse fait le roulement */
static int allowed(int c, int iter)
{
    int neg = 0, b;
    if (!c) return 1;
    if (c < 100) { nz(&S.seed); b = (int)(S.seed >> 7); return b - divi(b, 100) * 100 < c; }
    if (c == C_FIRST || c == C_NFIRST) return (iter == 0) == (c == C_FIRST);
    if (c == C_FILL || c == C_NFILL) return S.fill == (c == C_FILL);
    if (c >= C_NAB) neg = 1, c -= C_NAB; else c -= C_AB;
    for (b = 2; c >= b; b++) c -= b;     /* 2 valeurs pour B = 2, 3 pour B = 3... */
    return (iter % b == c) != neg;
}
static void hit(int t, int slide)
{
    run_t *r = &S.r[t];
    track_on(&S.t[t], r->note, r->vel, slide);
    if (t < 2 || S.t[t].s.t.engine == ENG_KICK) seq_kick();                 /* un kick importe creuse aussi les autres pistes */
    r->hits++, r->last = (long)S.pos;
}
static void until(int *stop, clk_t c) { int d = gap(S.now, c); if (d < *stop) *stop = d; }
static int due(clk_t c) { return gap(S.now, c) <= S.bpm / 2; }                   /* a une demi-trame pres */
static int micro(const pat_t *p, int t, int k) { int len = LENS[p->spd[t]]; return divi(p->s[t][k].micro * len, 48) + (k & 1 ? (p->swing - 50) * divi(len, 50) : 0); }
static int event(int t, int last, clk_t end, clk_t *e)                           /* la date du prochain pas de la piste ; 0 : aucun */
{
    const pat_t *p = &S.p[S.cur]; run_t *r = &S.r[t];
    if (r->step >= p->len[t]) r->step = 0, r->iter++;
    if (last && gap(end, r->next) >= 0) return 0;                                /* le pattern change avant */
    *e = r->next + (clk_t)micro(p, t, r->step);
    return 1;
}
static void play_step(int t, clk_t when)
{
    const pat_t *p = &S.p[S.cur]; run_t *r = &S.r[t]; const int k = r->step, nk = (k + 1) % p->len[t]; const step_t *s = &p->s[t][k], *nx = &p->s[t][nk];
    const int len = LENS[p->spd[t]], skip = r->skip; float g; int i, first = 1;
    r->play = (uint8_t)k, r->skip = 0;
    if (((s->f & SF_ON) || p->nl) && allowed(s->cond, r->iter)) {
        if (s->f & SF_ON) restore(t), first = 0;
        for (i = 0; i < p->nl; i++) {
            const lock_t *l = &p->l[i];
            if (l->t != t || l->s != k) continue;
            if (first) restore(t), first = 0;
            if (l->id < P_N) track_set(&S.t[t], l->id, l->v); else { conn_t c = S.kit[t].c[l->id - P_N]; c.amt = (int8_t)(l->v - 100), track_conn(&S.t[t], l->id - P_N, c); }
            r->lk[l->id >> 3] |= (uint8_t)(1 << (l->id & 7));
        }
        if ((s->f & SF_ON) && !muted(t) && !skip) {
            int n = s->f >> 3;
            r->note = patch_root(&S.kit[t]) + s->note, r->vel = s->f & SF_ACC ? 1 : .6f;
            hit(t, s->f & SF_SLIDE);
            r->rleft = n > 1 ? n - 1 : 0, r->rlen = len / (n > 1 ? n : 1), r->rnext = when + (clk_t)r->rlen;
            g = s->gate / 8.0f;
            if (n > 1) g = .6f / n;
            else if ((nx->f & (SF_ON | SF_SLIDE)) == (SF_ON | SF_SLIDE)) {       /* tenue jusqu'au glisse, meme s'il ne vient pas */
                float d = 1.02f + (float)(micro(p, t, nk) - micro(p, t, k)) / (float)len;
                if (d > g) g = d;
            }
            r->off = when + (clk_t)(int)(g * (float)len), r->held = 1;
        }
    }
    r->next += (clk_t)len, r->step++;
    if (r->step >= p->len[t]) { r->step = 0, r->iter++; if (S.tk == 1 && S.tt == t) take_close(); }            /* 64 pas : la prise est pleine */
}
static void live_clock(int *stop)        /* ce qui tombe maintenant, et quand revenir */
{
    int t;
    if (S.mpend) { if (due(S.mat)) S.mute = S.mwant, S.mpend = 0; else until(stop, S.mat); }
    if (S.fx.st == 1) { if (due(S.stat)) fx_capture(&S.fx); else until(stop, S.stat); }
    if (S.drop == 1) {
        if (!due(S.dfrom)) { until(stop, S.dfrom); return; }
        S.drop = 2, S.roll = S.dfrom;
        for (t = 0; t < SEQ_T; t++) if (muted(t)) S.r[t].rleft = 0;
    }
    if (S.drop != 2) return;
    if (due(S.dto)) { S.drop = 0; if (S.drise) S.fx.imp = 1; return; }
    until(stop, S.dto);
    if (!S.drise) return;
    if (!due(S.dto - 2 * STEP)) until(stop, S.dto - 2 * STEP);
    while (gap(S.roll, S.dto) > 2 * STEP + STEP / 1000 && due(S.roll)) {          /* de plus en plus serre, fort et aigu */
        float p = (float)gap(S.dfrom, S.roll) / (float)gap(S.dfrom, S.dto); run_t *r = &S.r[2]; int d = p < .4999f ? 4 * STEP : p < .7499f ? 2 * STEP : p < .8749f ? STEP : STEP / 2;
        if (!off(2)) restore(2), r->note = patch_root(&S.kit[2]) + 7 * p, r->vel = .35f + .55f * p, r->rleft = 0, hit(2, 0), r->off = S.roll + (clk_t)(d / 2), r->held = 1;
        S.roll += (clk_t)d;
    }
    if (gap(S.roll, S.dto) > 2 * STEP + STEP / 1000) until(stop, S.roll);
}
static int leaving(void) { return S.mode == 2 ? S.rep + 1 >= S.song[S.line].rep : S.want != S.cur; }
static void turn(void)                   /* la fin du pattern : il recommence, ou le suivant demarre */
{
    clk_t at = S.start + (clk_t)(S.p[S.cur].plen * STEP);
    if (!leaving()) { S.start = at; if (S.mode == 2) S.rep++; return; }
    if (S.mode == 2) {
        if (++S.line >= SEQ_SONG || !S.song[S.line].rep) { S.mode = 0, S.line = S.rep = 0, silence(); return; }
        S.rep = 0, S.cur = S.want = S.song[S.line].pat;
    } else S.cur = S.want;
    restart(gap(at, S.now) > STEP ? S.now : at);        /* le pattern a pu etre raccourci sous nos pieds */
}

/* un morceau de MORC trames au plus, partage entre deux coeurs : chacun ses pistes et son tampon. Plus il est long, moins souvent
 * tout le code repasse par le cache de la flash ; ce qui se decide toutes les 16 trames se decide encore la : h est la limite */
enum { MORC = 32 };
int (*seq_two)(void (*fn)(uint32_t), uint32_t arg);
int (*seq_join)(void);
uint32_t (*seq_ticks)(void);
int seq_eco;
static struct { int n, h; uint16_t cost[SEQ_T]; float kb[2], duck[MORC], o[2][4 * MORC]; work_t w[2]; } J;           /* gauche, droite, ce qui part dans l'echo, puis dans la reverb ; la place de travail de chaque coeur */
static void voices(int core, uint32_t mask)
{
    static const float NUL[2]; float a[MORC], b[MORC], *o = J.o[core]; int t, k, i, n; uint32_t was_t = seq_ticks ? seq_ticks() : 0;
    for (k = 0; k < 4 * MORC; k++) o[k] = 0;
    for (t = 0; t < SEQ_T; t++) if (mask >> t & 1) {
        float ec = S.r[t].ec, et = S.t[t].s.v[P_ECHO], g = S.r[t].g, to = (float)(S.lev[t] * S.lev[t]) / (127 * 127); const int kick = S.t[t].s.t.engine == ENG_KICK, was = S.t[t].still;
        track_render_w(&S.t[t], a, b, J.n, (float)S.bpm, t < 2 || kick ? NUL : J.kb, J.h, &J.w[core]), n = J.n;
        if (S.side[t] && t > 1 && !kick) { float c = S.side[t] / 127.0f; for (k = 0; k < n; k++) a[k] *= 1 - c * J.duck[k], b[k] *= 1 - c * J.duck[k]; }
        if (was && S.t[t].still) { if (g + .002f * (to - g) != g) for (k = 0; k < n; k++) g += .002f * (to - g); }
        else for (k = 0; k < n; k++) g += .002f * (to - g), o[k] += a[k] * g, o[MORC + k] += b[k] * g;
        for (i = 0; i < J.n; i = n) { n = i < J.h ? J.h : J.n; if (et > 0 || ec > 1e-4f) for (k = i; k < n; k++) ec += .002f * (et - ec), o[2 * MORC + k] += .5f * (a[k] + b[k]) * g * ec; else ec = 0; }
        S.r[t].ec = ec;
        ec = S.r[t].rc, et = seq_eco > 1 ? 0 : S.t[t].s.v[P_REV];
        for (i = 0; i < J.n; i = n) { n = i < J.h ? J.h : J.n; if (et > 0 || ec > 1e-4f) for (k = i; k < n; k++) ec += .002f * (et - ec), o[3 * MORC + k] += .5f * (a[k] + b[k]) * g * ec; else ec = 0; }
        S.r[t].rc = ec;
        S.r[t].g = g;
        if (seq_ticks) { const uint32_t now = seq_ticks(), c = now - was_t; was_t = now; if (n == MORC && c < 4096 && !was) J.cost[t] = (uint16_t)(J.cost[t] + ((int)(16 * c) - J.cost[t]) / 8); }
    }
}
static void second(uint32_t mask) { voices(1, mask); }
static void lent(void)                   /* l'effet se regle toutes les 16 trames */
{
    int up = S.drop == 2 && S.drise;
    fx_tick(&S.fx, up ? clampf((float)gap(S.dfrom, S.now) / (float)gap(S.dfrom, S.dto), 0, 1) : -1, up && due(S.dto - 2 * STEP));
}
static void all_voices(void)
{
    static const uint8_t COST[ENG_N] = {13, 12, 7, 10, 7};                       /* mesures, en gros */
    uint32_t m[2] = {0, 0}, left = 4095; int w[2] = {0, 0}, v[SEQ_T], t, k, c, i, best;
    if (!seq_two) { voices(0, 4095); return; }
    if (seq_ticks) for (t = 0; t < SEQ_T; t++) v[t] = S.t[t].still ? 400 : J.cost[t] ? J.cost[t] : 8000;                     /* muette : a peu pres rien ; jamais mesuree : une moyenne */
    if (seq_ticks) for (i = 0; i < SEQ_T; i++) {                                 /* la plus lourde d'abord, au moins charge */
        for (t = 0, best = -1; t < SEQ_T; t++) if (left >> t & 1 && (best < 0 || v[t] > v[best])) best = t;
        left &= ~(1u << best), c = w[1] < w[0], m[c] |= 1u << best, w[c] += v[best];
    } else for (t = 0; t < SEQ_T; t++) k = S.t[t].still ? 1 : COST[S.t[t].s.t.engine] + (S.t[t].la.on ? 6 : 0) + (S.t[t].w.on ? 3 : 0), c = w[1] < w[0], m[c] |= 1u << t, w[c] += k;
    if (w[1] < 10 || !seq_two(second, m[1])) { voices(0, 4095); return; }
    voices(0, m[0]);
    if (seq_join()) voices(1, m[1]);     /* le second coeur a lache : on fait sa part */
    for (k = 0; k < 4 * MORC; k++) J.o[0][k] += J.o[1][k];
}

float *seq_render(int n)
{
    int i, j, t, at;
    n = n < 0 ? 0 : n > SEQ_MAX ? SEQ_MAX : n;
    for (i = 0; i < 2 * SEQ_MAX; i++) S.out[i] = 0;
    for (at = 0; at < n; at += j) {      /* par morceaux, d'un evenement au suivant */
        int stop = (MORC - (int)(S.pos & (MORC - 1))) * S.bpm;                             /* en unites, a partir de maintenant */
        if (!(S.pos & 15)) S.kb = S.kf;
        while (S.mode && due(S.start + (clk_t)(S.p[S.cur].plen * STEP))) turn();
        live_clock(&stop);
        if (!(S.pos & 15)) lent();
        if (S.mode) {
            clk_t end = S.start + (clk_t)(S.p[S.cur].plen * STEP), e; int last = leaving(), next;
            until(&stop, end);
            for (t = 0; t < SEQ_T; t++) {
                run_t *r = &S.r[t]; int guard = 0;
                while (r->rleft && due(r->rnext)) hit(t, 0), r->rleft--, r->off = r->rnext + (clk_t)divi(r->rlen * 3, 5), r->held = 1, r->rnext += (clk_t)r->rlen;
                while ((next = event(t, last, end, &e)) && due(e) && guard++ < 4) play_step(t, gap(S.now, e) < 0 ? S.now : e);
                if (next) until(&stop, e);
                if (r->rleft) until(&stop, r->rnext);
            }
        }
        for (t = 0; t < SEQ_T; t++) {
            run_t *r = &S.r[t];
            if (!r->held) continue;
            if (due(r->off)) track_off(&S.t[t]), r->held = 0; else until(&stop, r->off);
        }
        j = (2 * stop + S.bpm - 1) / (2 * S.bpm);                                /* la premiere trame a moins d'une demi-trame */
        if (j < 1) j = 1;
        if (j > n - at) j = n - at;
        if (seq_eco) track_large = track_large > .01f ? track_large - .01f : 0; else if (track_large < 1) track_large = track_large < .99f ? track_large + .01f : 1;
        J.n = j, J.h = 16 - (int)(S.pos & 15), J.kb[0] = J.kb[1] = S.kb;
        if (J.h > j) J.h = j;
        for (i = 0; i < j; i++) { if (i == J.h) S.kb = J.kb[1] = S.kf; S.sg += .02f * (S.sk * (2 - S.sk) - S.sg), J.duck[i] = S.sg, S.sk *= S.sd, S.kf *= S.kd; }
        all_voices();
        for (i = 0; i < j; i++) S.out[at + i] = J.o[0][i], S.out[at + n + i] = J.o[0][MORC + i];
        for (i = 0; i < j; i = t) t = i < J.h ? J.h : j, echo_run(&S.echo, J.o[0] + 2 * MORC + i, S.out + at + i, S.out + at + n + i, t - i, echo_len(S.bpm));
        for (i = 0; i < j; i = t) t = i < J.h ? J.h : j, reverb_run(&S.rev, J.o[0] + 3 * MORC + i, J.duck + i, S.out + at + i, S.out + at + n + i, t - i);
        for (i = 0; i < j; i = t) {
            t = i < J.h ? J.h : j;
            if (i) lent();
            fx_run(&S.fx, S.out + at + i, S.out + at + n + i, t - i), S.pos += (uint32_t)(t - i), S.now += (clk_t)((t - i) * S.bpm);
        }
    }
    if (S.tk == 1 && !S.mode && gap(S.t0, S.now) > SEQ_S * LENS[S.p[S.tp].spd[S.tt]]) take_close();
    for (i = 0; i < 2 * n; i++) S.out[i] = softlim(S.out[i]);
    return S.out;
}