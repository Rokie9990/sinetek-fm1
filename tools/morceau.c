/* SPDX-License-Identifier: MPL-2.0 */
/* morceau DOSSIER : le morceau de demonstration en WAV, avec le niveau de chaque piste. */
#include <math.h>
#include <stdio.h>
#include "import.h"
int main(int ac, char **av)
{
    char path[1024]; FILE *f; uint32_t h[11] = {0}, n; double sum = 0, peak = 0; long fr = 0, hot = 0, tail = 0; int i, t;
    snprintf(path, sizeof path, "%s/morceau.wav", ac > 1 ? av[1] : ".");
    if (!(f = fopen(path, "wb"))) { perror(path); return 1; }
    fwrite(h, 4, 11, f), smp_house(), lab_init(1), seq_demo(), seq_play(2, 0);
    while (tail < 66150 && fr < 44100L * 600) {
        float *p = seq_render(128); int16_t o[256];
        if (!seq_mode()) tail += 128;
        for (i = 0; i < 128; i++) for (t = 0; t < 2; t++) { float x = p[i + 128 * t]; sum += x * x, hot += fabsf(x) > .8f; if (fabsf(x) > peak) peak = fabsf(x); o[2 * i + t] = (int16_t)(x * 32000); }
        fwrite(o, 4, 128, f), fr += 128;
    }
    n = (uint32_t)ftell(f) - 44;
    h[0] = 0x46464952, h[1] = n + 36, h[2] = 0x45564157, h[3] = 0x20746D66, h[4] = 16, h[5] = 0x00020001, h[6] = 44100, h[7] = 176400, h[8] = 0x00100004, h[9] = 0x61746164, h[10] = n;
    fseek(f, 0, SEEK_SET), fwrite(h, 4, 11, f);
    if (fclose(f)) return 1;
    printf("morceau : %.0f s, crete %.2f, rms %.1f dB, limiteur actif %.1f %% du temps\n", n / 176400.0, peak, 10 * log10(sum / fr / 2), 50.0 * hot / fr);
    for (t = 0; t < SEQ_T; t++) {                        /* chaque piste seule, dans le pattern 9 ou, sinon, le 6 */
        double s = 0; int q = 8;
        for (i = 0; i < SEQ_S && !(seq_step_get(8, t, i, SK_FLAGS) & SF_ON); i++) {}
        if (i == SEQ_S) q = 5;
        lab_init(1), seq_demo(), seq_select(q), seq_mute(4095 & ~(1 << t)), seq_play(1, 0);
        for (i = 0; i < 1900; i++) { float *p = seq_render(128); int k; for (k = 0; k < 256; k++) s += p[k] * p[k]; }
        printf("    %-9s %6.1f dB\n", SEQ_TRACKS[t], 10 * log10(s / (1900 * 256.0) + 1e-12));
    }
    return 0;
}