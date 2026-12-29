/* SPDX-License-Identifier: MPL-2.0 */
/* Les moteurs seuls, avant le filtre et la distorsion de la piste. */
#include "test.h"
#include "sine4.h"
#include "kick3.h"
#include "drum2.h"

#define N 44100
#define S(n, o) (P_S1 + (n - 1) * O_N + (o))
static sine4_t y; static kick3_t k; static drum2_t d; static mod_t m; static sound_t s;
static float a[N], b[N], sub[N];
static uint8_t near_v(int id, float want)
{
    int i, best = 0;
    for (i = 0; i <= param_max(id); i++) if (fabsf(param_val(id, (uint8_t)i) - want) < fabsf(param_val(id, (uint8_t)best) - want)) best = i;
    return (uint8_t)best;
}
/* joue une note ; every : la rejoue toutes les 'every' trames ; off : la lache */
static void play(const patch_t *p, float *o, float note, int every, int off)
{
    int i; float sb;
    memset(&y, 0, sizeof y), memset(&k, 0, sizeof k), memset(&d, 0, sizeof d);
    mod_init(&m, 1), sound_load(&s, p);
    for (i = 0; i < N; i++) {
        if (!i || (every && !(i % every))) {
            mod_note(&m, 1);
            if (p->engine == ENG_SINE4) sine4_on(&y, note, 1, 0);
            else if (p->engine == ENG_KICK) kick3_hit(&k, note, 1);
            else drum2_hit(&d, p->engine, note, 1);
        }
        if (i == off && off) sine4_off(&y);
        if (!(i % CTLN)) {
            mod_tick(&m, &s, 180, 0);
            if (p->engine == ENG_SINE4) sine4_tick(&y, &s, &m);
            else if (p->engine == ENG_KICK) kick3_tick(&k, &s, &m);
            else drum2_tick(&d, &s, &m);
        }
        mod_run(&m, &s);
        sb = 0;
        o[i] = p->engine == ENG_SINE4 ? sine4_run(&y, &m) : p->engine == ENG_KICK ? kick3_run(&k, &m, &sb) : drum2_run(&d, &m);
        sub[i] = sb, o[i] += sb;
    }
}
static patch_t base(int algo)
{
    patch_t p; int i;
    memset(&p, 0, sizeof p);
    patch_init(&p, ENG_SINE4);
    p.p[P_ALGO] = (uint8_t)(algo - 1);
    for (i = 1; i <= 4; i++) p.p[S(i, O_SUS)] = 127, p.p[S(i, O_DEC)] = 127;
    return p;
}
SUITE(sine4)
{
    patch_t p = base(7), q; int i, j; static float r[8][N]; double r0;
    for (i = 2; i <= 4; i++) p.p[S(i, O_LEVEL)] = 0;
    play(&p, a, 69, 0, 0); t_spec(a + 4000, 32768);
    NEAR(t_freq(a, N), 440, 0.5);
    for (i = 2; i <= 8; i++) LESS(t_db(t_tone(440.0f * i) / t_tone(440)), -45);
    p = base(1), p.p[S(2, O_LEVEL)] = 64, p.p[S(3, O_LEVEL)] = 0;
    play(&p, a, 69, 0, 0); t_spec(a + 4000, 32768);
    LESS(0.05, t_tone(440)); LESS(0.02, t_tone(1320)); LESS(0.02, t_tone(2200)); LESS(t_tone(1000), 0.002);
    p = base(6), p.p[S(1, O_FIXED)] = p.p[S(2, O_FIXED)] = 1, p.p[S(3, O_LEVEL)] = 0;
    p.p[S(1, O_RATIO)] = 85, p.p[S(2, O_RATIO)] = 65;
    sound_load(&s, &p);
    { float f1 = osc_hz(&s, 0, 0), f2 = osc_hz(&s, 1, 0);
      play(&p, a, 69, 0, 0); t_spec(a + 4000, 32768);
      LESS(0.05, t_tone(f1 - f2)); LESS(0.05, t_tone(f1 + f2)); LESS(t_db(t_tone(f1) / t_tone(f1 + f2)), -30); }
    for (i = 0; i < 8; i++) { p = base(i + 1); play(&p, r[i], 57, 0, 0); LESS(0.05, t_rms(r[i], N)); }
    for (i = 0; i < 8; i++) for (j = 0; j < i; j++) LESS(0.01, t_diff(r[i], r[j], N));
    /* plus de modulation : plus d'aigus, meme niveau */
    p = base(2), p.p[S(3, O_LEVEL)] = 0, p.p[S(2, O_LEVEL)] = 10;
    play(&p, a, 45, 0, 0); r0 = t_rms(a, N); t_spec(a + 4000, 32768); { double h = t_band(500, 18000);
    p.p[S(2, O_LEVEL)] = 110; play(&p, b, 45, 0, 0); t_spec(b + 4000, 32768); LESS(h * 10, t_band(500, 18000)); }
    LESS(fabs(t_db(t_rms(b, N) / r0)), 3);
    /* chaque destination de S2 s'entend */
    p = base(2); play(&p, a, 45, 0, 0);
    for (i = 0; i < 4; i++) { q = p, q.c[0] = (conn_t){SRC_LFO1, (uint8_t)(4 + i), 60}; play(&q, b, 45, 0, 0); LESS(0.005, t_diff(a, b, N)); }
    /* notes tres rapides : pas de clic */
    p = base(2), p.p[S(1, O_ATT)] = p.p[S(2, O_ATT)] = p.p[S(3, O_ATT)] = 30;
    play(&p, a, 45, 0, 0); play(&p, b, 45, N / 32, 0); LESS(t_step(b, N), 1.5 * t_step(a, N));
    /* relache */
    p.p[S(1, O_REL)] = p.p[S(3, O_REL)] = near_v(S(1, O_REL), 100);
    play(&p, a, 45, 0, 20000); CHECK(!sine4_active(&y)); LESS(t_peak(a + 20000 + 6615, 4000), 0.001);
    /* slide : l'enveloppe continue */
    { float e; memset(&y, 0, sizeof y); sine4_on(&y, 40, 1, 0);
      for (i = 0; i < 9600; i++) { if (!(i % CTLN)) sine4_tick(&y, &s, &m); sine4_run(&y, &m); }
      e = y.o[0].env.e; { float n0 = y.note; sine4_on(&y, 52, 1, 1); NEAR(y.note, n0, 0); }
      for (i = 0; i < CTLN; i++) { if (!i) sine4_tick(&y, &s, &m); sine4_run(&y, &m); }
      NEAR(y.o[0].env.e, e, 0.02); CHECK(y.note > 40 && y.note < 52); }
}
SUITE(kick3)
{
    patch_t p; int i; double e1; float r0;
    memset(&p, 0, sizeof p);
    patch_init(&p, ENG_KICK);
    p.p[S(3, O_LEVEL)] = 100, p.p[S(3, O_DEC)] = 110, p.p[P_GATE] = 127, p.p[P_CLICK] = 0;
    play(&p, a, 31, 0, 0); LESS(fabs(12 * log2(t_freq(sub + 6615, 6615) / 49.0)), 0.5);
    memcpy(b, sub, sizeof b);
    p.p[P_D1] = p.p[P_D2] = p.p[S(1, O_SHAPE)] = 127, p.p[P_PLIE] = 127;
    play(&p, a, 31, 0, 0); CHECK(!memcmp(b, sub, sizeof b)); LESS(0.05, t_rms(sub, N));
    /* MOD suit la chute, ou pas */
    patch_init(&p, ENG_KICK);
    for (i = 0; i < 2; i++) {
        float lo = 1e9f, hi = 0, flo = 1e9f, fhi = 0; int j;
        p.p[P_FOLLOW] = (uint8_t)i;
        memset(&k, 0, sizeof k), mod_init(&m, 1), sound_load(&s, &p), kick3_hit(&k, 31, 1);
        for (j = 0; j < 8820; j++) {
            float sb, r;
            if (!(j % CTLN)) kick3_tick(&k, &s, &m);
            kick3_run(&k, &m, &sb), r = k.f2 / k.f1;
            if (r < lo) lo = r;
            if (r > hi) hi = r;
            if (k.f2 < flo) flo = k.f2;
            if (k.f2 > fhi) fhi = k.f2;
        }
        if (i) { LESS(hi / lo, 1.01); LESS(2, fhi / flo); } else { LESS(fhi / flo, 1.001); LESS(2, hi / lo); }
    }
    /* declin de MOD : court = attaque, long = queue */
    patch_init(&p, ENG_KICK);
    p.p[P_CLICK] = 0, p.p[P_GATE] = 127, p.p[S(1, O_DEC)] = 120, p.p[S(3, O_LEVEL)] = 0, p.p[P_D1] = p.p[P_D2] = 0, p.p[S(2, O_LEVEL)] = 110, p.p[S(2, O_RATIO)] = 85, p.p[P_LP] = 127;
    p.p[S(2, O_DEC)] = near_v(S(2, O_DEC), 400);
    play(&p, a, 31, 0, 0); t_spec(a + 4410, 11025); e1 = t_band(1000, 18000);
    p.p[S(2, O_DEC)] = near_v(S(2, O_DEC), 10);
    play(&p, a, 31, 0, 0); t_spec(a + 4410, 11025); LESS(10 * log10(t_band(1000, 18000) / e1), -12);
    /* longueur, continu, frappes rapides */
    patch_init(&p, ENG_KICK);
    p.p[P_GATE] = near_v(P_GATE, 150), p.p[S(1, O_DEC)] = p.p[S(3, O_DEC)] = 127;
    play(&p, a, 31, 0, 0); LESS(t_db(t_peak(a + 8820, 4410)), -50); LESS(fabs(t_mean(a, N)), 0.005);
    p.p[P_GATE] = 127, p.p[P_CLICK] = 0;
    play(&p, a, 31, 0, 0), r0 = (float)t_step(a, N); play(&p, b, 31, 1764, 0); LESS(t_step(b, N), 1.5 * r0);
}
SUITE(drum2)
{
    patch_t p, q; int i; float hz;
    static const uint8_t O[4] = {O_RATIO, O_LEVEL, O_DEC, O_SHAPE};
    memset(&p, 0, sizeof p);
    patch_init(&p, ENG_PERC);
    play(&p, a, 57, 0, 0); LESS(0.02, t_rms(a, N));
    for (i = 0; i < 4; i++) { q = p, q.p[S(2, O[i])] = i == 0 ? 90 : 110; play(&q, b, 57, 0, 0); LESS(0.002, t_diff(a, b, N)); }
    p.p[S(1, O_DEC)] = p.p[S(2, O_DEC)] = near_v(S(1, O_DEC), 200), p.p[P_NDEC] = near_v(P_NDEC, 200);
    play(&p, a, 57, 0, 0); LESS(t_peak(a + 13230, 4410), 0.001); CHECK(!drum2_active(&d));
    p.p[P_NOISE] = 0; play(&p, a, 57, 0, 0), play(&p, b, 57, 1764, 0); LESS(t_step(b, N), 1.5 * t_step(a, N));
    /* SNARE : S3 module les deux corps */
    patch_init(&p, ENG_SNARE);
    p.p[P_NOISE] = 0, p.p[P_SW1] = 0, p.p[S(1, O_DEC)] = p.p[S(2, O_DEC)] = p.p[S(3, O_DEC)] = 127, p.p[S(2, O_LEVEL)] = 100;
    p.p[S(1, O_RATIO)] = 42, p.p[S(2, O_RATIO)] = 72, p.p[S(3, O_FIXED)] = 1, p.p[S(3, O_RATIO)] = 60, p.p[S(3, O_LEVEL)] = 0;
    sound_load(&s, &p); { float f1 = osc_hz(&s, 0, 57), f2 = osc_hz(&s, 1, 57), f3 = osc_hz(&s, 2, 57), s1, s2;
    play(&p, a, 57, 0, 0); t_spec(a, 32768), s1 = t_tone(f1 + f3), s2 = t_tone(f2 + f3);
    p.p[S(3, O_LEVEL)] = 60; play(&p, a, 57, 0, 0); t_spec(a, 32768); LESS(s1 * 5 + .001, t_tone(f1 + f3)); LESS(s2 * 5 + .001, t_tone(f2 + f3)); }
    /* SNARE : bruit seul, centre au bon endroit */
    for (i = 1; i <= 3; i++) p.p[S(i, O_LEVEL)] = 0;
    p.p[P_NOISE] = 127, p.p[P_NDEC] = 127, hz = param_val(P_NFREQ, p.p[P_NFREQ]);
    play(&p, a, 57, 0, 0); t_spec(a, 32768);
    { double best = 0, at = 0, f; for (f = 100; f < 16000; f *= 1.06) { double e = t_band((float)(f / 1.26), (float)(f * 1.26)); if (e > best) best = e, at = f; }
      LESS(fabs(log2(at / hz)), 0.34); }
}
