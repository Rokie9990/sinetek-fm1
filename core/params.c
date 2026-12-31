/* SPDX-License-Identifier: MPL-2.0 */
#include "params.h"
enum { LIN, EXPO, SQUARE, RATIO, STEP };
#define ALL 31
#define SYN 1
#define KIC 2
#define PER 4
#define SNA 8
#define SMP 16
#define OSC(n, NN, use, lev, shp) \
    {"s" NN "_ratio", "RATIO", "x", 42, 0, use, RATIO, .25f, 16}, \
    {"s" NN "_fine", "FIN", "dt", 64, 0, use, LIN, -2, 1.96875f}, \
    {"s" NN "_fixe", "FIXE", "", 0, 2, use, STEP, 0, 1}, \
    {"s" NN "_niveau", "NIVEAU", "", lev, 0, use, LIN, 0, 1}, \
    {"s" NN "_attaque", "ATTAQUE", "ms", 0, 0, use, EXPO, .5f, 4000}, \
    {"s" NN "_declin", "DÉCLIN", "ms", 88, 0, use, EXPO, .5f, 4000}, \
    {"s" NN "_maintien", "MAINTIEN", "", 90, 0, (use) & (SYN | SMP), LIN, 0, 1}, \
    {"s" NN "_relache", "RELÂCHE", "ms", 70, 0, (use) & (SYN | SMP), EXPO, .5f, 4000}, \
    {"s" NN "_forme", "FORME", "", 0, 0, shp, LIN, 0, 1}, \
    {"s" NN "_feedback", "FEEDBACK", "", 0, 0, shp, LIN, 0, 1}

const param_t PARAMS[P_N] = {
    {"mord", "MORD", "", 64, 0, ALL, SQUARE, 0, 3.9375f},
    {"metal", "MÉTAL", "", 0, 0, ALL, LIN, 0, 1},
    {"plie", "PLIE", "", 0, 0, ALL, LIN, 0, 1},
    {"bouge", "BOUGE", "", 64, 0, ALL, LIN, 0, 1.984375f},
    OSC(1, "1", ALL, 100, ALL),
    OSC(2, "2", ALL, 60, ALL),
    OSC(3, "3", SYN | KIC | SNA, 50, SYN | SNA),
    OSC(4, "4", SYN, 40, SYN),
    {"cablage", "CÂBLAGE", "", 1, 8, SYN, STEP, 1, 8},
    {"sale", "SALE", "", 0, 2, ALL, STEP, 0, 1},
    {"coupure", "COUPURE", "Hz", 127, 0, ALL, EXPO, 40, 18000},
    {"resonance", "RÉSONANCE", "", 0, 0, ALL, LIN, 0, 1},
    {"disto_type", "DISTO", "", 0, 4, ALL, STEP, 0, 3},
    {"disto", "QUANTITÉ", "", 0, 0, ALL, LIN, 0, 1},
    {"volume", "VOLUME", "", 100, 0, ALL, LIN, 0, 1},
    {"pan", "PAN", "", 64, 0, ALL, LIN, -1, .984375f},
    {"glide", "GLIDE", "ms", 80, 0, SYN, EXPO, 1, 1000},
    {"lfo1_vitesse", "VITESSE", "Hz", 60, 0, ALL, EXPO, .05f, 200},
    {"lfo1_cale", "CALÉ", "", 0, 11, ALL, STEP, 0, 10},
    {"lfo1_onde", "ONDE", "", 0, 5, ALL, STEP, 0, 4},
    {"lfo2_vitesse", "VITESSE", "Hz", 40, 0, ALL, EXPO, .05f, 200},
    {"lfo2_cale", "CALÉ", "", 0, 11, ALL, STEP, 0, 10},
    {"lfo2_onde", "ONDE", "", 1, 5, ALL, STEP, 0, 4},
    {"mod_attaque", "ENV ATT", "ms", 0, 0, ALL, EXPO, .5f, 4000},
    {"mod_declin", "ENV DEC", "ms", 80, 0, ALL, EXPO, .5f, 4000},
    {"accord", "ACCORD", "dt", 24, 49, ALL, STEP, -24, 24},
    {"chute1", "CHUTE 1", "dt", 80, 0, KIC | PER | SNA | SMP, LIN, 0, 60},
    {"temps1", "TEMPS 1", "ms", 58, 0, KIC | PER | SNA | SMP, EXPO, 1, 400},
    {"chute2", "CHUTE 2", "dt", 32, 0, KIC, LIN, 0, 24},
    {"temps2", "TEMPS 2", "ms", 80, 0, KIC, EXPO, 5, 600},
    {"tenue", "TENUE", "ms", 16, 0, KIC, LIN, 0, 400},
    {"longueur", "LONGUEUR", "ms", 60, 0, KIC, EXPO, 40, 2000},
    {"clic", "CLIC", "", 50, 0, KIC, LIN, 0, 1},
    {"suit", "MOD SUIT", "", 1, 2, KIC, STEP, 0, 1},
    {"disto1", "DISTO 1", "", 45, 0, KIC, LIN, 0, 1},
    {"eq1_freq", "EQ1 FREQ", "Hz", 45, 0, KIC, EXPO, 60, 6000},
    {"eq1_gain", "EQ1 GAIN", "dB", 56, 0, KIC, LIN, -12, 24},
    {"eq2_freq", "EQ2 FREQ", "Hz", 95, 0, KIC, EXPO, 60, 6000},
    {"eq2_gain", "EQ2 GAIN", "dB", 46, 0, KIC, LIN, -12, 24},
    {"disto2", "DISTO 2", "", 25, 0, KIC, LIN, 0, 1},
    {"passe_bas", "PASSE-BAS", "Hz", 98, 0, KIC, EXPO, 200, 18000},
    {"bruit", "BRUIT", "", 70, 0, PER | SNA, LIN, 0, 1},
    {"bruit_dec", "BRUIT DEC", "ms", 72, 0, PER | SNA, EXPO, 5, 1500},
    {"bruit_freq", "BRUIT HZ", "Hz", 82, 0, PER | SNA, EXPO, 200, 12000},
    {"sample", "SAMPLE", "", 0, 32, SMP, STEP, 0, 31},
    {"depart", "DÉPART", "", 0, 0, SMP, LIN, 0, 1},
    {"arrivee", "ARRIVÉE", "", 127, 0, SMP, LIN, 0, 1},
    {"tranches", "TRANCHES", "", 0, 6, SMP, STEP, 0, 5},
    {"tranche", "TRANCHE", "", 0, 32, SMP, STEP, 0, 31},
    {"inverse", "INVERSE", "", 0, 2, SMP, STEP, 0, 1},
    {"lecture", "LECTURE", "", 0, 3, SMP, STEP, 0, 2},
    {"s1_onde", "ONDE", "", 0, W_N, SYN | KIC | PER | SNA, STEP, 0, W_N - 1},
    {"s2_onde", "ONDE", "", 0, W_N, ALL, STEP, 0, W_N - 1},
    {"s3_onde", "ONDE", "", 0, W_N, SYN | SNA, STEP, 0, W_N - 1},
    {"s4_onde", "ONDE", "", 0, W_N, SYN, STEP, 0, W_N - 1},
    {"echo", "ÉCHO", "", 0, 0, ALL, LIN, 0, 1},
    {"filtre", "FILTRE", "", 0, FT_N, ALL, STEP, 0, FT_N - 1},
    {"larsen", "LARSEN", "", 0, 0, ALL, LIN, 0, 1},
    {"larsen_ton", "TON", "", 51, 0, ALL, LIN, 0, 1},
    {"largeur", "LARGEUR", "", 0, 0, ALL, LIN, 0, 1},
    {"reverb", "RÉVERB", "", 0, 0, ALL, LIN, 0, 1},
    {"queue", "QUEUE", "", 0, 0, KIC, LIN, 0, 1},
    {"gonfle", "GONFLE", "ms", 84, 0, KIC, EXPO, 30, 700},
};
const char *const SRC_NAMES[SRC_N] = {"AUCUNE", "LFO 1", "LFO 2", "ENVELOPPE", "VÉLOCITÉ", "HASARD", "KICK"};
const char *const DST_NAMES[DST_N] = {
    "S1 HAUTEUR", "S1 NIVEAU", "S1 FORME", "S1 FEEDBACK", "S2 HAUTEUR", "S2 NIVEAU", "S2 FORME", "S2 FEEDBACK",
    "S3 HAUTEUR", "S3 NIVEAU", "S3 FORME", "S3 FEEDBACK", "S4 HAUTEUR", "S4 NIVEAU", "S4 FORME", "S4 FEEDBACK",
    "COUPURE", "RÉSONANCE", "DISTO", "PAN", "VOLUME", "LFO 1 VITESSE", "LFO 2 VITESSE", "LFO 1 QUANTITÉ", "LFO 2 QUANTITÉ", "LARSEN", "TON LARSEN"};
const char *const FT_NAMES[FT_N] = {"PASSE-BAS", "BANDE", "PASSE-HAUT", "VOYELLE"};
const char *const ENG_NAMES[ENG_N] = {"SINUS", "KICK", "PERC", "SNARE", "SAMPLE"};
const char *const WAVE_NAMES[W_N] = {"SINUS", "TRIANGLE", "SCIE", "CARRÉ"};

int divi(int a, int b) { return a / b; }
int param_max(int id) { return PARAMS[id].steps ? PARAMS[id].steps - 1 : 127; }
/* 2^x sur toute la plage, et log2 par recherche : assez precis pour des reglages */
static float lg2(float x)
{
    float a = -20, b = 20; int i;
    for (i = 0; i < 40; i++) { float m = (a + b) * .5f; if (p2(m) < x) a = m; else b = m; }
    return a;
}
/* l'etendue de chaque reglage, calculee une fois : un verrou se pose en plein son */
static float expo(int id, float lo, float hi, float x)
{
    static float L[P_N];
    if (L[id] == 0) L[id] = lg2(hi / lo);
    return lo * p2(L[id] * x);
}
float param_val(int id, uint8_t v)
{
    const param_t *q = &PARAMS[id];
    float x, r, g;
    if (v > param_max(id)) v = (uint8_t)param_max(id);
    x = (float)v / (float)param_max(id);
    switch (q->curve) {
    case EXPO: return expo(id, q->lo, q->hi, x);
    case SQUARE: x = (float)v / 64; return x * x;
    case RATIO:                          /* cran sur les rapports qui sonnent juste ; FIN fait le reste */
        r = p2(-2 + 6 * x), g = r < 3.8f ? .25f : r < 7.7f ? .5f : 1;
        r = (float)(int32_t)(r / g + .5f) * g;
        return r < .25f ? .25f : r;
    case STEP: return q->lo + (float)v;
    default: return q->lo + (q->hi - q->lo) * x;
    }
}
void patch_init(patch_t *p, int engine)
{
    int i;
    for (i = 0; i < 16; i++) p->name[i] = "SON"[i < 3 ? i : 3];
    p->engine = (uint8_t)engine, p->family = 0;
    for (i = 0; i < P_N; i++) p->p[i] = PARAMS[i].def;
    for (i = 0; i < 6; i++) p->c[i].src = 0, p->c[i].dst = 0, p->c[i].amt = 0;
    if (engine == ENG_SINE4) p->p[P_S1 + O_N + O_RATIO] = 63;                    /* S2 a l'octave */
    if (engine == ENG_PERC) p->p[P_NOISE] = 20, p->p[P_SW1] = 20;
    if (engine == ENG_SAMPLE) p->p[P_S1 + O_LEVEL] = 110, p->p[P_S1 + O_SUS] = 127, p->p[P_S1 + O_REL] = 50, p->p[P_S1 + O_N + O_LEVEL] = 0, p->p[P_SW1] = 0;
    if (engine == ENG_SNARE) p->p[P_S1 + O_N + O_RATIO] = 54, p->p[P_SW1] = 16;
}
static void value(sound_t *s, int id)
{
    int k = (id - P_S1) / O_N;
    if (id >= P_S1 && id < P_ALGO && (id - P_S1) % O_N <= O_FIXED) {             /* RATIO depend de FIXE */
        int b = P_S1 + k * O_N;
        s->v[b + O_FIXED] = (float)s->t.p[b + O_FIXED];
        s->v[b + O_FINE] = param_val(b + O_FINE, s->t.p[b + O_FINE]);
        s->v[b + O_RATIO] = s->t.p[b + O_FIXED] ? expo(b + O_RATIO, 1, 8000, (float)s->t.p[b + O_RATIO] / 127) : param_val(b + O_RATIO, s->t.p[b + O_RATIO]);
    } else
        s->v[id] = param_val(id, s->t.p[id]);
}
void sound_load(sound_t *s, const patch_t *p)
{
    int i;
    s->t = *p;
    for (i = 0; i < P_N; i++) { if (s->t.p[i] > param_max(i)) s->t.p[i] = (uint8_t)param_max(i); value(s, i); }
}
void sound_set(sound_t *s, int id, int v)
{
    if (id < 0 || id >= P_N) return;
    s->t.p[id] = (uint8_t)(v < 0 ? 0 : v > param_max(id) ? param_max(id) : v);
    value(s, id);
}
float osc_hz(const sound_t *s, int n, float note)
{
    static const float K[4] = {0, .414f, .732f, 1.236f};                         /* METAL ecarte les rapports */
    const float *v = &s->v[P_S1 + n * O_N];
    return (v[O_FIXED] > 0 ? 1 : mtof(note + s->v[P_TUNE])) * v[O_RATIO] * p2(v[O_FINE] / 12) * (1 + (s->t.engine == ENG_KICK && n == 2 ? 0 : s->v[P_METAL] * K[n]));        /* le SUB reste accorde */
}
