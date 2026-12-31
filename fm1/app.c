/* SPDX-License-Identifier: MPL-2.0 */
/* SINETEK sur la FM-1 : l'ecran, les touches, les potards et la sauvegarde. Le son est dans ../core.
 * Le moteur tourne dans l'interruption audio : tout ce qui le modifie d'ici passe par LK(). */
#include "live.h"
#include "sample.h"
#include "reserve.h"
#include "banque.h"
#include "anim.h"
#define LK(x) do { uint32_t lk_ = plat_lock(); x; plat_unlock(lk_); } while (0)
#define POOL __attribute__((section(".pool")))

/* ------------------------------------------------------------------ le son --- */
static float gain_now;
static int16_t scope[240];                               /* la sortie, une trame sur quatre, a partir d'un passage a zero */
static volatile int scope_n = 240;                       /* 240 : pleine, l'ecran peut la lire et la relancer (-1) */
static int8_t midi_note[SEQ_T];
static volatile uint32_t load_max;                       /* le bloc le plus long depuis PLAY, en 24es de microseconde */

static void midi_in(void)                                /* canal 1 a 12 : la piste */
{
    uint32_t pkt; int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xF0u, t = (pkt >> 8) & 15u, n = (pkt >> 16) & 127u, v = (pkt >> 24) & 127u;
        if (t >= SEQ_T) continue;
        if (st == 0x90u && v) {
            midi_note[t] = (int8_t)n, track_on(seq_track((int)t), (float)n, (float)v / 127.0f, 0);
            if (t < 2 || seq_kit((int)t)->engine == ENG_KICK) seq_kick();
        } else if ((st == 0x80u || st == 0x90u) && midi_note[t] == (int8_t)n) track_off(seq_track((int)t));
    }
}
/* la moyenne approche de 100 % : la largeur puis la reverb se coupent, avant que le son ne craque ; elles reviennent apres dix secondes tranquilles */
static void surveille(void)
{
    static uint32_t wait, calm; const uint32_t c = plat_cpu_pct();
    if (wait) wait--;
    if (c >= 94) { calm = 0; if (!wait && seq_eco < 2) seq_eco++, wait = 86; }
    else if (!seq_eco || c >= 80) calm = 0;
    else if (++calm > 1720) seq_eco--, calm = 0;
}
void app_render(int32_t *lr, uint32_t n, uint32_t m)
{
    static float before; static uint32_t skip;
    float want = (float)m / 4096.0f * 8300000.0f; uint32_t i, j, k, t0 = plat_ticks24();
    midi_in(), surveille();
    for (i = 0; i < n; i += k) {
        const float *p; k = n - i > SEQ_MAX ? SEQ_MAX : n - i, p = seq_render((int)k);
        for (j = 0; j < k; j++) {
            gain_now += (want - gain_now) * .004f;
            lr[2 * (i + j)] = (int32_t)(p[j] * gain_now), lr[2 * (i + j) + 1] = (int32_t)(p[k + j] * gain_now);
        }
        for (; skip < k && scope_n < 240; skip += 4) {
            float x = p[skip] + p[k + skip];
            if (scope_n < 0 && ((before < 0 && x >= 0) || --scope_n < -400)) scope_n = 0;
            if (scope_n >= 0) scope[scope_n] = (int16_t)(x * 8000), scope_n++;
            before = x;
        }
        skip = skip >= k ? skip - k : 0;
    }
    if ((t0 = plat_ticks24() - t0) > load_max) load_max = t0;
}
void app_panic(void) { seq_play(0, 0); }

/* -------------------------------------------------------------- les pages --- */
enum { X_NONE = 200, X_BPM, X_SWING, X_PLEN, X_TLEN, X_TSPD, X_LEVEL, X_SIDE, X_DJ, X_RISE, X_CNUM, X_CSRC, X_CDST, X_CAMT, X_LINE, X_LPAT, X_LREP };
enum { G_HOME, G_LIVE, G_EDIT, G_ENV, G_LFO, G_FX, G_GLO, G_SEQ };
typedef struct { uint8_t g, kind, arg; const char *title; uint8_t id[4]; } page_t;
#define O(n, k) (P_S1 + (n) * O_N + (k))
#define SINUS(n, s) {G_EDIT, 'w', n + 1, s, {O(n, O_RATIO), O(n, O_FINE), O(n, O_LEVEL), O(n, O_SHAPE)}}
#define ENVEL(n, s) {G_ENV, 'e', n, s, {O(n, O_ATT), O(n, O_DEC), O(n, O_SUS), O(n, O_REL)}}
static const page_t PAGES[] = {
    {G_HOME, 'g', 0, "MACROS", {P_MORD, P_METAL, P_PLIE, P_BOUGE}},
    {G_LIVE, 'l', 0, "LIVE", {X_DJ, X_LEVEL, X_SIDE, X_RISE}},
    {G_EDIT, 'w', 0, "MACROS", {P_MORD, P_METAL, P_PLIE, P_BOUGE}},
    {G_EDIT, 'w', 0, "ONDE", {P_W1, P_W2, P_W3, P_W4}},
    SINUS(0, "SINUS 1"), SINUS(1, "SINUS 2"), SINUS(2, "SINUS 3"), SINUS(3, "SINUS 4"),
    {G_EDIT, 'w', 0, "FEEDBACK", {O(0, O_FB), O(1, O_FB), O(2, O_FB), O(3, O_FB)}},
    {G_EDIT, 'w', 0, "FREQUENCE FIXE", {O(0, O_FIXED), O(1, O_FIXED), O(2, O_FIXED), O(3, O_FIXED)}},
    {G_EDIT, 'w', 0, "CABLAGE", {P_ALGO, P_DIRTY, P_GLIDE, P_TUNE}},
    {G_EDIT, 'w', 0, "CHUTE", {P_SW1, P_T1, P_SW2, P_T2}},
    {G_EDIT, 'w', 0, "CORPS", {P_HOLD, P_GATE, P_CLICK, P_FOLLOW}},
    {G_EDIT, 'w', 0, "QUEUE", {P_TAIL, P_TSWL, X_NONE, X_NONE}},
    {G_EDIT, 's', 0, "DISTORSIONS", {P_D1, P_D2, P_LP, X_NONE}},
    {G_EDIT, 's', 0, "EGALISEUR", {P_EQ1F, P_EQ1G, P_EQ2F, P_EQ2G}},
    {G_EDIT, 's', 0, "BRUIT", {P_NOISE, P_NDEC, P_NFREQ, X_NONE}},
    {G_EDIT, 's', 0, "SAMPLE", {P_SMP, P_SST, P_SEND, P_SREV}},
    {G_EDIT, 's', 0, "DECOUPE", {P_SLICES, P_SLICE, P_SMODE, X_NONE}},
    ENVEL(0, "ENVELOPPE S1"), ENVEL(1, "ENVELOPPE S2"), ENVEL(2, "ENVELOPPE S3"), ENVEL(3, "ENVELOPPE S4"),
    {G_ENV, 'e', 4, "ENVELOPPE DE MOD", {P_MATT, P_MDEC, X_NONE, X_NONE}},
    {G_LFO, 'o', 0, "LFO 1", {P_L1RATE, P_L1SYNC, P_L1WAVE, X_NONE}},
    {G_LFO, 'o', 1, "LFO 2", {P_L2RATE, P_L2SYNC, P_L2WAVE, X_NONE}},
    {G_LFO, 'c', 0, "CONNEXIONS", {X_CNUM, X_CSRC, X_CDST, X_CAMT}},
    {G_FX, 's', 0, "FILTRE", {P_CUT, P_RES, P_DTYPE, P_DAMT}},
    {G_FX, 's', 0, "SORTIE", {P_VOL, P_PAN, X_LEVEL, X_SIDE}},
    {G_FX, 's', 0, "ESPACE", {P_ECHO, P_REV, P_WIDE, X_NONE}},
    {G_FX, 's', 0, "LARSEN", {P_LARS, P_LTON, P_FTYPE, X_NONE}},
    {G_GLO, 't', 0, "TEMPO", {X_BPM, X_SWING, X_PLEN, X_NONE}},
    {G_GLO, 'g', 0, "PISTE", {X_TLEN, X_TSPD, X_LEVEL, X_SIDE}},
    {G_GLO, 'd', 0, "COUPE DU DROP", {X_LEVEL, X_SIDE, X_NONE, X_NONE}},
    {G_SEQ, 'p', 0, "PATTERNS", {X_BPM, X_SWING, X_PLEN, X_NONE}},
    {G_SEQ, 'n', 0, "SONG", {X_LINE, X_LPAT, X_LREP, X_NONE}},
};
enum { NPAGES = sizeof PAGES / sizeof PAGES[0] };
static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS;
static const uint8_t PCT[11] = {5, 10, 20, 25, 33, 50, 66, 75, 80, 90, 95};
static const char *const ONDES[5] = {"SINUS", "TRI", "RAMPE", "CARRE", "HASARD"}, *const DISTOS[4] = {"DRIVE", "DISTO", "FUZZ", "FOLD"},
    *const CALES[11] = {"LIBRE", "16 MES", "8 MES", "4 MES", "2 MES", "1 MES", "1/2", "1/4", "1/8", "1/16", "1/32"}, *const LECT[3] = {"1 FOIS", "TENU", "BOUCLE"},
    *const TRANCHES[6] = {"1", "2", "4", "8", "16", "32"}, *const VITESSES[7] = {"X1/8", "X1/4", "X1/2", "X3/4", "X1", "X3/2", "X2"};

static struct {
    int t, pg, sp, oct, conn, line, dj, preset;          /* piste, page, page de pas, octave, connexion, ligne du song, filtre, dernier son choisi */
    int none;                                            /* page SEQ : aucun pattern choisi */
    int notes, rec, rise, now;                           /* le clavier joue des notes ; enregistre ; montee ; mutes tout de suite */
    uint32_t keys, btn;                                  /* tenus au dernier passage */
    uint32_t held, was, held_at; int hp, hpat, turned;   /* pas tenus (bit = touche blanche), ceux qui y etaient deja, leur page et leur pattern */
    int nkey, nt;                                        /* la note jouee : sa touche, sa piste */
    int stut;
    int ask; uint32_t ask_until;                         /* un geste a refaire pour confirmer */
    char msg[2][28]; uint32_t msg_until;
    uint8_t dh, dm, dk, dirty;                           /* a redessiner : bandeau, milieu, potards ; dirty : pas sauve */
    int loaded;                                          /* 0 morceau d'usine, 1 projet lu, -n : n blocs abimes */
    int gest;                                            /* le numero du geste en cours */
    int back, hb, help; uint32_t hb_at;                  /* la page d'avant HOME ou GLO ; le bouton tenu, depuis quand ; celui dont l'aide s'affiche */
} ui = {.pg = 0, .dj = 64, .preset = -1, .nkey = -1, .rise = 1, .now = 1, .stut = -1, .back = -1, .hb = -1, .help = -1};

/* annuler : les derniers sons et patterns d'avant un geste. Annuler echange la copie et ce qui joue : refaire est le meme echange */
enum { HIST = 4, H_SON = 0, H_PAT = 1 };
static struct { uint8_t kind, i; int tok; uint32_t at; union { patch_t s; pat_t p; } u; } hist[HIST] POOL;
static uint8_t hord[HIST] = {0, 1, 2, 3};
static int hp, hn;                                       /* combien on peut en annuler ; combien il y en a, avec ceux a refaire */
static void keep(int k, int i, int tok, int ttl)         /* a appeler avant de changer ; le meme geste (tok) ne compte qu'une fois ; ttl : un potard, qui se repose */
{
    uint32_t now = plat_ms(); int j; uint8_t f;
    if (hp && hp == hn) { j = hord[hp - 1]; if (hist[j].kind == k && hist[j].i == i && hist[j].tok == tok && (!ttl || now - hist[j].at < 1500u)) { hist[j].at = now; return; } }
    if (hp == HIST) { f = hord[0]; for (j = 1; j < HIST; j++) hord[j - 1] = hord[j]; hord[HIST - 1] = f, hp--; }
    j = hord[hp++], hn = hp, hist[j].kind = (uint8_t)k, hist[j].i = (uint8_t)i, hist[j].tok = tok, hist[j].at = now;
    if (k == H_SON) hist[j].u.s = *seq_kit(i); else hist[j].u.p = *seq_pat_at(i);
}
#define GESTE (100000 + ui.gest)

/* --------------------------------------------------------------- le texte --- */
static char *cat(char *d, const char *s)                 /* les polices de la machine n'ont pas d'accents */
{
    for (; *s; s++) {
        uint8_t c = (uint8_t)*s;
        if (c == 0xC3u && s[1]) { c = (uint8_t)*++s & 0x1Fu; *d++ = c < 7 ? 'A' : c == 7 ? 'C' : c < 12 ? 'E' : c < 16 ? 'I' : c < 23 ? 'O' : 'U'; }
        else if (c < 128u) *d++ = (char)(c >= 'a' && c <= 'z' ? c - 32 : c);
    }
    *d = 0;
    return d;
}
static char *catn(char *d, int v)
{
    char b[12]; int n = 0; uint32_t u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0) *d++ = '-';
    do b[n++] = (char)('0' + u % 10u); while ((u /= 10u) && n < 11);
    while (n) *d++ = b[--n];
    *d = 0;
    return d;
}
static char *cats(char *d, int v) { if (v > 0) *d++ = '+'; return catn(d, v); }
static char *catf(char *d, float x, int dec)             /* dec : chiffres apres la virgule, 0 a 2 */
{
    int k = dec == 2 ? 100 : dec ? 10 : 1, v;
    if (x < 0) *d++ = '-', x = -x;
    v = (int)(x * (float)k + .5f), d = catn(d, v / k);
    if (dec) *d++ = '.', v %= k, d = catn(dec == 2 && v < 10 ? (*d = '0', d + 1) : d, v);
    return d;
}
static int32_t txt(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c, int32_t w)          /* coupe a w points */
{
    char b[40]; int n = 0;
    while (s[n] && n < 39) b[n] = s[n], n++;
    for (b[n] = 0; n && text_w(f, b) > w; ) b[--n] = 0;
    return cv_text(x, y, f, b, c);
}
static void mid(int32_t x, int32_t w, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { int32_t k = text_w(f, s); if (k > w && f == &FONT_XS) f = &FONT_T, y += 2, k = text_w(f, s); txt(k < w ? x + (w - k) / 2 : x, y, f, s, c, w); }
void app_say(const char *a, const char *b)
{
    char t[60];
    ui.msg[0][0] = ui.msg[1][0] = 0;
    if (a) cat(t, a), t[27] = 0, cat(ui.msg[0], t);
    if (b) cat(t, b), t[27] = 0, cat(ui.msg[1], t);
    ui.msg_until = plat_ms() + 1400u, ui.dh = 1;
    if (ann_on()) cat(cat(cat(t, ui.msg[0]), " "), ui.msg[1]), ann_say(t, 0, ANN_NOW);
}
static void cond_text(char *o, int c)
{
    int b;
    if (!c) { cat(o, "TOUJOURS"); return; }
    if (c < 100) { cat(catn(o, c), "%"); return; }
    if (c <= C_NFILL) { static const char *const N[4] = {"1ER TOUR", "PAS LE 1ER", "FILL", "HORS FILL"}; cat(o, N[c - 100]); return; }
    if (c >= C_NAB) o = cat(o, "SAUF "), c -= C_NAB; else c -= C_AB;
    for (b = 2; c >= b; b++) c -= b;
    catn(cat(catn(o, c + 1), ":"), b);
}
enum { NCOND = 1 + 11 + 4 + 2 * C_ABN };
static int cond_at(int i) { return !i ? 0 : i < 12 ? PCT[i - 1] : i < 16 ? 100 + i - 12 : i < 16 + C_ABN ? C_AB + i - 16 : C_NAB + i - 16 - C_ABN; }

/* ----------------------------------------------------------- les reglages --- */
static int pat(void) { return ui.held ? ui.hpat : seq_now(12); }
static int first_held(void) { int i; for (i = 0; i < 16; i++) if (ui.held >> i & 1u) return ui.hp * 16 + i; return -1; }
static int engine(void) { return seq_kit(ui.t)->engine; }
static int usable(int id) { return id != X_NONE && (id >= X_NONE || (id < P_N && PARAMS[id].engines >> engine() & 1)); }
static int page_ok(int p) { int i; for (i = 0; i < 4; i++) if (usable(PAGES[p].id[i])) return 1; return 0; }
static int lock_id(int id) { return id < P_N ? id : id == X_CAMT ? P_N + ui.conn : -1; }
static int get(int id, int *locked)
{
    const patch_t *k = seq_kit(ui.t); int v, l = lock_id(id), p = pat();
    if (locked) *locked = 0;
    if (ui.held && l >= 0 && (v = seq_lock_get(p, ui.t, first_held(), l)) >= 0) { if (locked) *locked = 1; return id == X_CAMT ? v - 100 : v; }
    if (id < P_N) return k->p[id];
    switch (id) {
    case X_BPM: return seq_bpm_get();
    case X_SWING: return seq_pat_get(p, PK_SWING);
    case X_PLEN: return seq_pat_get(p, PK_LEN);
    case X_TLEN: return seq_track_get(p, ui.t, TK_LEN);
    case X_TSPD: return seq_track_get(p, ui.t, TK_SPEED);
    case X_LEVEL: return seq_level_get(ui.t);
    case X_SIDE: return seq_side_get(ui.t);
    case X_DJ: return ui.dj;
    case X_RISE: return ui.rise;
    case X_CNUM: return ui.conn;
    case X_CSRC: return k->c[ui.conn].src;
    case X_CDST: return k->c[ui.conn].dst;
    case X_CAMT: return k->c[ui.conn].amt;
    case X_LINE: return ui.line;
    case X_LPAT: return seq_song_get(ui.line, 0);
    case X_LREP: return seq_song_get(ui.line, 1);
    }
    return 0;
}
static int lo(int id) { return id == X_BPM ? 40 : id == X_SWING ? 50 : id == X_PLEN || id == X_TLEN ? 1 : id == X_CAMT ? -100 : 0; }
static int hi(int id)
{
    static const int16_t H[] = {300, 75, SEQ_S, SEQ_S, 6, 127, 127, 127, 1, 5, SRC_N - 1, DST_N - 1, 100, SEQ_SONG - 1, SEQ_P - 1, 99};
    return id < P_N ? param_max(id) : id > X_NONE ? H[id - X_BPM] : 0;
}
static void set(int id, int v)
{
    int l = lock_id(id), i, ok = 1, p = pat(); const int t = ui.t;
    v = clamp(v, lo(id), hi(id));
    if (ui.held && l >= 0) {                             /* verrou sur chaque pas tenu */
        keep(H_PAT, p, GESTE, 0);
        for (i = 0; i < 16; i++) if (ui.held >> i & 1u) LK(ok &= seq_lock(p, t, ui.hp * 16 + i, l, id == X_CAMT ? v + 100 : v));
        if (!ok) app_say("RESERVE PLEINE", "512 VERROUS PAR PATTERN");
        ui.turned = 1, ui.dirty = ui.dk = ui.dm = 1;
        return;
    }
    if (v == get(id, 0)) return;
    if (id < P_N || (id >= X_CSRC && id <= X_CAMT)) keep(H_SON, t, id, 1);
    else if (id >= X_SWING && id <= X_TSPD) keep(H_PAT, p, id, 1);
    if (id < P_N) LK((seq_kit(t)->p[id] = (uint8_t)v, track_set(seq_track(t), id, v)));
    else switch (id) {
    case X_BPM: LK(seq_bpm(v)); ui.dh = 1; break;
    case X_SWING: LK(seq_pat_set(p, PK_SWING, v)); break;
    case X_PLEN: LK(seq_pat_set(p, PK_LEN, v)); break;
    case X_TLEN: LK(seq_track_set(p, t, TK_LEN, v)); break;
    case X_TSPD: LK(seq_track_set(p, t, TK_SPEED, v)); break;
    case X_LEVEL: LK(seq_level(t, v)); break;
    case X_SIDE: LK(seq_side(t, v)); break;
    case X_DJ: ui.dj = v; LK(live_filter(v)); ui.dk = 1; return;
    case X_RISE: ui.rise = v, ui.dk = ui.dm = 1; return;
    case X_CNUM: ui.conn = v, ui.dk = ui.dm = 1; return;
    case X_LINE: ui.line = v, ui.dk = ui.dm = 1; return;
    case X_LPAT: LK(seq_song_set(ui.line, v, seq_song_get(ui.line, 1), seq_song_get(ui.line, 2))); break;
    case X_LREP: LK(seq_song_set(ui.line, seq_song_get(ui.line, 0), v, seq_song_get(ui.line, 2))); break;
    default: {
        conn_t c = seq_kit(t)->c[ui.conn];
        if (id == X_CSRC) c.src = (uint8_t)v; else if (id == X_CDST) c.dst = (uint8_t)v; else c.amt = (int8_t)v;
        LK((seq_kit(t)->c[ui.conn] = c, track_conn(seq_track(t), ui.conn, c)));
    }
    }
    ui.dirty = ui.dk = ui.dm = 1;
}
static const char *const PARTS[ENG_N][4] = {{"S1", "S2", "S3", "S4"}, {"CORPS", "MOD", "SUB"}, {"S1", "S2"}, {"S1", "S2", "S3"}, {"SAMPLE", "ANNEAU"}};
static const char *label(int id)
{
    static const char *const X[] = {"BPM", "SWING", "LONG PAT", "LONGUEUR", "VITESSE", "NIVEAU", "SIDECHAIN", "FILTRE DJ", "MONTEE", "NUMERO", "SOURCE", "CIBLE", "QUANTITE", "LIGNE", "PATTERN", "FOIS"};
    static char b[24];
    if (id == X_NONE) return "";
    if (id >= X_BPM) return X[id - X_BPM];
    if (PAGES[ui.pg].g == G_EDIT && !PAGES[ui.pg].arg && id >= P_S1 && id < P_ALGO) { cat(b, "SINUS 0"), b[6] = (char)('1' + (id - P_S1) / O_N); return b; }
    if (id >= P_W1 && id <= P_W4) { if (engine() == ENG_SINE4) cat(b, "SINUS 0"), b[6] = (char)('1' + id - P_W1); else cat(b, PARTS[engine()][id - P_W1]); return b; }
    cat(b, PARAMS[id].label);
    return b;
}
static void value(char *o, int id, int v)
{
    const param_t *q; float x; int k;
    *o = 0;
    switch (id) {
    case X_NONE: return;
    case X_SWING: cat(catn(o, v), "%"); return;
    case X_TSPD: cat(o, VITESSES[v]); return;
    case X_DJ: if (v == 64) cat(o, "OFF"); else cats(o, v - 64); return;
    case X_RISE: cat(o, v ? "OUI" : "NON"); return;
    case X_CNUM: case X_LINE: case X_LPAT: catn(o, v + 1); return;
    case X_CSRC: cat(o, SRC_NAMES[v]); return;
    case X_CDST: cat(o, DST_NAMES[v]); return;
    case X_CAMT: cats(o, v); return;
    case X_LREP: if (v) catn(cat(o, "X"), v); else cat(o, "FIN"); return;
    case P_L1WAVE: case P_L2WAVE: cat(o, ONDES[v]); return;
    case P_W1: case P_W2: case P_W3: case P_W4: cat(o, v == W_TRI ? "TRI" : WAVE_NAMES[v]); return;
    case P_L1SYNC: case P_L2SYNC: cat(o, CALES[v]); return;
    case P_DTYPE: cat(o, DISTOS[v]); return;
    case P_FTYPE: cat(o, FT_NAMES[v]); return;
    case P_SLICES: cat(o, TRANCHES[v]); return;
    case P_SMODE: cat(o, LECT[v]); return;
    case P_ALGO: case P_SLICE: case P_SMP: catn(o, v + 1); return;
    case P_TUNE: cats(o, v - 24); return;
    case P_PAN: if (v == 64) cat(o, "MIL"); else catn(cat(o, v < 64 ? "G" : "D"), v < 64 ? 64 - v : v - 64); return;
    }
    if (id >= X_NONE) { catn(o, v); return; }
    q = &PARAMS[id];
    if (q->steps == 2) { cat(o, v ? "OUI" : "NON"); return; }
    if (!q->unit[0]) { catn(o, v); return; }
    x = param_val(id, (uint8_t)v), k = (id - P_S1) / O_N;
    if (id >= P_S1 && id < P_ALGO && (id - P_S1) % O_N == O_RATIO) {
        if (seq_kit(ui.t)->p[O(k, O_FIXED)]) { sound_t *s = &seq_track(ui.t)->s; float f = s->v[id]; if (f >= 1000) cat(catf(o, f / 1000, 1), "K"); else cat(catf(o, f, f < 10), "HZ"); }
        else catf(cat(o, "X"), x, 2);
    } else if (q->unit[0] == 'H') { if (x >= 1000) cat(catf(o, x / 1000, 1), "K"); else catf(o, x, x < 10 ? 2 : x < 100); }
    else if (q->unit[0] == 'm') { if (x >= 1000) cat(catf(o, x / 1000, 1), "S"); else catf(o, x, x < 10); }
    else catf(x > 0 ? cat(o, "+") : o, x, x < 10 && x > -10);
}

/* ------------------------------------------------------- les sons, le pas --- */
static void undo_keep(void) { ui.gest++, keep(H_SON, ui.t, GESTE, 0); }
static void sound_put(const patch_t *p) { LK((*seq_kit(ui.t) = *p, track_patch(seq_track(ui.t), p))); ui.dirty = ui.dm = ui.dk = 1; if (!page_ok(ui.pg)) ui.pg = 2; }
static int preset_find(void)
{
    patch_t p; int i, k; const char *n = seq_kit(ui.t)->name;
    for (i = 0; i < PRESET_N; i++) { preset_get(i, &p); for (k = 0; k < 15 && n[k] && n[k] == p.name[k]; k++) {} if (n[k] == p.name[k]) return i; }
    return -1;
}
static uint8_t rang[96];                                 /* l'ordre du potard : kicks, synthes, leads, basses, caisses, percussions */
static int preset_rank(const patch_t *p) { int f = p->family; return p->engine == ENG_KICK ? 0 : f == F_SYNTHE ? 1 : f == F_LEAD ? 2 : f == F_BASS ? 3 : f == F_SNARE ? 4 : 5; }
static void preset_sort(void) { patch_t p; int c, i, n = 0; for (c = 0; c < 6; c++) for (i = 0; preset_get(i, &p); i++) if (preset_rank(&p) == c && n < (int)sizeof rang) rang[n++] = (uint8_t)i; }
static void preset_step(int d)                           /* les sons d'usine, puis les samples */
{
    patch_t p; int i = ui.preset, n = PRESET_N + SMP_N, s = d > 0 ? 1 : -1, fam, k;
    if (i < 0) i = preset_find();
    if (engine() == ENG_SAMPLE && ui.preset < 0) i = PRESET_N + seq_kit(ui.t)->p[P_SMP];
    for (k = 0; k < PRESET_N && i >= 0 && i < PRESET_N; k++) if (rang[k] == i) { i = k; break; }                 /* i : la place dans cet ordre */
    for (; d; d -= s) do i = i + s < 0 ? n - 1 : i + s >= n ? 0 : i + s; while (i >= PRESET_N && !(smp_slot(i - PRESET_N) && smp_slot(i - PRESET_N)->n));
    if (i < PRESET_N) i = rang[i];
    if (ui.preset < 0) undo_keep();
    ui.preset = i;
    if (i < PRESET_N) preset_get(i, &p); else patch_sample(&p, i - PRESET_N, smp_slot(i - PRESET_N)->name);
    fam = p.family, sound_put(&p), app_say(p.name, FAM_NAMES[fam < F_N ? fam : 0]);
}
static void rec_stop(void)                               /* ferme la prise */
{
    int k; LK(k = seq_take(1));
    LK(seq_take(0)); ui.rec = 0, ui.dh = ui.dm = ui.dk = 1;
    if (k) app_say("PRISE GARDEE", seq_mode() ? "SEL + REC : ANNULER" : "PLAY : ECOUTER"), ui.dirty = 1, ui.sp = 0; else app_say("ENREGISTREMENT COUPE", "ARP : CLAVIER EN PAS");
}
static void track_go(int t) { if (t != ui.t && ui.rec && seq_take(2)) rec_stop(); ui.t = t, ui.preset = -1, ui.dh = ui.dm = ui.dk = 1; if (!page_ok(ui.pg)) ui.pg = 2; }
/* au-dela de la longueur d'une piste : ses pas ranges s'il y en a, sinon elle se repete */
static int step_src(int p, int t, int s)
{
    int i, n = seq_track_get(p, t, TK_LEN);
    if (s < n) return s;
    for (i = n; i < SEQ_S; i++) if (seq_step_get(p, t, i, SK_FLAGS) & SF_ON) return s;
    return s % n;
}
static void track_grow(int p, int t, int n)              /* allonge la piste, et le pattern avec ; ce qu'on entendait ne change pas */
{
    int s, k, v, id, a = seq_track_get(p, t, TK_LEN), rep = step_src(p, t, a) != a; char c[20];
    for (s = a; rep && s < n; s++) {
        for (k = SK_FLAGS; k <= SK_MICRO; k++) { v = seq_step_get(p, t, s % a, k); LK(seq_step_set(p, t, s, k, v)); }
        if (seq_locks(p, t, s % a)) for (id = 0; id < LOCK_N; id++) if ((v = seq_lock_get(p, t, s % a, id)) >= 0) LK(seq_lock(p, t, s, id, v));
    }
    LK((seq_track_set(p, t, TK_LEN, n), seq_pat_get(p, PK_LEN) < n ? seq_pat_set(p, PK_LEN, n) : (void)0));
    catn(cat(c, "1 A "), n), app_say("PISTE ALLONGEE", c), ui.dirty = 1;
}
static void step_wipe(int p, int t, int s)
{
    int id;
    for (id = 0; id < LOCK_N; id++) LK(seq_lock(p, t, s, id, -1));
    LK((seq_step_set(p, t, s, SK_FLAGS, 0), seq_step_set(p, t, s, SK_NOTE, 0), seq_step_set(p, t, s, SK_GATE, 5), seq_step_set(p, t, s, SK_COND, 0), seq_step_set(p, t, s, SK_ROLL, 0), seq_step_set(p, t, s, SK_MICRO, 0)));
}
static void undo(int d)                                  /* -1 : annule ; 1 : refait */
{
    char b[24]; patch_t s; int j;
    if (d < 0 ? !hp : hp == hn) { app_say(d < 0 ? "RIEN A ANNULER" : "RIEN A REFAIRE", ""); return; }
    j = hord[d < 0 ? --hp : hp++], hist[j].tok = -1;
    if (hist[j].kind == H_SON) {
        s = hist[j].u.s, hist[j].u.s = *seq_kit(hist[j].i);
        if (hist[j].i != ui.t) track_go(hist[j].i);
        sound_put(&s), ui.preset = -1, cat(cat(b, "SON : "), SEQ_TRACKS[ui.t]);
    } else { LK((seq_take(0), seq_pat_swap(hist[j].i, &hist[j].u.p))); ui.gest++, ui.held = 0, catn(cat(b, "PATTERN "), hist[j].i + 1); }
    ui.dirty = ui.dm = ui.dk = 1, app_say(d < 0 ? "ANNULE" : "REFAIT", b);
}
static void step_add(int k, int d)                       /* un champ des pas tenus, relatif */
{
    int i, s, v, j;
    keep(H_PAT, ui.hpat, GESTE, 0);
    for (i = 0; i < 16; i++) if (ui.held >> i & 1u) {
        s = ui.hp * 16 + i, v = seq_step_get(ui.hpat, ui.t, s, k);
        if (k == SK_FLAGS) v ^= d;
        else if (k == SK_COND) { for (j = 0; j < NCOND && cond_at(j) != v; j++) {} v = cond_at(clamp((j < NCOND ? j : 0) + d, 0, NCOND - 1)); }
        else if (k == SK_GATE) v = clamp(v + (v + (d < 0 ? -1 : 0) >= 16 ? 8 * d : d), 1, 128);
        else v = clamp(v + d, k == SK_NOTE ? -36 : k == SK_MICRO ? -23 : 0, k == SK_NOTE ? 60 : k == SK_MICRO ? 23 : 8);
        LK(seq_step_set(ui.hpat, ui.t, s, k, v));
    }
    ui.turned = 1, ui.dirty = ui.dm = 1;
}
static int confirm(int what, const char *a, const char *b)       /* 1 : le meme geste vient d'etre refait */
{
    if (ui.ask == what && plat_ms() < ui.ask_until) { ui.ask = 0; return 1; }
    ui.ask = what, ui.ask_until = plat_ms() + 2500u, app_say(a, b), ui.msg_until = ui.ask_until;
    return 0;
}

/* ------------------------------------------------------------ la memoire --- */
/* il vit au bout du tampon ou la page envoie un projet : seul un projet presque plein va jusque-la, et alors abime le dit */
#define blob (seq_buffer() + SEQ_FULL - SEQ_BLOB)
static uint32_t proj_n, proj_in;                         /* la taille du dernier projet recu, de celui qui arrive */
static int abime;
static uint32_t saved[PROJ_N];                           /* l'empreinte de chaque bloc range, 0 : jamais range */
_Static_assert(PROJ_N == SEQ_BLOBS && SEQ_BLOB == PLAT_STORE_MAX, "les blocs du moteur sont ceux de la machine");
static uint32_t print_of(int n) { uint32_t h = 2166136261u; int i; for (i = 0; i < n; i++) h = (h ^ blob[i]) * 16777619u; return h | 1u; }
static void kit_put(int t, const char *n)
{
    patch_t p; int i, k;
    for (i = 0; preset_get(i, &p); i++) { for (k = 0; n[k] && n[k] == p.name[k]; k++) {} if (n[k] == p.name[k]) { LK((*seq_kit(t) = p, track_patch(seq_track(t), &p))); return; } }
}
static void project_new(void)                            /* aucun pas ; deux synthes prets pour les melodies */
{
    LK(seq_init(1)); kit_put(10, "PLUCK CARRE"), kit_put(11, "SUPER SCIE");
    hp = hn = 0, ui.none = 0, ui.dj = 64, ui.held = 0, ui.nkey = -1;
}
static void project_load(void)                           /* rien de sauve : un projet vide */
{
    int i, n, bad = 0;
    project_new();
    for (i = 0; i < PROJ_N; i++) saved[i] = 0;
    ui.loaded = 0;
    if ((n = plat_store_load(OBJ_PROJ0, blob, SEQ_BLOB)) <= 0) return;
    LK(i = seq_unblob(0, blob, n));
    if (!i) { ui.loaded = -1; return; }
    saved[0] = print_of(n);
    for (i = 1; i < PROJ_N; i++) {
        int ok = 0;
        if (i & 1) LK(seq_clear((i - 1) >> 1));
        if ((n = plat_store_load((uint32_t)(OBJ_PROJ0 + i), blob, SEQ_BLOB)) > 0) LK(ok = seq_unblob(i, blob, n));
        if (ok) saved[i] = print_of(n); else bad++;
    }
    ui.loaded = bad ? -bad : 1;
}
static void project_save(void)                           /* seulement ce qui a change ; les sons en dernier : tant qu'ils manquent, le projet n'existe pas */
{
    int k, i, n, rc = 0;
    if (seq_mode()) { app_say("ARRETE D'ABORD", "PUIS SAUVE"); return; }
    if (proj_n > SEQ_FULL - SEQ_BLOB) proj_n = 0;
    if (proj_in > SEQ_FULL - SEQ_BLOB) abime = 1;
    for (k = 1; k <= PROJ_N && !rc; k++) {
        uint32_t h; i = k % PROJ_N, n = seq_blob(i, blob), h = print_of(n);
        if (h == saved[i]) continue;
        rc = plat_store_save((uint32_t)(OBJ_PROJ0 + i), blob, (uint32_t)n);
        if (!rc) saved[i] = h;
        plat_yield();
    }
    if (rc) { char b[24]; catn(cat(b, "ERREUR "), rc), app_say("PAS SAUVE", b); }
    else ui.dirty = 0, app_say("PROJET SAUVE", "");
}

/* ------------------------------------------------- les samples recus par USB --- */
/* La reserve (core/reserve.h) : 0xC4000 a 0xDBFFF, puis les fenetres hors de la zone de donnees, ou le chargeur
 * de mise a jour lit les octets 0xF00 de chaque secteur : la reserve n'y ecrit jamais. Elle saute 0xE7000 a 0xE9FFF :
 * les reglages radio d'usine et l'adresse Bluetooth, que le firmware de M-VAVE relit (tidelands/fm1-base#14). */
#define RADIO_LO 0xE7000u
#define RADIO_HI 0xEA000u
static uint32_t res_addr(int s) { return s <= RES_A ? 0xC4000u + (uint32_t)s * 0x1000u : s < RES_A + 5 ? PLAT_XDATA0_LO + (uint32_t)(s - RES_A - 1) * 0x1000u : s < RES_A + 7 ? PLAT_XDATA1_LO + (uint32_t)(s - RES_A - 5) * 0x1000u : RADIO_HI + (uint32_t)(s - RES_A - 7) * 0x1000u; }
_Static_assert(0xC4000u + (RES_A + 1) * 0x1000u == 0xDC000u && PLAT_XDATA0_LO + 0x4000u == PLAT_XDATA0_HI && PLAT_XDATA1_LO + 0x2000u == RADIO_LO && RADIO_HI + (RES_B - 6) * 0x1000u == PLAT_XDATA1_HI, "la reserve remplit exactement la place libre, sans la radio");
static int res_ok(int s) { uint32_t a = res_addr(s); return s >= 0 && s < RES_SECT && (a < RADIO_LO || a >= RADIO_HI); }
static int res_erase(int s) { return res_ok(s) ? plat_data_erase(res_addr(s)) : -1; }
static int res_put(int s, int off, const void *src, int n) { return res_ok(s) ? plat_data_write(res_addr(s) + (uint32_t)off, src, (uint32_t)n) : -1; }
static const uint8_t *res_at(int s) { return plat_data(res_addr(s)); }
static const res_flash_t RES = {res_erase, res_put, res_at};
static int recu;                                         /* l'avancement deja affiche, en dixiemes */
static void samples_load(int n)                          /* la reserve, ou les samples maison */
{
    static const uint8_t *map[RES_SECT]; int i;
    for (i = 0; i < RES_SECT; i++) map[i] = res_at(i);
    if (n > 0) LK(smp_map(res_dir(), n, map)); else LK(smp_bank_read(BANQUE, sizeof BANQUE));
    ui.preset = -1, ui.dh = ui.dm = ui.dk = 1;
}
/* Fichier 1, le projet de la page (SQT3) : il attend en memoire d'etre complet, puis remplace celui qui est ouvert. Rien
 * n'est ecrit dans la flash : la sauvegarde d'avant reste jusqu'a SAVE. */
static int project_take(uint32_t size)
{
    int ok;
    if (abime) ok = 0; else LK(ok = seq_read((int)size));
    proj_in = 0;
    if (!ok) { app_say("PROJET REFUSE", "RIEN N'A CHANGE"); return -1; }
    proj_n = size, ui.loaded = 2, hp = hn = 0, ui.nkey = -1, ui.held = 0, ui.dirty = 1, track_go(ui.t), app_say("PROJET RECU", "SAVE POUR LE GARDER");
    ui.msg_until += 3000u;
    return 0;
}
/* Fichier 2, lecture seule : l'etat de la machine, pour comprendre a distance ce qui coince. */
static char etat[96];
static uint32_t etat_dire(void)
{
    char *d = etat;
    d = catn(cat(d, "charge="), (int)plat_cpu_pct()), d = catn(cat(d, " pointe="), (int)(load_max / 1393u)), d = catn(cat(d, " retards="), (int)plat_xruns());
    d = catn(cat(d, " coeur2="), plat_cpu2_on()), d = catn(cat(d, " raison="), plat_cpu2_gave_up()), d = catn(cat(d, " erreurs="), (int)plat_cpu2_bad());
    d = catn(cat(d, " pile="), (int)plat_cpu2_stack()), d = catn(cat(d, " eco="), seq_eco);
    return (uint32_t)(d - etat);
}
int app_file(uint32_t i, plat_file_info_t *f)
{
    if (i == 2) { f->name = "etat.txt", f->kind = PLAT_FK_TEXT, f->flags = PLAT_FF_READ, f->size = etat_dire(), f->room = sizeof etat; return 0; }
    if (i == 1) { f->name = "projet.sqt", f->kind = PLAT_FK_PROJECT, f->flags = PLAT_FF_READ | PLAT_FF_WRITE, f->size = proj_n, f->room = SEQ_FULL; return 0; }
    if (i) return -1;
    f->name = "samples.sqb", f->kind = PLAT_FK_BANK, f->flags = PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, f->size = (uint32_t)res_size(), f->room = RES_BANK;
    return 0;
}
int app_file_busy(void) { return seq_mode() != 0; }      /* une ecriture coupe le son un instant : jamais pendant la lecture */
int app_file_read(uint32_t i, uint32_t off, uint8_t *dst, uint32_t n)
{
    if (i == 1) { if (off > proj_n || n > proj_n - off) return -1; memcpy(dst, seq_buffer() + off, n); return 0; }
    if (i == 2) { if (off > sizeof etat || n > sizeof etat - off) return -1; memcpy(dst, etat + off, n); return 0; }
    return i ? -1 : res_read((int)off, dst, (int)n);
}
int app_file_begin(uint32_t i, uint32_t size)
{
    if (i == 1) { proj_n = 0, abime = 0; if (size > SEQ_FULL) return -1; proj_in = size; app_say("PROJET", "RECEPTION..."); return 0; }
    if (i || size > RES_BANK) return -1;
    samples_load(0), recu = 0, app_say("SAMPLES", "RECEPTION...");       /* plus rien ne lit la reserve pendant qu'elle s'efface */
    return res_begin((int)size);
}
int app_file_write(uint32_t i, uint32_t off, const uint8_t *src, uint32_t n)
{
    int d = (int)(off * 10u / RES_BANK); char b[24];
    if (i == 1) { if (off > SEQ_FULL || n > SEQ_FULL - off) return -1; memcpy(seq_buffer() + off, src, n), ui.msg_until = plat_ms() + 1400u; return 0; }
    if (i || res_write((int)off, src, (int)n)) return -1;
    if (d != recu) recu = d, cat(catn(cat(b, "RECU : "), (int)(off / 1024u)), " KO"), app_say("SAMPLES", b);
    ui.msg_until = plat_ms() + 1400u;
    return 0;
}
int app_file_commit(uint32_t i, uint32_t size, uint32_t crc)
{
    int n; char b[24];
    if (i == 1) return project_take(size);
    if (i || res_commit((int)size, crc) || !(n = res_open(&RES))) { app_say("SAMPLES REFUSES", "RENVOIE-LES"); return -1; }
    samples_load(n), cat(catn(b, n), n > 1 ? " SAMPLES" : " SAMPLE"), app_say("BIEN RECU", b);
    return 0;
}
int app_file_delete(uint32_t i)
{
    if (i) return -1;
    samples_load(0), app_say("SAMPLES MAISON", "LES TIENS SONT EFFACES");
    return res_delete();
}

/* -------------------------------------------------------------- l'entree --- */
static int kind(void) { return PAGES[ui.pg].kind; }
static void go(int g)
{
    int i, p = ui.pg, n = PAGES[p].kind == 'w' && PAGES[p].arg ? PAGES[p].arg - 1 : -1;
    if (PAGES[p].g == g) do p = (p + 1) % NPAGES; while (PAGES[p].g != g || !page_ok(p));
    else {
        for (p = 0; PAGES[p].g != g || !page_ok(p); p++) {}
        if (g == G_ENV && n >= 0) for (i = p; i < NPAGES && PAGES[i].g == g; i++) if (PAGES[i].arg == n && page_ok(i)) p = i;      /* l'enveloppe du sinus affiche */
    }
    ui.pg = p, ui.dm = ui.dk = 1;
}
static int stopped(const char *b) { if (seq_mode()) app_say("ARRETE D'ABORD", b); return !seq_mode(); }
static int keyboard(void) { int k = kind(); return ui.notes && k != 'l' && k != 'd' && k != 'n' && k != 'p'; }
static void release_all(void) { ui.held = 0, ui.dm = ui.dk = 1; }
static void button(int b, int sel)
{
    int m = seq_mode();
    switch (b) {
    case B_HOME: ui.pg = PAGES[ui.pg].g == G_HOME, ui.dm = ui.dk = 1; break;
    case B_EDIT:
        if (sel) { patch_t p = *seq_kit(ui.t); undo_keep(), patch_random(&p, plat_ticks24()), sound_put(&p), app_say("SON AU HASARD", "SEL+REC : ANNULER"); }
        else go(G_EDIT);
        break;
    case B_ENV: go(G_ENV); break;
    case B_LFO: go(G_LFO); break;
    case B_FX: go(G_FX); break;
    case B_GLO:
        if (!sel) go(G_GLO);
        else if (stopped("PUIS SEL + GLO") && confirm(3, "NOUVEAU PROJET VIDE ?", "REFAIS POUR OUI")) project_new(), ui.dirty = 1, track_go(0), app_say("PROJET VIDE", "BLANCHES : LES PAS");
        break;
    case B_SEQ:
        if (!sel) go(G_SEQ);
        else if (stopped("PUIS SEL + SEQ") && confirm(4, "CHARGER LA DEMO ?", "REFAIS POUR OUI")) { static int autre; project_new(); LK((seq_init(1), autre ? seq_demo() : seq_morceau())); ui.dirty = 1, track_go(0), app_say(autre ? "DEMO HARDTEK" : "NUIT MENTALE", "SEL + PLAY : LE SONG"), autre = !autre; }
        break;
    case B_ARP:
        if (sel) { undo(1); break; }
        ui.notes = !ui.notes, release_all(), app_say(ui.notes ? "CLAVIER : NOTES" : "CLAVIER : PAS", ""); break;
    case B_SAVE:
        if (!sel) project_save();
        else if (m) app_say("ARRETE D'ABORD", "PUIS RELIS");
        else if (confirm(1, "RELIRE LA SAUVEGARDE ?", "REFAIS POUR OUI")) project_load(), ui.dirty = 0, track_go(ui.t), app_say("PROJET RELU", "");
        break;
    case B_PLAY:
        if (ui.rec && seq_take(2)) rec_stop();           /* la prise finie, on l'ecoute */
        if (m) LK(seq_play(0, 0));
        else if (sel || kind() == 'n') { LK(seq_play(2, sel ? 0 : ui.line)); if (!seq_mode()) app_say("SONG VIDE", "REGLE FOIS SUR 1"); }
        else LK(seq_play(1, 0));
        if (seq_mode() == 1 && !seq_used(seq_now(12))) app_say("PATTERN VIDE", "HOME, PUIS LES BLANCHES");
        ui.dh = ui.dm = 1, load_max = 0;
        break;
    case B_REC:
        if (sel) undo(-1);
        else if (kind() == 'p' && ui.none && !seq_used(seq_now(12))) app_say("CHOISIS D'ABORD", "UN PATTERN");
        else if (kind() == 'p') { if (confirm(2, "VIDER CE PATTERN ?", "REFAIS POUR OUI")) { ui.gest++, keep(H_PAT, seq_now(12), GESTE, 0); LK(seq_clear(seq_now(12))); ui.dirty = ui.dm = 1, app_say("PATTERN VIDE", ""); } }
        else if (ui.rec) rec_stop();
        else {
            LK(seq_take(0)); ui.rec = 1, ui.gest++, ui.dh = 1;
            if (!ui.notes) ui.notes = 1, release_all();  /* sans clavier de notes, rien a enregistrer */
            if (!keyboard()) ui.pg = 0;
            ui.dm = ui.dk = 1, app_say("PRET : JOUE", m && ui.t < SEQ_MEL ? "TES NOTES S'AJOUTENT" : m ? "TA PRISE REMPLACE LA PISTE" : "CA PART A LA 1RE NOTE");
        }
        break;
    case B_OCTDN: case B_OCTUP: {
        int d = b == B_OCTUP ? 1 : -1; char c[16];
        if (ui.held) step_add(SK_NOTE, 12 * d);
        else if (ui.notes) ui.oct = clamp(ui.oct + d, -2, 3), cats(c, ui.oct), app_say("OCTAVE", c);
        else ui.sp = clamp(ui.sp + d, 0, 3), catn(cat(catn(cat(c, "PAS "), ui.sp * 16 + 1), " A "), ui.sp * 16 + 16), app_say(c, ui.sp * 16 >= seq_track_get(seq_now(12), ui.t, TK_LEN) ? "UNE BLANCHE : ALLONGER" : ""), ui.dm = 1;
        ui.dh = 1;
        break;
    }
    default: break;
    }
}
/* enleve le pattern choisi : on passe sur un pattern vide, sans arreter la lecture ; il ne reste rien de l'ancien */
static int blank(void) { return ui.none && !seq_used(seq_now(12)); }
static void pattern_off(void)
{
    int i, m = seq_mode();
    for (i = SEQ_P - 1; i >= 0 && seq_used(i); i--) {}
    if (m || i < 0) LK(seq_play(0, 0));
    if (i < 0) { app_say("TOUT EST PLEIN", "REC DEUX FOIS : VIDER"); return; }
    LK(seq_select(i));
    if (m) LK(seq_play(1, 0));
    ui.none = 1, app_say("PATTERN ENLEVE", "");
}
static void white(int i, int sel)
{
    int m, p = seq_now(12); char c[24];
    if (sel && kind() == 'p' && blank()) { app_say("CHOISIS D'ABORD", "UN PATTERN"); return; }
    if (sel && kind() == 'p') {                          /* copie le pattern en cours ici */
        if (i == p || (seq_used(i) && !confirm(16 + i, "ECRASER CE PATTERN ?", "REFAIS POUR OUI"))) return;
        ui.gest++, keep(H_PAT, i, GESTE, 0);
        LK(seq_copy(p, i)); catn(cat(catn(c, p + 1), " > "), i + 1), app_say("PATTERN COPIE", c), ui.dirty = ui.dm = 1;
        return;
    }
    if (sel) {
        if (i < SEQ_T) track_go(i); else ui.sp = i - 12, ui.dm = 1;
        return;
    }
    switch (kind()) {
    case 'l':
        if (i < SEQ_T) { m = (seq_mode() ? live_now(LN_WANT) : live_now(LN_MUTE)) ^ 1 << i; LK(live_mute(m, !ui.now)); ui.dm = 1; }
        else if (!seq_mode()) app_say("DROP", "LANCE D'ABORD PLAY");
        else LK(live_drop(1 << (i - 12), ui.rise));
        return;
    case 'd': if (i < SEQ_T) LK(seq_cut(seq_cut_get() ^ 1 << i)); ui.dirty = ui.dm = 1; return;
    case 'n': if (i < SEQ_T) LK(seq_song_set(ui.line, seq_song_get(ui.line, 0), seq_song_get(ui.line, 1), seq_song_get(ui.line, 2) ^ 1 << i)); ui.dirty = ui.dm = 1; return;
    case 'p':
        if (seq_mode() == 2) app_say("LE SONG JOUE", "ARRETE D'ABORD");
        else {
            if (i == p && seq_now(15) == p) { if (seq_used(i)) pattern_off(); else ui.none = !ui.none; }                                         /* rappuyer enleve */
            else { if (!seq_used(i) || !blank()) ui.none = 0; LK(seq_select(i == seq_now(15) ? p : i)); }                                                                      /* celui qui attend : on y renonce */
            ui.dh = ui.dm = ui.dk = 1;
        }
        return;
    default: break;
    }
    m = (ui.held ? ui.hp : ui.sp) * 16 + i;
    if (!ui.held) ui.gest++, ui.hp = ui.sp, ui.hpat = p, ui.turned = 0, ui.was = 0, ui.held_at = plat_ms();
    if (m >= seq_track_get(ui.hpat, ui.t, TK_LEN)) keep(H_PAT, ui.hpat, GESTE, 0), track_grow(ui.hpat, ui.t, (m / 16 + 1) * 16);
    if (seq_step_get(ui.hpat, ui.t, m, SK_FLAGS) & SF_ON) ui.was |= 1u << i;
    else { keep(H_PAT, ui.hpat, GESTE, 0); LK(seq_step_set(ui.hpat, ui.t, m, SK_FLAGS, seq_step_get(ui.hpat, ui.t, m, SK_FLAGS) | SF_ON)); ui.dirty = 1; }
    ui.held |= 1u << i, ui.dm = ui.dk = 1;
}
static void white_up(int i)
{
    if (!(ui.held >> i & 1u)) return;
    if ((ui.was >> i & 1u) && !ui.turned && plat_ms() - ui.held_at < 600u) keep(H_PAT, ui.hpat, GESTE, 0), step_wipe(ui.hpat, ui.t, ui.hp * 16 + i), ui.dirty = 1;
    ui.held &= ~(1u << i), ui.dm = ui.dk = 1;
}
static void mute_flip(int t) { int m = (seq_mode() ? live_now(LN_WANT) : live_now(LN_MUTE)) ^ 1 << t; LK(live_mute(m, !ui.now)); app_say(SEQ_TRACKS[t], !ui.now && seq_mode() ? (m >> t & 1 ? "COUPEE A LA MESURE" : "REVIENT A LA MESURE") : m >> t & 1 ? "COUPEE" : "REVIENT"), ui.dm = 1; }
static int has_fill(void) { int t, s, c, p = seq_now(12); for (t = 0; t < SEQ_T; t++) for (s = 0; s < SEQ_S; s++) if ((c = seq_step_get(p, t, s, SK_COND)) == C_FILL || c == C_NFILL) return 1; return 0; }
static void pattern_go(int i) { char c[16]; if (seq_mode() == 2) { app_say("LE SONG JOUE", "ARRETE D'ABORD"); return; } LK(seq_select(i)); ui.none = 0, catn(cat(c, "PATTERN "), i + 1), app_say(c, seq_mode() && i != seq_now(12) ? "A LA FIN DU PATTERN" : seq_used(i) ? "" : "VIDE"), ui.dm = ui.dk = 1; }
static int combo(int i)                                  /* HOME tenu : les blanches choisissent le pattern ; GLO tenu : elles coupent les pistes. La page ne change pas */
{
    int b = ui.btn >> B_HOME & 1u ? B_HOME : ui.btn >> B_GLO & 1u ? B_GLO : -1;
    if (b < 0) return 0;
    if (ui.back >= 0) ui.pg = ui.back, ui.back = -1;
    ui.help = b, ui.dh = ui.dm = ui.dk = 1;
    if (b == B_HOME) pattern_go(i); else if (i < SEQ_T) mute_flip(i);
    return 1;
}
static void black(int i)
{
    if (ui.held) {
        int k, id;
        if (i < 2) step_add(SK_FLAGS, i ? SF_SLIDE : SF_ACC);
        else if (i < 4) step_add(SK_GATE, i == 2 ? -1 : 1);
        else if (i < 6) step_add(SK_MICRO, i == 4 ? -1 : 1);
        else if (i == 6) { keep(H_PAT, ui.hpat, GESTE, 0); for (k = 0; k < 16; k++) if (ui.held >> k & 1u) for (id = 0; id < LOCK_N; id++) LK(seq_lock(ui.hpat, ui.t, ui.hp * 16 + k, id, -1)); ui.turned = ui.dirty = ui.dm = ui.dk = 1, app_say("VERROUS ENLEVES", ""); }
        return;
    }
    if (i == 0) { LK(seq_fill(1)); app_say("FILL", has_fill() ? "TANT QUE TU TIENS" : "AUCUN PAS REGLE SUR FILL"); }
    else if (i == 1) set(X_RISE, !ui.rise), app_say("MONTEE", ui.rise ? "OUI" : "NON");
    else if (i == 2) { app_say(live_now(LN_DROP) ? "FIN DU DROP" : "PAS DE DROP EN COURS", ""); LK(live_drop(0, 0)); }
    else if (i == 3) ui.now = !ui.now, app_say("MUTES", ui.now ? "TOUT DE SUITE" : "A LA MESURE");
    else if (i == 4) undo(-1);
    else if (i == 5) mute_flip(ui.t);
    else if (i == 6) {                                   /* le pattern rempli suivant */
        int k, p = seq_now(15);
        for (k = 1; k < SEQ_P && !seq_used((p + k) % SEQ_P); k++) {}
        if (k < SEQ_P) pattern_go((p + k) % SEQ_P); else app_say("PAS D'AUTRE PATTERN", "HOME + UNE BLANCHE");
    }
    else if (i >= 7 && !seq_mode()) app_say("STUTTER", "LANCE D'ABORD PLAY");
    else if (i >= 7) { static const char *const S[4] = {"1/8", "1/16", "1/32", "1/64"}; ui.stut = i; LK(live_stutter(i - 6)); app_say("STUTTER", S[i - 7]); }
    ui.dm = 1;
}
static void black_up(int i) { if (i == 0) LK(seq_fill(0)); if (i == ui.stut) { ui.stut = -1; LK(live_stutter(0)); } ui.dm = 1; }
static void note_down(int k)
{
    int n = clamp(k - 7 + 12 * ui.oct, -36, 60), kick = ui.t < 2 || engine() == ENG_KICK, s = -1;           /* le DO du milieu joue la note de base du son */
    if (ui.rec) keep(H_PAT, seq_now(12), GESTE, 0);
    if (ui.nkey >= 0 && ui.nt != ui.t) LK((seq_rec_end(0), seq_hand(ui.nt, 0)));  /* la note d'avant, sur une autre piste */
    LK((s = ui.rec ? seq_rec(ui.t, n, 0) : -1, seq_hand(ui.t, 1), track_on(seq_track(ui.t), patch_root(seq_kit(ui.t)) + (float)n, .6f, 0), kick ? seq_kick() : (void)0));          /* la force d'un pas : on reentend ce qu'on a joue */
    ui.nkey = k, ui.nt = ui.t;
    if (s >= 0) ui.sp = s / 16, ui.dirty = ui.dm = ui.dh = 1;
}
static void note_up(int k)
{
    if (k != ui.nkey) return;
    LK((seq_rec_end(0), seq_hand(ui.nt, 0)));            /* la piste choisie a pu changer entre-temps */
    ui.nkey = -1;
}
/* l'animation de demarrage (fm1/demarrage.gif, tools/anim.py) : quatre tours, ou jusqu'a la premiere touche */
enum { INTRO_TOURS = 4, INTRO_Y = (240 - ANIM_H) / 2 };
static uint8_t intro;                                    /* 2 : elle joue ; 1 : a effacer ; 0 : finie */
static uint32_t intro_at;
static void anim_draw(int k)
{
    const uint8_t *a = ANIM, *b = ANIM + ANIM_AT[k]; int y, i, j, r, h;
    for (y = 0; y < ANIM_H; y += h) {                    /* par bandes : la toile ne fait pas tout l'ecran */
        h = ANIM_H - y > 80 ? 80 : ANIM_H - y, cv_begin(ANIM_W, (uint32_t)h, C_BLACK);
        for (r = 0; r < h; r++) {
            uint16_t *o = cv_px + r * ANIM_W;
            for (i = *a++; i; i--, a += 3) for (j = 0; j < a[1]; j++) o[a[0] + j] = ANIM_PAL[a[2]];
            if (k) for (i = *b++; i; i--, b += 3) for (j = 0; j < b[1]; j++) o[b[0] + j] = ANIM_PAL[b[2]];
        }
        cv_blit((240 - ANIM_W) / 2, (uint32_t)(INTRO_Y + y));
    }
}
void app_splash(void) { lcd_fill(0, 0, 240, 240, C_BLACK), anim_draw(0); }
static int intro_frame(void)                             /* 1 : l'ecran est a elle */
{
    static int last = -1; int k = (int)((plat_ms() - intro_at) / ANIM_MS);
    if (intro == 2 && (k >= ANIM_N * INTRO_TOURS || ui.msg_until)) intro = 1;
    if (intro == 2) { if (k != last) last = k, anim_draw(k % ANIM_N); return 1; }
    if (intro) {
        intro = 0, lcd_fill(0, 0, 240, 240, C_BLACK), ui.dh = ui.dm = ui.dk = 1;
        if (!ui.loaded && !ui.msg_until) app_say("PROJET VIDE", "SEL + SEQ : LA DEMO"), ui.msg_until += 1600u;
    }
    return 0;
}
static void input(void)
{
    static uint8_t role[NKEYS];                          /* ce que la touche a declenche : 1 blanche, 2 noire, 3 note */
    uint32_t keys = plat_keys(), btn = plat_buttons(), sel = btn >> B_SEL & 1u; int k, i, e;
    if (ui.rec && seq_take(2) == 2) rec_stop();          /* pleine : quatre mesures */
    if (intro && (keys | btn)) intro = 1;                /* la touche fait aussi son effet */
    if ((btn ^ ui.btn) >> B_SEL & 1u) ui.dm = 1;
    for (k = 0; k < NB; k++) if ((btn >> k & 1u) && !(ui.btn >> k & 1u)) {
        ui.btn |= 1u << k, ui.back = (k == B_HOME || k == B_GLO) && !sel ? ui.pg : -1;
        ui.hb = k == B_SEL || k == B_OCTDN || k == B_OCTUP || sel ? -1 : k, ui.hb_at = plat_ms();
        if (k != B_SEL) button(k, (int)sel);
    }
    ui.btn = btn;
    if (ui.hb >= 0 && !(btn >> ui.hb & 1u)) ui.hb = -1;
    if (ui.hb >= 0 && ui.help < 0 && plat_ms() - ui.hb_at > (ui.hb == B_HOME || ui.hb == B_GLO ? 300u : 700u)) ui.help = ui.hb, ui.dm = 1;
    if (ui.help >= 0 && !(btn >> ui.help & 1u)) ui.help = -1, ui.dm = ui.dk = 1;
    for (k = 0; k < NKEYS; k++) {
        int down = (int)(keys >> k & 1u), w = -1, b = -1;
        if (down == (int)(ui.keys >> k & 1u)) continue;
        for (i = 0; i < 16; i++) if (WK[i] == k) w = i;
        for (i = 0; i < 11; i++) if (BK[i] == k) b = i;
        if (down) {
            if (w >= 0 && !sel && combo(w)) role[k] = 0;
            else if (w >= 0 && (sel || !keyboard())) role[k] = sel ? 0 : 1, white(w, (int)sel);
            else if (keyboard() && !sel) role[k] = 3, note_down(k);
            else if (b >= 0) role[k] = 2, black(b);
        } else {
            if (role[k] == 1 && w >= 0) white_up(w); else if (role[k] == 2 && b >= 0) black_up(b); else if (role[k] == 3) note_up(k);
            role[k] = 0;
        }
    }
    ui.keys = keys;
    if ((e = plat_enc(EN_SELECT))) { if (ui.held) step_add(SK_ROLL, e); else track_go(((ui.t + e) % SEQ_T + SEQ_T) % SEQ_T); }
    if ((e = plat_enc(EN_ALGO))) {
        if (ui.held) step_add(SK_NOTE, e);
        else if (usable(P_ALGO)) { char c[12]; set(P_ALGO, get(P_ALGO, 0) + e), catn(c, get(P_ALGO, 0) + 1), app_say("CABLAGE", c); }
        else app_say("PAS DE CABLAGE ICI", ENG_NAMES[engine()]);
    }
    if ((e = plat_enc(EN_PRESET))) { if (ui.held) step_add(SK_COND, e); else preset_step(clamp(e, -4, 4)); }
    for (i = 0; i < 4; i++) if ((e = plat_enc(EN_K1 + i))) {
        int id = PAGES[ui.pg].id[i], a = e < 0 ? -e : e;
        if (usable(id)) set(id, get(id, 0) + (hi(id) - lo(id) > 60 ? e * (a > 3 ? 4 : a) : e));
    }
}
void app_input_only(void) { input(); }

/* --------------------------------------------------------------- l'ecran --- */
#define ORANGE RGB(255, 90, 46)
static void draw_head(void)
{
    char b[40]; int32_t x; int p = seq_now(12), w = seq_now(15), m = seq_mode();
    if (ui.msg_until) {
        cv_begin(240, 34, ORANGE);
        mid(4, 232, ui.msg[1][0] ? 0 : 8, &FONT_B, ui.msg[0], C_BLACK);
        if (ui.msg[1][0]) mid(4, 232, 17, &FONT_XS, ui.msg[1], C_BLACK);
        cv_blit(0, 0);
        return;
    }
    cv_begin(240, 34, C_BLACK);
    catn(cat(b, "P"), p + 1);
    if (m != 2 && w != p) catn(cat(b + (p > 8 ? 3 : 2), ">"), w + 1);
    x = cv_text(4, 0, &FONT_B, b, m ? C_WHITE : C_GRAY);
    if (m == 2) catn(cat(b, "L"), seq_now(13) + 1), cv_text(x + 6, 3, &FONT_XS, b, C_HI);
    cat(b, SEQ_TRACKS[ui.t]), mid(70, 100, 0, &FONT_B, b, ORANGE);
    cat(catn(b, seq_bpm_get()), " BPM"), x = text_w(&FONT_B, b), cv_text(236 - x, 0, &FONT_B, b, C_GRAY);
    cat(b, seq_kit(ui.t)->name), txt(4, 17, &FONT_XS, b, C_HI, 120);
    if (PAGES[ui.pg].g == G_HOME) catn(cat(catn(cat(b, "PAS "), ui.sp * 16 + 1), "-"), ui.sp * 16 + 16); else cat(b, PAGES[ui.pg].title);
    x = text_w(&FONT_XS, b), txt(236 - x, 17, &FONT_XS, b, C_GRAY, 110);
    cv_rect(0, 33, 240, 1, C_LINE);
    cv_blit(0, 0);
}
static void draw_knobs(void)
{
    int i; char b[24];
    cv_begin(240, 56, C_BLACK);
    for (i = 0; i < 4; i++) {
        int id = PAGES[ui.pg].id[i], v, l, a = lo(id), z = hi(id), x = i * 60; const felucca_font_t *f = &FONT_M;
        cv_rect(x + 2, 0, 56, 1, C_LINE);
        if (!usable(id)) continue;
        v = get(id, &l), value(b, id, v);
        mid(x + 2, 56, 3, &FONT_XS, label(id), l ? ORANGE : C_GRAY);
        if (text_w(f, b) > 56) f = &FONT_B;
        if (text_w(f, b) > 56) f = &FONT_XS;
        mid(x + 1, 58, f == &FONT_M ? 18 : 23, f, b, l ? ORANGE : C_WHITE);
        cv_rect(x + 6, 49, 48, 3, C_LINE), cv_rect(x + 6, 49, z > a ? 48 * (v - a) / (z - a) : 0, 3, l ? ORANGE : C_AMB);
    }
    cv_blit(0, 184);
}
static void draw_grid(void)                              /* douze pistes, seize pas */
{
    int t, i, p = pat(), m = live_now(LN_MUTE); char b[16]; uint16_t lk[SEQ_T] = {0}; const pat_t *q = seq_pat_at(p);
    for (i = 0; i < q->nl; i++) if (q->l[i].s >> 4 == ui.sp) lk[q->l[i].t] |= (uint16_t)(1u << (q->l[i].s & 15));          /* les pas verrouilles, lus une seule fois */
    for (t = 0; t < SEQ_T; t++) {
        int y = 2 + t * 12, len = seq_track_get(p, t, TK_LEN), at = seq_now(t), off = m >> t & 1;
        if (t == ui.t) cv_rect(0, y - 1, 240, 12, C_LINE), cv_rect(0, y - 1, 2, 12, ORANGE);
        cat(b, SEQ_TRACKS[t]), txt(5, y - 1, &FONT_T, b, off ? C_DIM : t == ui.t ? C_WHITE : C_GRAY, 50);
        for (i = 0; i < 16; i++) {
            int s = ui.sp * 16 + i, f = seq_step_get(p, t, s, SK_FLAGS), x = 57 + i * 11 + i / 4 * 2; uint16_t c;
            if (s >= len) { cv_rect(x, y + 8, 9, 1, t == ui.t ? C_GRAY : C_DIM); if (seq_step_get(p, t, step_src(p, t, s), SK_FLAGS) & SF_ON) cv_rect(x + 3, y + 3, 3, 4, C_GRAY); continue; }        /* un point : elle se repete */
            c = f & SF_ON ? (off ? C_GRAY : f & SF_ACC ? C_HI : C_AMB) : t == ui.t ? C_DIM : C_LINE;
            if (at == s) c = f & SF_ON ? C_WHITE : C_GRAY;
            cv_rect(x, y + 1, 9, 8, c);
            if ((t == ui.t || (f & SF_ON)) && (lk[t] >> i & 1)) cv_rect(x + 3, y + 3, 3, 3, ORANGE);
        }
    }
}
static void draw_step(void)                              /* le pas tenu */
{
    int s = first_held(), p = ui.hpat, t = ui.t, f = seq_step_get(p, t, s, SK_FLAGS), y = 22, i; char b[32], v[24];
    static const char *const N[6] = {"ALGORITHM", "PRESETS", "SELECT", "NOIRES 3-4", "NOIRES 5-6", "NOIRE 7"}, *const W[6] = {"NOTE", "JOUE", "ROULEMENT", "DUREE", "DECALAGE", "VERROUS"};
    catn(cat(b, "PAS "), s + 1), cv_text(4, 0, &FONT_B, b, ORANGE);
    cv_text(92, 2, &FONT_XS, "ACCENT", f & SF_ACC ? C_WHITE : C_DIM), cv_text(150, 2, &FONT_XS, "GLISSE", f & SF_SLIDE ? C_WHITE : C_DIM), cv_text(200, 2, &FONT_XS, "N 1-2", C_DIM);
    for (i = 0; i < 6; i++, y += 20) {
        int k = i == 0 ? seq_step_get(p, t, s, SK_NOTE) : i == 1 ? seq_step_get(p, t, s, SK_COND) : i == 2 ? seq_step_get(p, t, s, SK_ROLL) : i == 3 ? seq_step_get(p, t, s, SK_GATE) : i == 4 ? seq_step_get(p, t, s, SK_MICRO) : seq_locks(p, t, s);
        if (i == 0) cats(v, k); else if (i == 1) cond_text(v, k); else if (i == 2) { if (k > 1) cat(catn(v, k), " COUPS"); else cat(v, "NON"); }
        else if (i == 3) cat(catf(v, (float)k / 8, 2), " PAS"); else if (i == 4) cat(cats(v, k), "/48"); else catn(v, k);
        cv_text(6, y + 2, &FONT_XS, W[i], C_GRAY), txt(84, y, &FONT_B, v, C_WHITE, 84), cv_text(236 - text_w(&FONT_XS, N[i]), y + 2, &FONT_XS, N[i], C_DIM);
    }
}
static void draw_scope(int y, int h)
{
    int x, a, b = 0;
    if (scope_n < 240) return;
    cv_rect(0, y + h / 2, 240, 1, C_LINE);
    for (x = 0; x < 240; x++) { a = y + h / 2 - clamp(scope[x] * h / 20000, -h / 2, h / 2 - 1); if (x) cv_line(x - 1, b, x, a, C_AMB); b = a; }
}
static void draw_wires(void)                             /* qui module qui, d'apres la table du moteur */
{
    static const algo_t FIXED[ENG_N] = {{{0}, 0, 0}, {{2, 0, 0, 0}, 5, 0}, {{2, 0, 0, 0}, 1, 0}, {{4, 4, 0, 0}, 3, 0}, {{2, 0, 0, 0}, 1, 1}};

    static const uint8_t COUNT[ENG_N] = {4, 3, 2, 3, 2};
    int e = engine(), n = COUNT[e], i, j, r, col[4], y[4], cnt[4] = {0}, k[4] = {0}, focus = PAGES[ui.pg].arg - 1; algo_t g = e == ENG_SINE4 ? ALGOS[get(P_ALGO, 0)] : FIXED[e]; char b[16];
    if (e == ENG_SINE4 && g.ring) g.mod[0] = 2, g.mod[2] = 8, g.out = 5;
    for (i = 0; i < 4; i++) col[i] = 3;
    for (r = 0; r < 4; r++) for (i = 0; i < n; i++) for (j = 0; j < n; j++) if ((g.mod[i] >> j & 1) && !(g.out >> j & 1) && col[j] > col[i] - 1) col[j] = col[i] - 1;
    for (i = 0; i < n; i++) cnt[col[i]]++;
    for (i = 0; i < n; i++) y[i] = 2 + (2 * k[col[i]]++ + 1) * 44 / cnt[col[i]];
    for (i = 0; i < n; i++) for (j = 0; j < n; j++) if (g.mod[i] >> j & 1) {
        if (g.out >> j & 1) cv_line(4 + col[j] * 58 + 25, y[j] + 9, 4 + col[i] * 58 + 25, y[i] + 14, C_AMB), cv_line(4 + col[i] * 58 + 25, y[i] + 14, 4 + col[i] * 58 + 25, y[i] + 9, C_AMB);       /* la boucle */
        else cv_line(4 + col[j] * 58 + 50, y[j], 4 + col[i] * 58, y[i], g.ring ? ORANGE : C_AMB);
    }
    for (i = 0; i < n; i++) {
        int x = 4 + col[i] * 58, on = i == focus; char *o;
        if (g.out >> i & 1) cv_rect(x + 50, y[i], 6, 2, C_HI);
        cv_rect(x, y[i] - 9, 50, 18, on ? ORANGE : C_DIM), cv_rect(x + 1, y[i] - 8, 48, 16, on ? ORANGE : C_BLACK);
        o = cat(b, PARTS[e][i]);
        if (e == ENG_SINE4) value(cat(o, " "), O(i, O_RATIO), get(O(i, O_RATIO), 0));
        mid(x + 1, 48, y[i] - 8, &FONT_T, b, on ? C_BLACK : C_WHITE);
    }
    draw_scope(98, 50);
}
static void draw_env(int n)
{
    int i, x = 10, y = 120, nx, ny; float a, d, s = 0, r = 0; int px[5], py[5];
    a = (float)get(n < 4 ? O(n, O_ATT) : P_MATT, 0), d = (float)get(n < 4 ? O(n, O_DEC) : P_MDEC, 0);
    if (n < 4 && usable(O(n, O_SUS))) s = (float)get(O(n, O_SUS), 0) / 127, r = (float)get(O(n, O_REL), 0);
    px[0] = 10, py[0] = 130, px[1] = 10 + (int)(a * .42f), py[1] = 14, px[2] = px[1] + 4 + (int)(d * .42f), py[2] = 130 - (int)(116 * s * s);
    px[3] = r > 0 || s > 0 ? px[2] + 34 : px[2], py[3] = py[2], px[4] = px[3] + (int)(r * .42f) + (s > 0 ? 2 : 0), py[4] = 130;
    cv_rect(6, 131, 228, 1, C_DIM);
    for (i = 0; i < 5; i++) { nx = px[i], ny = py[i]; if (i) cv_line(x, y, nx, ny, C_HI), cv_line(x, y + 1, nx, ny + 1, C_HI), cv_rect(nx - 2, ny - 2, 5, 5, ORANGE); x = nx, y = ny; }
}
static void draw_lfo(int n)
{
    int w = get(n ? P_L2WAVE : P_L1WAVE, 0), x, y, b = 0, i, l = 0; uint32_t h = 7; char s[40]; const patch_t *k = seq_kit(ui.t);
    cv_rect(0, 46, 240, 1, C_LINE);
    for (x = 0; x < 240; x++) {
        float p = (float)(x % 80) / 80, v;
        if (!(x % 20)) h = h * 1664525u + 1013904223u;
        v = w == 0 ? sin1(p) : w == 1 ? (p < .5f ? 4 * p - 1 : 3 - 4 * p) : w == 2 ? 1 - 2 * p : w == 3 ? (p < .5f ? 1.0f : -1.0f) : (float)(h >> 24) / 127.5f - 1;
        y = 46 - (int)(v * 38);
        if (x) cv_line(x - 1, b, x, y, C_HI);
        b = y;
    }
    for (i = 0; i < 6 && l < 3; i++) if (k->c[i].src == SRC_LFO1 + n && k->c[i].amt) cats(cat(cat(cat(s, "> "), DST_NAMES[k->c[i].dst]), "  "), k->c[i].amt), cv_text(8, 94 + 17 * l++, &FONT_XS, s, C_WHITE);
    if (!l) cv_text(8, 94, &FONT_XS, "NE BOUGE RIEN : LFO, PAGE CONNEXIONS", C_GRAY);
}
static void draw_conns(void)
{
    int i; char b[24]; const patch_t *k = seq_kit(ui.t);
    for (i = 0; i < 6; i++) {
        int y = 4 + i * 23; conn_t c = k->c[i]; uint16_t w = c.src && c.amt ? C_WHITE : C_DIM;
        if (i == ui.conn) cv_rect(0, y - 2, 240, 21, C_LINE), cv_rect(0, y - 2, 3, 21, ORANGE);
        catn(b, i + 1), cv_text(8, y, &FONT_B, b, C_GRAY), cat(b, SRC_NAMES[c.src]), txt(24, y + 1, &FONT_XS, b, w, 66);
        cat(cat(b, "> "), DST_NAMES[c.dst]), txt(92, y + 1, &FONT_XS, b, w, 104), cats(b, c.amt), cv_text(236 - text_w(&FONT_B, b), y, &FONT_B, b, w);
    }
}
static void tile(int i, int cols, int w, int h, int y0, const char *s, uint16_t bg, uint16_t fg) { int x = 2 + i % cols * (w + 3), y = y0 + i / cols * (h + 3); cv_rect(x, y, w, h, bg), mid(x, w, y + h / 2 - 8, &FONT_XS, s, fg); }
static void draw_tiles(int mask, int next, uint16_t off)          /* les douze pistes ; mask : coupees ; next : ce qui viendra a la mesure */
{
    int i; char b[16];
    for (i = 0; i < SEQ_T; i++) { int m = mask >> i & 1; cat(b, SEQ_TRACKS[i]), tile(i, 4, 56, 24, 2, b, m ? off : C_AMB, m ? C_GRAY : C_BLACK); if ((mask ^ next) >> i & 1) cv_rect(2 + i % 4 * 59, 2 + i / 4 * 27 + 21, 56, 3, ORANGE); }
}
static void draw_live(void)
{
    int d = live_now(LN_DROP), i, st = live_now(LN_STUT); char b[32];
    static const char *const D[4] = {"DROP 1", "DROP 2", "DROP 4", "DROP 8"}, *const S[4] = {"1/8", "1/16", "1/32", "1/64"};
    draw_tiles(live_now(LN_MUTE), live_now(LN_WANT), C_LINE);
    for (i = 0; i < 4; i++) tile(i, 4, 56, 18, 86, D[i], C_LINE, C_WHITE);
    if (d) cat(catn(cat(b, d == 1 ? "DROP DANS " : "RETOUR DANS "), live_now(LN_LEFT)), " PAS"), mid(0, 240, 106, &FONT_B, b, ORANGE);
    else mid(0, 240, 108, &FONT_XS, ui.now ? "MUTES TOUT DE SUITE" : "MUTES A LA MESURE", C_GRAY);
    for (i = 0; i < 4; i++) tile(i, 4, 56, 18, 126, S[i], st && ui.stut == 7 + i ? ORANGE : C_LINE, st && ui.stut == 7 + i ? C_BLACK : C_GRAY);
}
static void draw_patterns(const char *foot)
{
    int i, p = blank() ? -1 : seq_now(12), w = blank() && seq_now(15) == seq_now(12) ? -1 : seq_now(15); char b[8];
    for (i = 0; i < SEQ_P; i++) { int u = seq_used(i); catn(b, i + 1), tile(i, 4, 56, 28, 2, b, i == p ? ORANGE : i == w ? C_HI : u ? C_DIM : C_LINE, i == p || i == w ? C_BLACK : u ? C_WHITE : C_GRAY); }
    mid(0, 240, 128, &FONT_XS, foot, C_GRAY);
}
static void draw_song(void)
{
    int i, t, at = seq_now(13), top = clamp(ui.line - 3, 0, SEQ_SONG - 7); char b[24];
    for (i = 0; i < 7; i++) {
        int l = top + i, y = 2 + i * 20, r = seq_song_get(l, 1), m = seq_song_get(l, 2); uint16_t c = r ? C_WHITE : C_DIM;
        if (l == ui.line) cv_rect(0, y - 1, 240, 19, C_LINE), cv_rect(0, y - 1, 3, 19, ORANGE);
        catn(b, l + 1), cv_text(8, y, &FONT_XS, b, l == at ? ORANGE : C_GRAY);
        if (!r) { cv_text(36, y, &FONT_XS, "FIN", c); continue; }
        catn(cat(b, "P"), seq_song_get(l, 0) + 1), cv_text(36, y, &FONT_B, b, c), catn(cat(b, "X"), r), cv_text(76, y, &FONT_B, b, c);
        for (t = 0; t < SEQ_T; t++) cv_rect(112 + t * 10, y + 4, 8, 9, m >> t & 1 ? C_DIM : C_AMB);
    }
}
static void draw_tempo(void)
{
    char b[24]; int n = seq_locks(pat(), 0, -1);
    catn(b, seq_bpm_get()), mid(0, 240, 14, &FONT_L, b, C_WHITE), mid(0, 240, 48, &FONT_XS, "BPM", C_GRAY);
    cat(catn(cat(catn(cat(b, "CHARGE "), (int)plat_cpu_pct()), "%  POINTE "), (int)(load_max / 1393u)), "%"), mid(0, 240, 76, &FONT_B, b, C_AMB);
    cat(catn(cat(b, "VERROUS "), n), " / 512"), mid(0, 240, 98, &FONT_B, b, C_AMB);
    if (plat_cpu2_on()) cat(b, seq_eco ? "2 COEURS, ALLEGE" : "2 COEURS"); else catn(cat(b, "1 COEUR, CODE "), plat_cpu2_gave_up());
    mid(0, 240, 61, &FONT_XS, b, plat_cpu2_on() ? C_GRAY : ORANGE);
    mid(0, 240, 122, &FONT_XS, ui.dirty ? "PAS ENCORE SAUVE" : ui.loaded ? "PROJET SAUVE" : "PROJET VIDE", ui.dirty ? ORANGE : C_GRAY);
}
static void draw_pick(void)                              /* SEL tenu */
{
    int i; char b[16];
    for (i = 0; i < SEQ_T; i++) cat(b, SEQ_TRACKS[i]), tile(i, 4, 56, 28, 2, b, i == ui.t ? ORANGE : C_DIM, i == ui.t ? C_BLACK : C_WHITE);
    for (i = 0; i < 4; i++) cat(catn(cat(catn(b, i * 16 + 1), "-"), i * 16 + 16), ""), tile(12 + i, 4, 56, 28, 2, b, i == ui.sp ? C_HI : C_LINE, i == ui.sp ? C_BLACK : C_GRAY);
    mid(0, 240, 128, &FONT_XS, "REC ANNULER   ARP REFAIRE   EDIT HASARD", C_GRAY);
}
static void draw_help(void)                              /* le bouton tenu dit ce qu'il fait */
{
    static const struct { uint8_t b; const char *s[8]; } T[] = {
        {B_EDIT, {"EDIT : LE SON", "REAPPUIE : PAGE SUIVANTE", "ONDE : SINUS, TRI, SCIE, CARRE", "PRESETS : UN AUTRE SON", "SEL + EDIT : SON AU HASARD"}},
        {B_ENV, {"ENV : LES ENVELOPPES", "REAPPUIE : SINUS SUIVANT", "ATTAQUE, DECLIN, MAINTIEN,", "RELACHE : LA DUREE DU SON"}},
        {B_LFO, {"LFO : CE QUI BOUGE", "REAPPUIE : LFO 2, CONNEXIONS", "CONNEXIONS : CHOISIS LA SOURCE,", "LA CIBLE ET LA QUANTITE"}},
        {B_FX, {"FX : LES EFFETS", "REAPPUIE : PAGE SUIVANTE", "FILTRE ET DISTORSION", "SORTIE : VOLUME, SIDECHAIN", "ESPACE : ECHO, REVERB, LARGEUR", "LARSEN, ET LE TYPE DE FILTRE"}},
        {B_SEQ, {"SEQ : PATTERNS ET SONG", "BLANCHE : CHOISIT UN PATTERN", "SEL + BLANCHE : COPIE ICI", "REC DEUX FOIS : VIDE", "SEL + SEQ : MORCEAU DEMO"}},
        {B_ARP, {"ARP : PAS OU NOTES", "NOIRES, HORS CLAVIER DE NOTES :", "1 FILL   2 MONTEE   3 FIN DROP", "4 MUTES   5 ANNULER   6 COUPER", "7 PATTERN SUIVANT   8-11 STUTTER", "SEL + ARP : REFAIRE"}},
        {B_SAVE, {"SAVE : GARDER", "GARDE LE PROJET (A L'ARRET)", "SEL + SAVE : RELIRE", "SEL + GLO : NOUVEAU PROJET"}},
        {B_PLAY, {"PLAY : LANCER, ARRETER", "SEL + PLAY : LE SONG"}},
        {B_REC, {"REC : ENREGISTRER", "JOUE : CA PART A LA 1RE NOTE", "REC OU PLAY : FIN DE LA PRISE", "QUATRE MESURES AU PLUS", "SEL + REC : ANNULER"}},
    };
    int i, j;
    if (ui.help == B_HOME) { draw_patterns("BLANCHE : PATTERN, SANS QUITTER LA PAGE"); return; }
    if (ui.help == B_GLO) { draw_tiles(live_now(LN_MUTE), live_now(LN_WANT), C_LINE), mid(0, 240, 94, &FONT_XS, "BLANCHE : COUPE UNE PISTE", C_WHITE), mid(0, 240, 114, &FONT_XS, "SEL + GLO : NOUVEAU PROJET", C_GRAY); return; }
    for (i = 0; i < (int)(sizeof T / sizeof T[0]); i++) if (T[i].b == ui.help) {
        cv_text(6, 2, &FONT_B, T[i].s[0], ORANGE);
        for (j = 1; j < 8 && T[i].s[j]; j++) txt(6, 8 + 20 * j, &FONT_XS, T[i].s[j], C_WHITE, 230);
    }
}
static void draw_main(void)
{
    const page_t *p = &PAGES[ui.pg];
    cv_begin(240, 144, C_BLACK);
    if (ui.help >= 0) draw_help();
    else if ((ui.btn >> B_SEL & 1u) && p->kind != 'p') draw_pick();
    else if (ui.held) draw_step();
    else switch (p->kind) {
    case 'g': draw_grid(); break;
    case 'l': draw_live(); break;
    case 'w': draw_wires(); break;
    case 's': draw_scope(10, 124); break;
    case 'e': draw_env(p->arg); break;
    case 'o': draw_lfo(p->arg); break;
    case 'c': draw_conns(); break;
    case 't': draw_tempo(); break;
    case 'd': draw_tiles(seq_cut_get(), seq_cut_get(), C_LINE), mid(0, 240, 96, &FONT_XS, "EN GRIS : CE QUE LE DROP COUPE", C_GRAY); break;
    case 'p': draw_patterns("REAPPUIE : ENLEVE   REC : VIDER"); break;
    default: draw_song();
    }
    cv_blit(0, 37);
}
static void lights(void)
{
    static const uint8_t B[8] = {B_HOME, B_HOME, B_EDIT, B_ENV, B_LFO, B_FX, B_GLO, B_SEQ};
    static uint32_t old[4] = {~0u, ~0u, ~0u, ~0u}; uint32_t b, k = 0, d = 0, all; int i, p = pat(), at = seq_now(ui.t), m; const int q = ui.help == B_HOME ? 'p' : ui.help == B_GLO ? 'l' : kind();
    b = 1u << B[PAGES[ui.pg].g] | (ui.btn & 1u << B_SEL) | (seq_mode() ? LED_PLAY_GREEN : 0) | (uint32_t)ui.rec << B_REC | (uint32_t)ui.notes << B_ARP | (uint32_t)ui.dirty << B_SAVE;
    if ((ui.btn >> B_SEL & 1u) && q != 'p') k = 1u << WK[ui.t] | 1u << WK[12 + ui.sp];
    else if (q == 'l' || q == 'd' || q == 'n') {
        m = q == 'l' ? live_now(LN_MUTE) : q == 'd' ? seq_cut_get() : seq_song_get(ui.line, 2);
        for (i = 0; i < SEQ_T; i++) if (!(m >> i & 1)) k |= 1u << WK[i];
        if (q == 'l' && ui.help < 0) for (i = 12; i < 16; i++) d |= 1u << WK[i];
    } else if (q == 'p') for (i = 0; i < 16; i++) { if ((i == seq_now(12) && !blank()) || (i == seq_now(15) && !(blank() && i == seq_now(12)))) k |= 1u << WK[i]; else if (seq_used(i)) d |= 1u << WK[i]; }
    else if (keyboard()) { k = ui.keys, d = 1u << 7 | 1u << 19; }
    else {
        for (i = 0; i < 16; i++) { int s = (ui.held ? ui.hp : ui.sp) * 16 + i, on = seq_step_get(p, ui.t, s, SK_FLAGS) & SF_ON; if (s == at) on = !on; if (on) k |= 1u << WK[i]; else if (!(i & 3)) d |= 1u << WK[i]; }
        if (ui.held) d |= 1u << BK[0] | 1u << BK[1];
    }
    all = (1u << NB) - 1u;
    if (b != old[0] || k != old[1] || d != old[2]) old[0] = b, old[1] = k, old[2] = d, plat_lights(b, k, all & ~b, d, 1);
}
void app_init(void)
{
#ifndef SITE                                             /* l'emulateur, lui, va bien plus vite avec un seul coeur */
    if (!plat_cpu2_set(1)) seq_two = plat_cpu2_run, seq_join = plat_cpu2_wait, seq_ticks = plat_ticks24;
#endif
    preset_sort(), samples_load(res_open(&RES)), project_load();
}
#ifdef SITE
void app_loop(void) { uint32_t t = plat_ms(); while (plat_ms() == t) ; }                             /* une attente que l'emulateur sait sauter */
#endif
void app_ui_init(void)
{
    static int vu;                                       /* rappelee apres une mise a jour refusee : pas d'animation */
    if (!vu) vu = 1, intro = 2, intro_at = plat_ms(); else lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.dh = ui.dm = ui.dk = 1;
    if (ui.loaded < 0) { char b[24]; cat(catn(b, -ui.loaded), " BLOCS ILLISIBLES"), app_say("SAUVEGARDE ABIMEE", b), ui.msg_until += 3000u; }
}
void app_frame(void)
{
    static uint32_t seen, at; uint32_t now = plat_ms(), h = 0; int i, k;
    input();
    if (intro && intro_frame()) { lights(); return; }
    if (ann_on() && ann_where()) { char t[80]; cat(cat(cat(cat(t, SEQ_TRACKS[ui.t]), ". "), PAGES[ui.pg].title), "."), ann_say(t, 0, ANN_NOW); }
    ann_tick(now);
    if (ui.msg_until && now >= ui.msg_until) ui.msg_until = 0, ui.dh = 1;
    if (!page_ok(ui.pg)) ui.pg = 2, ui.dm = ui.dk = 1;
    h = (uint32_t)(seq_now(12) | seq_now(15) << 4 | (seq_now(13) & 127) << 8 | seq_mode() << 16);
    if (h != seen) seen = h, ui.dh = ui.dm = ui.dk = 1;
    k = kind();
    if (k == 'g' || k == 'l') {                          /* ce que la lecture fait bouger */
        static uint32_t was; uint32_t v = 5381;
        if (k == 'g') for (i = 0; i < SEQ_T; i++) v = v * 33u + (uint32_t)seq_now(i);
        for (i = 0; i <= LN_WANT; i++) v = v * 33u + (uint32_t)live_now(i);
        if (v != was) was = v, ui.dm = 1;
    }
    if (now - at > 70u) { at = now; if ((k == 'w' || k == 's') && scope_n >= 240) ui.dm = 1; if (k == 't') { static uint32_t c; if (!(++c & 7u)) ui.dm = 1; } }
    if (ui.dh) ui.dh = 0, draw_head();
    if (ui.dm) { ui.dm = 0, draw_main(); if ((k == 'w' || k == 's') && scope_n >= 240) scope_n = -1; }
    if (ui.dk) ui.dk = 0, ui.dh = 0, draw_head(), draw_knobs();
    lights();
}
