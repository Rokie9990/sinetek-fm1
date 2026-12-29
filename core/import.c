/* SPDX-License-Identifier: MPL-2.0 */
#include "import.h"
#include "reserve.h"
static int16_t in[SMP_IN + SMP_BLOCK];
static uint8_t enc[SMP_BLOCKS * SMP_BB], buf[SMP_BANK];
static char nom[16];

int16_t *smp_in(void) { return in; }
char *smp_name(void) { return nom; }
uint8_t *smp_buf(void) { return buf; }
int smp_save(void) { return smp_bank_write(buf); }
int smp_load(int len) { return len > 0 && len <= (int)sizeof buf && smp_bank_read(buf, len); }
void smp_del(int i) { smp_drop(i); }
int smp_len(int i) { const smp_slot_t *s = smp_slot(i); return s ? s->n : 0; }
const char *smp_title(int i) { const smp_slot_t *s = smp_slot(i); return s ? s->name : ""; }
int smp_room(void) { return (RES_BLOCKS - smp_blocks()) * SMP_BLOCK; }          /* ce que la machine peut garder ; negatif : une ancienne banque, trop grosse pour elle */

static double block(const int16_t *x, int p, int k, uint8_t *o, int *kend)       /* encode un bloc ; rend l'erreur */
{
    double err = 0; int j;
    if (o) for (j = 0; j < 64; j++) o[j] = 0;
    for (j = 0; j < SMP_BLOCK; j++) {
        int d = x[j] - p, s = ADPCM_STEP[k], c = 0, e;
        if (d < 0) c = 8, d = -d;
        if (d >= s) c |= 4, d -= s;
        if (d >= s >> 1) c |= 2, d -= s >> 1;
        if (d >= s >> 2) c |= 1;
        adpcm_next(&p, &k, c), e = x[j] - p, err += (double)e * e;
        if (o) o[j >> 1] |= (uint8_t)(c << (j & 1 ? 4 : 0));
    }
    *kend = k;
    return err;
}
int smp_add(int n)
{
    int slot, b, nb, k = 0, p, j;
    if (n < 16 || n > SMP_IN) return -3;
    for (slot = 0; slot < SMP_N && smp_len(slot); slot++) {}
    if (slot == SMP_N) return -1;
    if (n > smp_room()) return -2;
    nb = (n + SMP_BLOCK - 1) / SMP_BLOCK;
    for (j = n; j < nb * SMP_BLOCK; j++) in[j] = 0;
    for (b = 0; b < nb; b++) {           /* le pas de depart qui fait le moins d'erreur : les attaques restent nettes */
        const int16_t *x = in + b * SMP_BLOCK; uint8_t *o = enc + b * SMP_BB; int best = k, kk; double e, m;
        p = b ? x[-1] : x[0], m = block(x, p, k, 0, &kk);
        for (j = 0; j < 89; j += 4) if ((e = block(x, p, j, 0, &kk)) < m) m = e, best = j;
        o[0] = (uint8_t)(p & 255), o[1] = (uint8_t)(p >> 8 & 255), o[2] = (uint8_t)best, o[3] = 0;
        block(x, p, best, o + 4, &k);
    }
    return smp_store(slot, nom, enc, n) ? slot : -3;
}
float *smp_draw(int i, int w)
{
    static float o[1024]; int16_t b[SMP_BLOCK]; int n = smp_len(i), j, k;
    w = w < 1 ? 1 : w > 1024 ? 1024 : w;
    for (j = 0; j < w; j++) o[j] = 0;
    for (j = 0; j < n; j++) {
        float x;
        if (!(j % SMP_BLOCK)) smp_get(i, j / SMP_BLOCK, b);
        x = b[j % SMP_BLOCK] / 32768.0f, k = (int)((double)j * w / n);
        if (x < 0) x = -x;
        if (x > o[k]) o[k] = x;
    }
    return o;
}
/* Deux mesures de batterie cassee a 174 BPM, jouees par nos moteurs puis tassees : aucun enregistrement. */
int smp_house(void)
{
    static const struct { const char *son, *pas; float vol; } P[4] = {
        {"TRIBE ROND", "x.x.......xx....x.x.......x..x..", .62f}, {"SNARE TEK", "....X..o.o..X..o....X..o.oo.X.oX", .95f},
        {"CHARLEY SALE", "X.o.X.o.X.o.X.o.X.o.X.o.X.o.Xoo.", .55f}, {"CHARLEY OUVERT", "..........o...............o.....", .5f}};
    static track_t t[4]; static float room[1487]; static const char N[16] = "BREAK MAISON";
    double len = SR * 15.0 / 174; int n = (int)(len * 32) / 2, i, j, k, at = 0; float d[7] = {0}, pk = 0;
    static float o[70000];
    for (i = 0; i < 4; i++) {
        patch_t p;
        for (k = 0; preset_get(k, &p); k++) { for (j = 0; P[i].son[j] && P[i].son[j] == p.name[j]; j++) {} if (P[i].son[j] == p.name[j]) break; }
        track_init(&t[i], 40 + (uint32_t)i), track_patch(&t[i], &p);
    }
    for (i = 0; i < 1487; i++) room[i] = 0;
    for (i = 0; i < 2 * n; i++) {
        float x = 0, l, r;
        while (at < 32 && i >= at * len) {
            for (k = 0; k < 4; k++) { char c = P[k].pas[at]; if (c != '.') track_on(&t[k], k ? 57 : 40, c == 'o' ? .15f : c == 'x' ? .8f : 1, 0); }
            at++;
        }
        for (k = 0; k < 4; k++) track_render(&t[k], &l, &r, 1, 174, 0), x += l * P[k].vol;
        l = room[i % 1487], room[i % 1487] = x * .5f + l * .45f, x = sat(1.8f * (x + .35f * l));                 /* une petite piece, puis du grain */
        for (k = 6; k; k--) d[k] = d[k - 1];
        d[0] = x;
        if (i & 1) { x = (16 * d[3] + 9 * (d[2] + d[4]) - d[0] - d[6]) / 32, o[i >> 1] = x, x = x < 0 ? -x : x; if (x > pk) pk = x; }
    }
    for (i = 0; i < n; i++) in[i] = (int16_t)(o[i] * 30000 / pk);
    for (i = 0; i < 16; i++) nom[i] = N[i];
    return smp_add(n);
}