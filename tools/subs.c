/* SPDX-License-Identifier: MPL-2.0 */
/* subs DOSSIER : les subs dub, a partir du son 62. Mesure chacun, et ecrit subs-dub.wav : une ligne dub a 140 BPM,
   deux mesures seul puis deux mesures avec un kick. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "lab.h"
#define BPM 140
#define PAS (44100 * 15 / BPM)
#define T (32 * PAS)
static float x[T];
static FILE *f;
static void rendre(int n, float *o)
{
    int i, j, k;
    for (i = 0; i < n; i += k) {
        float *p = lab_render(k = n - i < LAB_MAX ? n - i : LAB_MAX); int16_t s[2 * LAB_MAX];
        for (j = 0; j < k; j++) { s[2 * j] = (int16_t)(p[j] * 32000), s[2 * j + 1] = (int16_t)(p[j + k] * 32000); if (o) o[i + j] = .5f * (p[j] + p[j + k]); }
        fwrite(s, 4, (size_t)k, f);
    }
}
static double raie(const float *a, int n, double hz)
{
    double c = 2 * cos(6.283185307 * hz / 44100), s1 = 0, s2 = 0, s; int i;
    for (i = 0; i < n; i++) s = a[i] + c * s1 - s2, s2 = s1, s1 = s;
    return s1 * s1 + s2 * s2 - c * s1 * s2;
}
/* 16 pas : note en demi-tons, 1 joue, 5 glisse depuis la precedente ; un silence coupe la note */
static const int8_t LIGNE[16][2] = {{0, 1}, {0, 5}, {0, 5}, {0, 0}, {0, 0}, {0, 0}, {3, 1}, {0, 5}, {0, 0}, {0, 0}, {7, 1}, {7, 5}, {5, 5}, {3, 5}, {0, 0}, {-2, 1}};
int main(int ac, char **av)
{
    static const double B[6] = {25, 70, 150, 500, 2000, 8000};
    char p[1024]; uint32_t h[11] = {0}, n; int i, j, k;
    snprintf(p, sizeof p, "%s/subs-dub.wav", ac > 1 ? av[1] : ".");
    if (!(f = fopen(p, "wb"))) { perror(p); return 1; }
    fwrite(h, 4, 11, f);
    printf("%-15s crete  rms   <70  -150  -500   -2k   >2k\n", "");
    for (i = 62; i < PRESET_N; i++) {
        double e[5] = {0}, t = 0, pk = 0, r = 0, hz, a;
        if (lab_preset_family(i) != F_BASS) continue;
        lab_init(1), lab_load(i);
        for (j = 0; j < 16; j++) lab_mel(j, LIGNE[j][0], LIGNE[j][1]);
        lab_play(1, BPM, 0, 4), rendre(T, x), lab_play(1, BPM, 1, 4), rendre(T, 0), lab_play(0, BPM, 0, 4), rendre(8 * PAS, 0);
        for (j = 0; j < T; j++) { if (fabs(x[j]) > pk) pk = fabs(x[j]); r += x[j] * x[j]; }
        for (hz = 25; hz < 8000; hz += 5) { a = raie(x, 2 * 44100, hz), t += a; for (k = 0; k < 5; k++) if (hz >= B[k] && hz < B[k + 1]) e[k] += a; }
        printf("%-15s %.2f %5.1f  %4.0f  %4.0f  %4.0f  %4.0f  %4.0f\n", lab_preset_name(i), pk, 10 * log10(r / T), 100 * e[0] / t, 100 * e[1] / t, 100 * e[2] / t, 100 * e[3] / t, 100 * e[4] / t);
    }
    n = (uint32_t)ftell(f) - 44;
    h[0] = 0x46464952, h[1] = n + 36, h[2] = 0x45564157, h[3] = 0x20746D66, h[4] = 16, h[5] = 0x00020001, h[6] = 44100, h[7] = 176400, h[8] = 0x00100004, h[9] = 0x61746164, h[10] = n;
    fseek(f, 0, SEEK_SET), fwrite(h, 4, 11, f);
    return fclose(f) != 0;
}
