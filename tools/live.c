/* SPDX-License-Identifier: MPL-2.0 */
/* L'ecoute du live : quarante secondes de gestes sur le morceau de demo, a 174 BPM. */
#include <stdio.h>
#include "import.h"
#include "live.h"
static FILE *f; static long total; static double du;
static void pas(double n)                /* joue n pas, sans deriver */
{
    int i, j, k; int16_t o[256];
    for (du += n * 15.0 / 174 * 44100; total < (long)du; total += k) {
        float *p; k = (long)du - total > 128 ? 128 : (int)((long)du - total), p = seq_render(k);
        for (j = i = 0; j < k; j++) o[i++] = (int16_t)(p[j] * 32000), o[i++] = (int16_t)(p[k + j] * 32000);
        fwrite(o, 2, (size_t)i, f);
    }
}
int main(int ac, char **av)
{
    char w[600]; uint32_t h[11] = {0x46464952, 0, 0x45564157, 0x20746D66, 16, 0x20001, 44100, 176400, 0x100004, 0x61746164, 0}; int i;
    snprintf(w, sizeof w, "%s/live.wav", ac > 1 ? av[1] : ".");
    if (!(f = fopen(w, "wb"))) return 1;
    fwrite(h, 4, 11, f), smp_house(), lab_init(1), seq_demo(), seq_select(3), seq_play(1, 0);
    pas(60), live_drop(2, 1), pas(68);                                                   /* quatre mesures, puis un drop de deux avec montee */
    live_mute(1 << 8 | 1 << 11, 1), pas(28), live_stutter(2), pas(4), live_stutter(3), pas(2), live_stutter(4), pas(2), live_stutter(0), pas(28);
    live_mute(0, 1);
    for (i = 0; i <= 64; i++) live_filter(64 - i * 50 / 64), pas(.5);                    /* le filtre descend puis revient */
    for (i = 0; i <= 32; i++) live_filter(14 + i * 50 / 32), pas(.5);
    seq_select(7), pas(76), live_drop(4, 1), pas(144);
    seq_play(0, 0), pas(12);
    h[10] = (uint32_t)total * 4, h[1] = 36 + h[10], fseek(f, 0, SEEK_SET), fwrite(h, 4, 11, f);
    printf("live.wav : %.1f s\n", total / 44100.0);
    return fclose(f) != 0;
}