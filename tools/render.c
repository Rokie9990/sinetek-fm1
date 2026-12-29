/* SPDX-License-Identifier: MPL-2.0 */
/* render DOSSIER : chaque son d'usine joue 2 mesures a 175 BPM, puis une mesure de silence. */
#include <stdio.h>
#include <string.h>
#include "lab.h"
#define BAR 60480
static void frames(FILE *f, int n)
{
    int i, j, k;
    for (i = 0; i < n; i += k) {
        float *p = lab_render(k = n - i < LAB_MAX ? n - i : LAB_MAX); int16_t o[2 * LAB_MAX];
        for (j = 0; j < k; j++) o[2 * j] = (int16_t)(p[j] * 32000), o[2 * j + 1] = (int16_t)(p[j + k] * 32000);
        fwrite(o, 4, (size_t)k, f);
    }
}
int main(int ac, char **av)
{
    static const char *const N[4] = {"kicks", "basses", "leads", "percs"};
    int c, i;
    for (c = 0; c < 4; c++) {
        char path[1024]; FILE *f; uint32_t n, h[11];
        snprintf(path, sizeof path, "%s/%s.wav", ac > 1 ? av[1] : ".", N[c]);
        if (!(f = fopen(path, "wb"))) { perror(path); return 1; }
        memset(h, 0, sizeof h), fwrite(h, 4, 11, f);
        for (i = 0; i < PRESET_N; i++) {
            int m = lab_preset_family(i), k = m <= F_UPTEMPO ? 0 : m == F_BASS ? 1 : m == F_LEAD ? 2 : 3;
            if (k != c) continue;
            lab_init(1), lab_load(i), lab_play(1, 175, c == 1 || c == 2, 0), frames(f, 2 * BAR);
            lab_play(0, 175, 0, 0), frames(f, BAR);
        }
        n = (uint32_t)ftell(f) - 44;
        h[0] = 0x46464952, h[1] = n + 36, h[2] = 0x45564157, h[3] = 0x20746D66, h[4] = 16, h[5] = 0x00020001, h[6] = 44100, h[7] = 176400, h[8] = 0x00100004, h[9] = 0x61746164, h[10] = n;
        fseek(f, 0, SEEK_SET), fwrite(h, 4, 11, f);
        if (fclose(f)) return 1;
        printf("%s : %.0f s\n", path, n / 176400.0);
    }
    return 0;
}
