/* SPDX-License-Identifier: MPL-2.0 */
#include "lab.h"
#include "echo.h"
#include "reverb.h"

/* un caractere par pas : . silence, - la note continue, 0-9 a b c : demi-tons, A-M : les memes en glissant, x X : frappe */
static const char *const RYTHMES[4][4] = {
    {"x...x...x...x...", "x...x...x...x.x.", "x..x..x.x..x..x.", "x...x...x.x.xxxx"},       /* kick */
    {"..0...0...0...0.", ".000.000.003.050", "0.3.0.5-0.c.A-3.", "0-------3---5---"},       /* basse */
    {"0..0..3.0..0..5.", "0.0c0.0a0.0c0.37", "0-3-H-F-0-3-M---", "0---------------"},       /* lead */
    {"....x.......x...", "..x..x..x..x..x.", "x.xxx.xxx.xxx.xx", "x...............",},      /* percussion, caisse */
};
static struct {
    track_t t, ref;
    int on, bpm, refkick, pat, step, live, sel, seq;             /* sel : piste reglee, -1 pour le son du labo ; seq : lab_render rend le sequenceur */
    struct { int8_t n; uint8_t f; } mel[16];
    double next, off, pos;               /* en trames ; off : fin de la note du rythme, -1 si aucune */
    float kf, kd;
    float out[2 * LAB_MAX];
    uint8_t buf[PATCH_BYTES];
    echo_t echo;
    reverb_t rev;
    char json[20480];
    int jn;
} L;

static int kind(void) { return L.t.s.t.engine == ENG_KICK ? 0 : L.t.s.t.engine != ENG_SINE4 ? 3 : L.t.s.t.family == F_BASS ? 1 : 2; }
static float root(void) { return patch_root(&L.t.s.t); }
static track_t *cur(void) { return L.sel < 0 ? &L.t : seq_track(L.sel); }
/* une piste garde a part le son de base : les verrous ne changent que ce qui joue */
static const patch_t *base(void) { return L.sel < 0 ? &L.t.s.t : seq_kit(L.sel); }
static void load(const patch_t *p) { patch_t q = *p; if (L.sel >= 0) *seq_kit(L.sel) = q; track_patch(cur(), &q); }
void lab_sel(int t) { L.sel = t < 0 || t >= SEQ_T ? -1 : t; }
void lab_mode(int seq) { L.seq = seq != 0; }
void lab_init(uint32_t seed)
{
    patch_t p; int i;
    for (i = 0; i < 16; i++) L.mel[i].n = 0, L.mel[i].f = 0;
    track_init(&L.t, seed), track_init(&L.ref, seed + 1);
    preset_get(F_HARDTEK, &p), track_patch(&L.ref, &p);
    preset_get(0, &p), track_patch(&L.t, &p);
    seq_init(seed), echo_init(&L.echo), reverb_init(&L.rev), L.sel = -1, L.seq = 0;
    L.on = L.refkick = L.pat = L.step = L.live = 0, L.bpm = 175;
    L.next = L.pos = 0, L.off = -1;
    L.kf = 0, L.kd = p2(-9.97f / (.3f * SR));
}
int lab_preset_count(void) { return PRESET_N; }
const char *lab_preset_name(int i) { static patch_t p; return preset_get(i, &p) ? p.name : ""; }
int lab_preset_family(int i) { patch_t p; return preset_get(i, &p) ? p.family : -1; }
void lab_load(int i) { patch_t p; if (preset_get(i, &p)) load(&p); }
void lab_sample(int i) { patch_t p; const smp_slot_t *s = smp_slot(i); if (s && s->n) patch_sample(&p, i, s->name), load(&p); }
void lab_random(uint32_t seed) { patch_t p = *base(); patch_random(&p, seed), load(&p); }
void lab_set(int id, int v)
{
    if (id < 0 || id >= P_N) return;
    if (L.sel >= 0) seq_kit(L.sel)->p[id] = (uint8_t)(v < 0 ? 0 : v > param_max(id) ? param_max(id) : v);
    track_set(cur(), id, v);
}
int lab_get(int id) { return id >= 0 && id < P_N ? base()->p[id] : 0; }
float lab_real(int id) { return id >= 0 && id < P_N ? cur()->s.v[id] : 0; }
float lab_value(int id, int v)
{
    static sound_t s;
    if (id < 0 || id >= P_N) return 0;
    sound_load(&s, base()), sound_set(&s, id, v);
    return s.v[id];
}
void lab_conn(int i, int src, int dst, int amt)
{
    conn_t c;
    if (src < 0 || src >= SRC_N || dst < 0 || dst >= DST_N || amt < -100 || amt > 100) return;
    c.src = (uint8_t)src, c.dst = (uint8_t)dst, c.amt = (int8_t)amt;
    if (i < 0 || i > 5) return;
    if (L.sel >= 0) seq_kit(L.sel)->c[i] = c;
    track_conn(cur(), i, c);
}
int lab_conn_get(int i, int f) { const conn_t *c = &base()->c[i]; return i < 0 || i > 5 ? 0 : f == 0 ? c->src : f == 1 ? c->dst : c->amt; }
int lab_engine(void) { return base()->engine; }
int lab_family(void) { return base()->family; }
void lab_note(int note, int vel)
{
    if (lab_engine() == ENG_KICK || L.sel == 0 || L.sel == 1) { L.kf = 1; if (L.sel >= 0) seq_kick(); }
    track_on(cur(), clampf((float)note, 0, 127), clampf((float)vel / 127, 0, 1), L.live);
    L.live = 1, L.off = -1;
}
void lab_off(void) { if (L.live) track_off(cur()); L.live = 0; }
void lab_play(int on, int bpm, int refkick, int pat)
{
    if (on && !L.on) L.step = 0, L.next = L.pos, mod_restart(&L.t.m), mod_restart(&L.ref.m);
    if (!on && L.on && !L.live) track_off(&L.t), L.off = -1;
    L.on = on != 0, L.bpm = bpm < 40 ? 40 : bpm > 300 ? 300 : bpm, L.refkick = refkick != 0, L.pat = pat < 0 || pat > 4 ? 0 : pat;
}
void lab_mel(int i, int note, int flags)
{
    if (i < 0 || i > 15 || note < -24 || note > 48 || flags < 0 || flags > 7) return;
    L.mel[i].n = (int8_t)note, L.mel[i].f = (uint8_t)flags;
}
int lab_step(void) { return L.on && L.step ? (L.step - 1) & 15 : -1; }
static void mel_step(int k, double len)
{
    int f = L.mel[k].f, nx = L.mel[(k + 1) & 15].f;
    if (!(f & 1)) { if (!L.live) track_off(&L.t); return; }
    track_on(&L.t, root() + (float)L.mel[k].n, f & 2 ? 1 : .55f, f & 4), L.live = 0;
    if (!kind()) L.kf = 1;
    L.off = (nx & 5) == 5 ? -1 : L.next + .6 * len;      /* tenue jusqu'au glisse */
}
static void step(void)
{
    const char *r = RYTHMES[kind()][L.pat & 3];
    int k = L.step & 15, c = L.pat == 4 ? '.' : r[k], nx = r[(k + 1) & 15];
    double len = SR * 15.0 / L.bpm;
    if (L.refkick && kind() && !(k & 3)) track_on(&L.ref, 31, 1, 0), L.kf = 1;
    if (L.pat == 4) mel_step(k, len);
    else if (c == '.' && !L.live) track_off(&L.t);        /* rien ne reste coince si le rythme change */
    if (c == 'x') { track_on(&L.t, root(), 1, 0); if (!kind()) L.kf = 1; }
    else if (c != '.' && c != '-') {
        int slide = c >= 'A' && c <= 'M', n = slide ? c - 'A' : c >= 'a' ? c - 'a' + 10 : c - '0';
        track_on(&L.t, root() + (float)n, k & 3 ? .75f : 1, slide);
        L.live = 0;
    }
    if (c != '.' && c != 'x') L.off = nx == '-' || (nx >= 'A' && nx <= 'M') ? -1 : L.next + .7 * len;
    L.next += len, L.step++;
}
float *lab_render(int n)
{
    int i;
    n = n < 0 ? 0 : n > LAB_MAX ? LAB_MAX : n;
    if (L.seq) return seq_render(n);
    for (i = 0; i < n; i++) {
        float l, r, a, b;
        if (L.on && L.pos >= L.next - .5) step();
        if (L.off >= 0 && L.pos >= L.off) track_off(&L.t), L.off = -1;
        track_render(&L.t, &l, &r, 1, (float)L.bpm, L.kf);
        track_render(&L.ref, &a, &b, 1, (float)L.bpm, 0);
        {   const float z = 0, e = .5f * (l + r) * L.t.s.v[P_ECHO], v = .5f * (l + r) * L.t.s.v[P_REV];
            echo_run(&L.echo, &e, &l, &r, 1, echo_len(L.bpm)), reverb_run(&L.rev, &v, &z, &l, &r, 1);
        }
        L.out[i] = softlim(l + a), L.out[i + n] = softlim(r + b);
        L.kf *= L.kd, L.pos += 1;
    }
    return L.out;
}
float lab_kick(void) { return L.kf; }
uint8_t *lab_buffer(void) { return L.buf; }
uint8_t *lab_patch(void) { patch_write(base(), L.buf); return L.buf; }
int lab_patch_load(int len) { patch_t p; if (!patch_read(&p, L.buf, len)) return 0; load(&p); return 1; }

/* ---- la liste des reglages, pour la page ---- */
static void put(const char *s) { while (*s && L.jn < (int)sizeof L.json - 1) L.json[L.jn++] = *s++; L.json[L.jn] = 0; }
static void num(int v) { char b[12]; int i = 11; unsigned u = v < 0 ? 0u - (unsigned)v : (unsigned)v; b[11] = 0; do b[--i] = (char)('0' + u % 10), u /= 10; while (u); if (v < 0) b[--i] = '-'; put(b + i); }
static void str(const char *s) { put("\""), put(s), put("\""); }
static void list(const char *key, const char *const *a, int n) { int i; put(",\""), put(key), put("\":["); for (i = 0; i < n; i++) { if (i) put(","); str(a[i]); } put("]"); }
const char *lab_params_json(void)
{
    static const char *const ONDES[5] = {"SINUS", "TRIANGLE", "RAMPE", "CARRÉ", "HASARD"}, *const DISTOS[4] = {"DRIVE", "DISTO", "FUZZ", "FOLD"}, *const TR[6] = {"1", "2", "4", "8", "16", "32"}, *const LECT[3] = {"UNE FOIS", "TENU", "BOUCLE"}, *const NON[2] = {"NON", "OUI"},
        *const CALES[11] = {"LIBRE", "16 MES", "8 MES", "4 MES", "2 MES", "1 MES", "1/2", "1/4", "1/8", "1/16", "1/32"};
    int i, j;
    L.jn = 0, put("{\"params\":[");
    for (i = 0; i < P_N; i++) {
        const param_t *q = &PARAMS[i];
        if (i) put(",");
        put("{\"id\":"), str(q->id), put(",\"label\":"), str(q->label), put(",\"unit\":"), str(q->unit);
        put(",\"def\":"), num(q->def), put(",\"max\":"), num(param_max(i)), put(",\"eng\":"), num(q->engines);
        if (i == P_L1WAVE || i == P_L2WAVE) list("choix", ONDES, 5);
        else if (i == P_L1SYNC || i == P_L2SYNC) list("choix", CALES, 11);
        else if (i == P_DTYPE) list("choix", DISTOS, 4);
        else if (i == P_FTYPE) list("choix", FT_NAMES, FT_N);
        else if (i == P_SLICES) list("choix", TR, 6);
        else if (i == P_SMODE) list("choix", LECT, 3);
        else if (i >= P_W1 && i <= P_W4) list("choix", WAVE_NAMES, W_N);
        else if (q->steps == 2) list("choix", NON, 2);
        put("}");
    }
    put("],\"base\":{\"s1\":"), num(P_S1), put(",\"parSinus\":"), num(O_N), put(",\"cablage\":"), num(P_ALGO), put(",\"octets\":"), num(PATCH_BYTES), put("}");
    list("pistes", SEQ_TRACKS, SEQ_T), list("sources", SRC_NAMES, SRC_N), list("destinations", DST_NAMES, DST_N), list("familles", FAM_NAMES, F_N), list("moteurs", ENG_NAMES, ENG_N);
    put(",\"cablages\":[");
    for (i = 0; i < 8; i++) {
        put(i ? ",[" : "[");
        for (j = 0; j < 4; j++) num(ALGOS[i].mod[j]), put(",");
        num(ALGOS[i].out), put(","), num(ALGOS[i].ring), put("]");
    }
    put("]}");
    return L.json;
}
