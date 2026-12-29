/* SPDX-License-Identifier: MPL-2.0 */
/* Cout des moteurs face a ceux de FTEK-1, sur ce PC. Ce n'est pas une mesure de la FM-1. */
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include "import.h"
#include "live.h"
float ref_syn(int n);
float ref_kick(int n);
static sound_t s; static mod_t m;
static void load(const char *name)
{
    patch_t p; int i, j;
    for (i = 0; preset_get(i, &p); i++) { for (j = 0; name[j] && name[j] == p.name[j]; j++) {} if (!name[j]) break; }
    sound_load(&s, &p), mod_init(&m, 1), mod_note(&m, 1);
}
static float our_sine(int n)
{
    static sine4_t y; float a = 0; int i;
    load("CRI MENTAL"), sine4_on(&y, 43, 1, 0);
    for (i = 0; i < n; i++) { if (!(i % CTLN)) mod_tick(&m, &s, 175, 0), sine4_tick(&y, &s, &m); mod_run(&m, &s); a += sine4_run(&y, &m); }
    return a;
}
static float our_kick(int n)
{
    static kick3_t k; float a = 0, b; int i;
    load("HARDTEK SEC");
    for (i = 0; i < n; i++) { if (!(i % 8000)) kick3_hit(&k, 31, 1), k.fresh = 1; if (!(i % CTLN)) mod_tick(&m, &s, 175, 0), kick3_tick(&k, &s, &m); mod_run(&m, &s); a += kick3_run(&k, &m, &b) + b; }
    return a;
}
static float smp(int n, float note, int ring)
{
    static smp_t z; patch_t p; float a = 0; int i;
    patch_sample(&p, 0, "T"), p.p[P_SMODE] = SMP_LOOP; if (ring) p.p[P_S1 + O_N + O_LEVEL] = 127, p.p[P_S1 + O_N + O_SUS] = 127;
    sound_load(&s, &p), mod_init(&m, 1), mod_note(&m, 1), smp_hit(&z, &s, note);
    for (i = 0; i < n; i++) { if (!(i % CTLN)) mod_tick(&m, &s, 175, 0), smp_tick(&z, &s, &m); mod_run(&m, &s); a += smp_run(&z, &m); }
    return a;
}
static float smp_nu(int n) { return smp(n, 57, 0); }
static float smp_pire(int n) { return smp(n, 105, 1); }  /* quatre octaves demandees, trois rendues : 4 trames lues pour une, avec l anneau */
static float effets(int n)               /* le filtre, le stutter et la montee ensemble : le pire du live */
{
    static fx_t f; float l[16] = {.5f}, r[16] = {.5f}, a = 0; int i;
    fx_init(&f, 1), f.dj = .5f, fx_stutter(&f, 4000), fx_capture(&f);
    for (i = 0; i < n; i += 16) fx_tick(&f, .7f, 0), fx_run(&f, l, r, 16), a += l[0];
    return a;
}
static int cmp(const void *a, const void *b) { return *(const double *)a < *(const double *)b ? -1 : 1; }
static volatile float sink;
static double cost(float (*f)(int))      /* ns par trame, mediane de 7 passages de 0,5 s */
{
    double t[7]; int i; LARGE_INTEGER q, a, b;
    QueryPerformanceFrequency(&q);
    for (i = 0; i < 7; i++) {
        long n = 0; double e;
        QueryPerformanceCounter(&a);
        do sink += f(44100), n += 44100, QueryPerformanceCounter(&b), e = (double)(b.QuadPart - a.QuadPart) / q.QuadPart; while (e < .5);
        t[i] = e * 1e9 / n;
    }
    qsort(t, 7, sizeof t[0], cmp);
    return t[3];
}
int main(void)
{
    double a = cost(ref_syn), b = cost(our_sine), c = cost(ref_kick), d = cost(our_kick);
    printf("SINUS (CRI MENTAL)  %5.1f ns/trame ; synthe FTEK-1 a 3 dents de scie %5.1f ; rapport %.2f, objectif 1.25 : %s\n", b, a, b / a, b / a <= 1.25 ? "OK" : "TROP CHER");
    printf("KICK (HARDTEK SEC)  %5.1f ns/trame ; kick FTEK-1 %5.1f ; rapport %.2f, objectif 1.60 : %s\n", d, c, d / c, d / c <= 1.6 ? "OK" : "TROP CHER");
    { double e = cost(effets); printf("EFFETS DU LIVE      %5.1f ns/trame au pire, soit %.2f synthe FTEK-1\n", e, e / a); }
    smp_house(); { double e = cost(smp_nu), g = cost(smp_pire); printf("SAMPLE              %5.1f ns/trame, soit %.2f synthe FTEK-1 ; au pire (+3 octaves, anneau) %5.1f, soit %.2f\n", e, e / a, g, g / a); }
    return 0;
}
