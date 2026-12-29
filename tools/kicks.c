/* SPDX-License-Identifier: MPL-2.0 */
/* kicks DOSSIER [PREMIER] : mesure les kicks d'usine a partir du numero PREMIER (52 : les kicks gras),
   les ecrit chacun dans un WAV (un seul coup) et tous dans kicks-gras.wav (2 mesures chacun a 172 BPM). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "lab.h"
#define BPM 172
#define COUP (44100 * 60 / BPM)
#define MES (4 * COUP)
static float x[MES];
static FILE *wav(const char *dir, const char *nom)
{
    char p[1024]; FILE *f; uint32_t h[11] = {0};
    snprintf(p, sizeof p, "%s/%s.wav", dir, nom);
    if ((f = fopen(p, "wb"))) fwrite(h, 4, 11, f); else perror(p);
    return f;
}
static void fin(FILE *f)
{
    uint32_t n = (uint32_t)ftell(f) - 44, h[11] = {0x46464952, n + 36, 0x45564157, 0x20746D66, 16, 0x00020001, 44100, 176400, 0x00100004, 0x61746164, n};
    fseek(f, 0, SEEK_SET), fwrite(h, 4, 11, f), fclose(f);
}
static void rendre(FILE *f, int n, float *o)
{
    int i, j, k;
    for (i = 0; i < n; i += k) {
        float *p = lab_render(k = n - i < LAB_MAX ? n - i : LAB_MAX); int16_t s[2 * LAB_MAX];
        for (j = 0; j < k; j++) { s[2 * j] = (int16_t)(p[j] * 32000), s[2 * j + 1] = (int16_t)(p[j + k] * 32000); if (o) o[i + j] = .5f * (p[j] + p[j + k]); }
        if (f) fwrite(s, 4, (size_t)k, f);
    }
}
static double raie(const float *a, int n, double hz)
{
    double c = 2 * cos(6.283185307 * hz / 44100), s1 = 0, s2 = 0, s; int i;
    for (i = 0; i < n; i++) s = a[i] + c * s1 - s2, s2 = s1, s1 = s;
    return s1 * s1 + s2 * s2 - c * s1 * s2;
}
int main(int ac, char **av)
{
    static const double B[6] = {25, 70, 150, 500, 2000, 12000};
    const char *dir = ac > 1 ? av[1] : "."; int i, j, k; FILE *tous = wav(dir, "kicks-gras"), *f;
    if (!tous) return 1;
    printf("%-15s crete  rms   <70  -150  -500   -2k   >2k  duree\n", "");
    i = 52; if (ac > 2) sscanf(av[2], "%d", &i);
    for (; i < PRESET_N; i++) {
        double e[5] = {0}, t = 0, pk = 0, r = 0, m = 0, hz, a; int fin_ms = 0;
        lab_init(1), lab_load(i);
        if (lab_engine() != ENG_KICK) continue;
        lab_play(1, BPM, 0, 0), rendre(tous, MES, x), rendre(tous, MES, 0), lab_play(0, BPM, 0, 0), rendre(tous, COUP, 0);
        for (j = 0; j < MES; j++) { if (fabs(x[j]) > pk) pk = fabs(x[j]); r += x[j] * x[j]; }
        for (hz = 25; hz < 12000; hz += 44100. / COUP) { a = raie(x, COUP, hz), t += a; for (k = 0; k < 5; k++) if (hz >= B[k] && hz < B[k + 1]) e[k] += a; }
        for (k = 0; k < 2; k++) for (j = 0; j + 882 <= COUP; j += 441) { int q; for (a = 0, q = 0; q < 882; q++) a += x[j + q] * x[j + q]; if (!k) { if (a > m) m = a; } else if (a > m * .01) fin_ms = (j + 882) * 10 / 441; }
        printf("%-15s %.2f %5.1f  %4.0f  %4.0f  %4.0f  %4.0f  %4.0f  %d ms\n", lab_preset_name(i), pk, 10 * log10(r / MES), 100 * e[0] / t, 100 * e[1] / t, 100 * e[2] / t, 100 * e[3] / t, 100 * e[4] / t, fin_ms);
        lab_init(1), lab_load(i), lab_play(1, BPM, 0, 0);
        if (!(f = wav(dir, lab_preset_name(i)))) return 1;
        rendre(f, COUP, 0), fin(f);
    }
    fin(tous);
    return 0;
}
