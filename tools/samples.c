/* SPDX-License-Identifier: MPL-2.0 */
/* L'ecoute des samples : le break tel quel, redecoupe, puis avec un kick importe, a 174 BPM. */
#include <stdio.h>
#include <string.h>
#include "import.h"
static FILE *f; static long total;
static void joue(int pas, int mute)
{
    int n = (int)(pas * 15.0 / 174 * 44100), i, j; int16_t o[256];
    seq_mute(mute), seq_play(1, 0);
    for (i = 0; i < n; i += 128) { float *p = seq_render(128); for (j = 0; j < 128; j++) o[2 * j] = (int16_t)(p[j] * 32000), o[2 * j + 1] = (int16_t)(p[128 + j] * 32000); fwrite(o, 2, 256, f), total += 128; }
    seq_play(0, 0);
}
int main(int ac, char **av)
{
    char w[600]; uint32_t h[11] = {0x46464952, 0, 0x45564157, 0x20746D66, 16, 0x20001, 44100, 176400, 0x100004, 0x61746164, 0};
    int i, k; static track_t t; static float l[22050 * 2], r[22050 * 2]; patch_t p;
    snprintf(w, sizeof w, "%s/samples.wav", ac > 1 ? av[1] : ".");
    if (!(f = fopen(w, "wb"))) return 1;
    fwrite(h, 4, 11, f), smp_house(), lab_init(1), seq_demo();
    for (i = 0; preset_get(i, &p) && strcmp(p.name, "HARDTEK SEC"); i++) {}
    track_init(&t, 3), track_patch(&t, &p), track_on(&t, 31, 1, 0), track_render(&t, l, r, 44100, 174, 0);
    for (i = 0; i < 9000; i++) smp_in()[i] = (int16_t)((l[2 * i] + l[2 * i + 1]) * 15000);
    strcpy(smp_name(), "KICK IMPORTE"), k = smp_add(9000);
    seq_step_set(11, 7, 0, SK_FLAGS, SF_ON), seq_track_set(11, 7, TK_LEN, 32), seq_pat_set(11, PK_LEN, 32), seq_lock(11, 7, 0, P_SLICES, 0);
    seq_select(11), joue(64, 0);                                                         /* le break entier, deux fois */
    seq_select(10), joue(64, ~(1 << 7) & 4095);                                          /* les tranches seules */
    lab_sel(0), lab_sample(k), lab_set(P_DAMT, 40);
    for (i = 0; i < 64; i += 4) seq_step_set(10, 0, i, SK_FLAGS, SF_ON);
    seq_lock(10, 0, 56, P_TUNE, 28), seq_lock(10, 0, 60, P_SREV, 1);
    joue(128, 0);
    h[10] = (uint32_t)total * 4, h[1] = 36 + h[10], fseek(f, 0, SEEK_SET), fwrite(h, 4, 11, f);
    printf("samples.wav : %.1f s, banque %d blocs\n", total / 44100.0, smp_blocks());
    return fclose(f) != 0;
}