/* SPDX-License-Identifier: MPL-2.0 */
/* demo DOSSIER : quatre boucles de 16 mesures qui melangent les sons du labo.
 * Un caractere par double croche : . silence, - la note continue, 0-9 a b c : demi-tons, A-M : en glissant, x : frappe. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "presets.h"
#define TR 8
typedef struct { const char *son, *pas; int note, de, a; float vol; int param, v0, v1; } piste_t;      /* param : potard tourne de v0 a v1 entre les mesures de et a */
typedef struct { const char *nom; int bpm; piste_t p[TR]; } boucle_t;
static const boucle_t B[4] = {
    {"boucle-tribe", 172, {
        {"KICK ROULANT", "x...x...x...x...x...x...x...x.x.", 31, 0, 16, .66f, -1, 0, 0},
        {"ELASTIQUE", "..0...0...0..0....0...3...0..5..", 31, 2, 16, .78f, P_MORD, 40, 90},
        {"CONGA TRIBE", "..x..x....x..x....x..x.x..x..xx.", 57, 4, 16, .66f, -1, 0, 0},
        {"BOUTEILLE", "x..x..x...x...x...x..x..x..x..x.", 60, 6, 16, .60f, -1, 0, 0},
        {"CHARLEY SALE", "..x...x...x...x.", 57, 4, 16, .52f, -1, 0, 0},
        {"SNARE TEK", "....x.......x...", 57, 8, 16, .70f, -1, 0, 0},
        {"CRI MENTAL", "0-3-..0-..5-..3-0-3-..7-..5-3-..", 55, 8, 16, .28f, P_MORD, 20, 84}}},
    {"boucle-hardtek", 178, {
        {"HARDTEK SEC", "x...x...x...x...x...x...x...x.xx", 31, 0, 16, .68f, -1, 0, 0},
        {"ACIDE SINUS", ".00C.0a0.03A.0c0.00C.0a0.57F.3A0", 31, 2, 16, .50f, P_CUT, 40, 84},
        {"CHARLEY SALE", "..x...x...x...x...x...x...x..xx.", 57, 4, 16, .52f, -1, 0, 0},
        {"SNARE TEK", "....x.......x.......x.......x..x", 57, 4, 16, .70f, -1, 0, 0},
        {"STAB RAVE", "0..0..0.....3...0..0..0...5.3...", 55, 8, 16, .50f, P_CUT, 60, 100},
        {"ZAP", "..............x.................", 57, 6, 16, .55f, -1, 0, 0},
        {"METAL HURLANT", "...x......x..x.....x......x.x...", 57, 10, 16, .42f, P_MORD, 40, 100}}},
    {"boucle-hardcore", 190, {
        {"NAPPE HANTEE", "0---------------3-------5-------", 43, 0, 16, .40f, -1, 0, 0},
        {"GABBER 95", "x...x...x...x...", 31, 2, 10, .64f, -1, 0, 0},
        {"BROYEUR", "x...x...x...x...x...x...x.x.x.xx", 31, 10, 16, .68f, -1, 0, 0},
        {"GORGE", "..0-..0-..0-..0-..0-..0-..3-..5-", 31, 4, 16, .48f, P_BOUGE, 30, 110},
        {"CLAP RAVE", "....x.......x...", 57, 6, 16, .62f, -1, 0, 0},
        {"CHARLEY SALE", "..x...x...x...x.", 57, 4, 16, .52f, -1, 0, 0},
        {"ALARME INDUS", "0-------0---3---0-------5---3---", 55, 6, 10, .26f, P_MORD, 10, 70},
        {"SCREECH", "0.0c0.0a0.0c0.370.0c0.0a0.5c0.73", 55, 10, 16, .30f, P_MORD, 40, 90}}},
    {"boucle-acide", 174, {
        {"HARDTEK SEC", "x...x...x...x...x...x...x...x.x.", 31, 0, 16, .64f, -1, 0, 0},
        {"ACIDE SCIE", "0.0M.0D0.A3F.0cA0.0M.0D0.F8D1.a0", 31, 0, 16, .62f, P_CUT, 28, 72},
        {"ACIDE HURLANTE", "0---..3.1-0-..c.0---..8.7F3-1-0.", 55, 8, 16, .39f, P_CUT, 44, 82},
        {"CHARLEY SALE", "..x...x...x...x...x...x...x..xx.", 57, 2, 16, .52f, -1, 0, 0},
        {"CLAP RAVE", "....x.......x...", 57, 4, 16, .56f, -1, 0, 0},
        {"SYNTHE RAVE", "0-..0-..0-..1-..0-..0-..8-7-3-1-", 55, 12, 16, .37f, P_CUT, 60, 110},
        {"BOUTEILLE", "x..x..x...x...x...x..x..x..x..x.", 60, 6, 16, .50f, -1, 0, 0}}},
};
static track_t T[TR];
static int by_name(const char *n, patch_t *p) { int i; for (i = 0; preset_get(i, p); i++) if (!strcmp(p->name, n)) return 1; printf("son inconnu : %s\n", n); return 0; }
int main(int ac, char **av)
{
    int b, i, k;
    for (b = 0; b < 4; b++) {
        const boucle_t *q = &B[b]; char path[1024]; FILE *f; uint32_t h[11] = {0}, n;
        double len = 44100 * 15.0 / q->bpm, off[TR], pist[TR] = {0}, sum = 0, peak = 0; long fr, end = (long)(len * 256), tot = end + 66150, hot = 0; int step = 0; float kf = 0;
        snprintf(path, sizeof path, "%s/%s.wav", ac > 1 ? av[1] : ".", q->nom);
        for (i = 0; i < TR; i++) { patch_t p; off[i] = -1; if (!q->p[i].son) continue; if (!by_name(q->p[i].son, &p)) return 1; track_init(&T[i], (uint32_t)(i + 1)), track_patch(&T[i], &p); }
        if (!(f = fopen(path, "wb"))) { perror(path); return 1; }
        fwrite(h, 4, 11, f);
        for (fr = 0; fr < tot; fr++) {
            float l = 0, r = 0; int16_t o[2];
            if (step < 256 && fr >= step * len - .5) {
                for (i = 0; i < TR; i++) {
                    const piste_t *p = &q->p[i]; int bar = step / 16, m, c, nx, sl;
                    if (!p->son || bar < p->de || bar >= p->a) continue;
                    m = (int)strlen(p->pas), c = p->pas[step % m], nx = p->pas[(step + 1) % m];
                    if (p->param >= 0) track_set(&T[i], p->param, p->v0 + (p->v1 - p->v0) * (step - 16 * p->de) / (16 * (p->a - p->de)));
                    if (c == 'x') { track_on(&T[i], (float)p->note, step & 3 ? .8f : 1, 0); if (T[i].s.t.engine == ENG_KICK) kf = 1; }
                    else if (c != '.' && c != '-') sl = c >= 'A' && c <= 'M', track_on(&T[i], (float)(p->note + (sl ? c - 'A' : c >= 'a' ? c - 'a' + 10 : c - '0')), step & 3 ? .75f : 1, sl);
                    if (c != '.' && c != 'x') off[i] = step + 1 < 16 * p->a && (nx == '-' || (nx >= 'A' && nx <= 'M')) ? -1 : (step + .7) * len;
                }
                step++;
            }
            for (i = 0; i < TR; i++) {
                float a, c;
                if (!q->p[i].son) continue;
                if (off[i] >= 0 && fr >= off[i]) track_off(&T[i]), off[i] = -1;
                track_render(&T[i], &a, &c, 1, (float)q->bpm, T[i].s.t.engine == ENG_KICK ? 0 : kf);
                pist[i] += a * a * q->p[i].vol * q->p[i].vol, l += a * q->p[i].vol, r += c * q->p[i].vol;
            }
            for (k = 0; k < 2; k++) {
                float x = softlim(k ? r : l);
                sum += x * x; if (fabsf(x) > peak) peak = fabsf(x);
                hot += fabsf(k ? r : l) > .8f, o[k] = (int16_t)(x * 32000);
            }
            fwrite(o, 4, 1, f), kf *= .99948f;
        }
        n = (uint32_t)ftell(f) - 44;
        h[0] = 0x46464952, h[1] = n + 36, h[2] = 0x45564157, h[3] = 0x20746D66, h[4] = 16, h[5] = 0x00020001, h[6] = 44100, h[7] = 176400, h[8] = 0x00100004, h[9] = 0x61746164, h[10] = n;
        fseek(f, 0, SEEK_SET), fwrite(h, 4, 11, f);
        if (fclose(f)) return 1;
        printf("%s : %.0f s, crete %.2f, rms %.1f dB, limiteur actif %.1f %% du temps\n", q->nom, n / 176400.0, peak, 10 * log10(sum / tot / 2), 50.0 * hot / tot);
        for (i = 0; i < TR; i++) if (q->p[i].son) printf("    %-14s %6.1f dB pendant qu'il joue\n", q->p[i].son, 10 * log10(pist[i] / (len * 16 * (q->p[i].a - q->p[i].de)) + 1e-12));
    }
    return 0;
}
