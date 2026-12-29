/* SPDX-License-Identifier: MPL-2.0 */
/* Les samples : la banque, la voix, et leur place dans une piste et dans un projet. */
#include "reserve.h"
#include "test.h"
#include "import.h"
#include "ref/avant-samples.h"
#define N 44100
static float o[N], q[N];
static track_t t;
static void nom(const char *s) { memset(smp_name(), 0, 16), strncpy(smp_name(), s, 15); }
static int sinus(int n, float hz, float amp) { int i; for (i = 0; i < n; i++) smp_in()[i] = (int16_t)(32767 * amp * sin(6.283185307 * hz * i / 22050)); nom("SINUS"); return smp_add(n); }
/* quatre quarts, quatre hauteurs : 500, 1000, 1500, 2000 Hz */
static int quarts(void) { int i; for (i = 0; i < 22050; i++) smp_in()[i] = (int16_t)(20000 * sin(6.283185307 * 500 * (1 + i * 4 / 22050) * i / 22050)); nom("QUARTS"); return smp_add(22050); }
static void vide(void) { int i; for (i = 0; i < SMP_N; i++) smp_del(i); }
static void base(patch_t *p, int slot) { patch_sample(p, slot, "T"); p->p[P_CUT] = 127, p->p[P_DAMT] = 0, p->p[P_RES] = 0; }
static void rec(float *x, int n) { int i; static float r[N]; track_render(&t, x, r, n, 174, 0); for (i = 0; i < n; i++) x[i] = .5f * (x[i] + r[i]); }
static void go(const patch_t *p, float note, float *x, int n) { track_init(&t, 5), track_patch(&t, p), track_on(&t, note, 1, 0), rec(x, n); }
static uint8_t near_v(int id, float w) { int i, b = 0; for (i = 0; i <= param_max(id); i++) if (fabsf(param_val(id, (uint8_t)i) - w) < fabsf(param_val(id, (uint8_t)b) - w)) b = i; return (uint8_t)b; }

SUITE(sample_banque)
{
    static uint8_t sav[SMP_BANK]; int16_t b[SMP_BLOCK]; int i, j, a, c, n; double e, s; uint32_t x = 9;
    /* qualite : l'erreur reste loin sous le son */
    for (j = 0; j < 3; j++) {
        static const float F[3] = {60, 440, 3000}; static int16_t src[8000];
        vide(), a = sinus(8000, F[j], .8f); CHECK(a == 0 && smp_len(0) == 8000);
        for (i = 0; i < 8000; i++) src[i] = (int16_t)(32767 * .8f * sin(6.283185307 * F[j] * i / 22050));
        for (e = s = 0, i = 0; i < 8000; i++) { if (!(i % SMP_BLOCK)) smp_get(0, i / SMP_BLOCK, b); e += pow(b[i % SMP_BLOCK] - src[i], 2), s += pow(src[i], 2); }
        LESS(j == 2 ? 18 : 30, 10 * log10(s / (e + 1)));
    }
    /* carre a fond : ni debordement ni retournement */
    for (i = 0; i < 4000; i++) smp_in()[i] = i / 50 & 1 ? 32767 : -32768;
    vide(), smp_add(4000); for (i = 0; i < 4000; i++) { if (!(i % SMP_BLOCK)) smp_get(0, i / SMP_BLOCK, b); if (i % 50 > 12) CHECK((b[i % SMP_BLOCK] > 0) == (i / 50 & 1)); }
    /* effacer tasse la banque, les numeros des autres ne bougent pas */
    vide(), a = sinus(1000, 100, .5f), c = sinus(3000, 700, .5f), n = sinus(500, 900, .5f); CHECK(a == 0 && c == 1 && n == 2);
    { int16_t v[SMP_BLOCK]; smp_get(2, 1, v), smp_del(1), smp_get(2, 1, b); CHECK(!memcmp(v, b, sizeof b)); }
    CHECK(smp_len(1) == 0 && smp_len(2) == 500 && !smp_title(1)[0]); CHECK(smp_blocks() == 8 + 4); CHECK(sinus(200, 50, .5f) == 1);
    { int16_t v[SMP_BLOCK]; smp_get(2, 1, v), smp_del(1), sinus(20000, 60, .9f), smp_get(2, 1, b); CHECK(!memcmp(v, b, sizeof b)); e = 0; for (i = 0; i < SMP_BLOCK; i++) e += abs(b[i]); LESS(1e5, e); }        /* sa place n'est pas reprise par le suivant */
    /* refus : trop court, trop long, plein, plus de place */
    CHECK(smp_add(0) == -3 && smp_add(-5) == -3 && smp_add(SMP_IN + 1) == -3);
    vide(); CHECK(smp_room() == RES_BLOCKS * SMP_BLOCK); CHECK(smp_add(smp_room() + 1) == -2); CHECK(smp_add(smp_room()) == 0); CHECK(smp_room() == 0 && smp_add(16) == -2);
    n = smp_save(); CHECK(n > 0 && n <= SMP_BANK); CHECK(smp_load(n) && smp_room() == 0);
    vide(); for (i = 0; i < SMP_N; i++) CHECK(sinus(300, 200, .3f) == i); CHECK(sinus(300, 200, .3f) == -1);
    n = smp_save(); CHECK(n <= SMP_BANK);
    /* noms : rien de dangereux ne passe dans la page */
    vide(), nom("<b>\"x'&"), smp_add(100); CHECK(!strpbrk(smp_title(0), "<>\"'&")); nom(""), smp_add(100); CHECK(smp_title(1)[0]);
    /* banque enregistree, relue, abimee */
    vide(), sinus(1000, 100, .5f), quarts(), smp_del(0), n = smp_save(), memcpy(sav, smp_buf(), (size_t)n);
    vide(), memcpy(smp_buf(), sav, (size_t)n); CHECK(smp_load(n)); CHECK(smp_len(0) == 0 && smp_len(1) == 22050 && !strcmp(smp_title(1), "QUARTS")); CHECK(smp_save() == n && !memcmp(sav, smp_buf(), (size_t)n));
    for (i = 0; i < n; i += 1 + n / 300) if (i != 4) { memcpy(smp_buf(), sav, (size_t)n); CHECK(!smp_load(i)); } CHECK(!smp_load(n + 1) && !smp_load(-1) && !smp_load(1 << 28));
    CHECK(smp_save() == n && !memcmp(sav, smp_buf(), (size_t)n));
    for (i = 0; i < 2000; i++) { memcpy(smp_buf(), sav, (size_t)n); for (j = 0; j < 3; j++) x ^= x << 13, x ^= x >> 17, x ^= x << 5, smp_buf()[i & 1 ? x % 25 : x % (uint32_t)n] = (uint8_t)(x >> 24); smp_load(n); for (j = 0; j < SMP_N; j++) { int l = smp_len(j); CHECK(l >= 0 && l <= SMP_BLOCKS * SMP_BLOCK); if (l) smp_get(j, (l - 1) / SMP_BLOCK, b); } }
    for (i = -40; i < 80; i += 3) smp_del(i), smp_get(i, i, b), (void)smp_len(i), (void)smp_title(i), (void)smp_draw(i, i);
    vide(), quarts(); { float *d = smp_draw(0, 100); for (i = 0; i < 100; i++) CHECK(d[i] > .4f && d[i] <= 1); }
}
SUITE(sample_voix)
{
    patch_t p; int i, k; double a;
    vide(), sinus(22050, 1000, .7f), quarts();
    /* hauteur : la note 57 rend le sample tel quel, une octave double */
    base(&p, 0), go(&p, 57, o, 20000); NEAR(t_freq(o + 2000, 16000), 1000, 2); LESS(.1, t_rms(o, 20000));
    go(&p, 69, o, 12000); NEAR(t_freq(o + 2000, 9000), 2000, 4); go(&p, 45, o, 20000); NEAR(t_freq(o + 2000, 16000), 500, 1);
    /* l'attaque est immediate */
    base(&p, 0), go(&p, 57, o, 400); LESS(.05, t_peak(o, 60));
    /* tranches : chacune joue sa hauteur, et s'arrete a la suivante */
    for (k = 0; k < 4; k++) { base(&p, 1), p.p[P_SLICES] = 2, p.p[P_SLICE] = (uint8_t)k, go(&p, 57, o, 20000); NEAR(t_freq(o + 1000, 8000), 500 * (k + 1), 8); LESS(t_rms(o + 13000, 6000), 2e-3); }
    base(&p, 1), p.p[P_SLICES] = 2, p.p[P_SLICE] = 7, go(&p, 57, o, 9000); NEAR(t_freq(o + 1000, 7000), 2000, 8);         /* tranche 8 sur 4 : la quatrieme */
    /* depart et arrivee ; a l'envers ; echanges, le meme morceau */
    base(&p, 1), p.p[P_SST] = 64, go(&p, 57, o, 9000); NEAR(t_freq(o + 1000, 7000), 1500, 8);
    base(&p, 1), p.p[P_SREV] = 1, go(&p, 57, o, 9000); NEAR(t_freq(o + 1000, 7000), 2000, 8);
    base(&p, 1), p.p[P_SST] = 32, p.p[P_SEND] = 62, go(&p, 57, o, 9000); p.p[P_SST] = 62, p.p[P_SEND] = 32, go(&p, 57, q, 9000); CHECK(!memcmp(o, q, 9000 * sizeof(float)));
    /* une fois : va au bout meme lachee ; tenu : s'arrete ; boucle : continue */
    for (k = 0; k < 3; k++) {
        base(&p, 0), p.p[P_SEND] = 64, p.p[P_S1 + O_REL] = 10, p.p[P_SMODE] = (uint8_t)k, go(&p, 57, o, 4000), track_off(&t), rec(o, 8000), a = t_rms(o + 4000, 4000);
        if (k) LESS(a, 1e-3); else LESS(.1, a);
        go(&p, 57, o, 40000), a = t_rms(o + 30000, 9000); if (k == 2) LESS(.1, a); else LESS(a, 1e-3);
    }
    /* STOP : silence rapide, quel que soit le mode */
    for (k = 0; k < 3; k++) { base(&p, 0), p.p[P_SMODE] = (uint8_t)k, p.p[P_S1 + O_REL] = 127, go(&p, 57, o, 4000), track_choke(&t), rec(o, 12000); LESS(t_rms(o + 8000, 4000), 1e-3); }
    /* pas de claquement : boucle, fin de tranche, coups rapproches */
    base(&p, 0), p.p[P_SST] = 10, p.p[P_SEND] = 23, p.p[P_SMODE] = SMP_LOOP, go(&p, 45, o, N); LESS(t_step(o + 200, N - 200), .12);
    base(&p, 0), p.p[P_SLICES] = 4, go(&p, 45, o, 8000); LESS(t_step(o + 100, 7900), .12);
    base(&p, 0), go(&p, 45, o, 1003); { float l = o[1002]; track_on(&t, 45, 1, 0), rec(o, 100); LESS(fabs(o[0] - l), .12); LESS(t_step(o, 100), .2); }
    /* sample efface ou remplace pendant qu'il joue, sample absent */
    base(&p, 0), go(&p, 57, o, 4000), smp_del(0), rec(o, 8000); CHECK(t_finite(o, 8000)); LESS(t_step(o, 8000), .2); LESS(t_rms(o + 4000, 4000), 1e-3);
    go(&p, 57, o, 4000); LESS(t_peak(o, 4000), 1e-3); sinus(22050, 1000, .7f), go(&p, 57, o, 4000), smp_del(0), sinus(16, 1000, .7f), rec(o, 4000); CHECK(t_finite(o, 4000)); go(&p, 57, o, 4000); CHECK(t_finite(o, 4000));
    for (i = 1; i < 6; i++) { base(&p, 0), p.p[P_SMODE] = SMP_LOOP, p.p[P_SLICES] = (uint8_t)i, go(&p, 100, o, 4000); CHECK(t_finite(o, 4000)); }
    /* modulations : chute de hauteur, LFO, repli, anneau */
    vide(), sinus(22050, 1000, .7f), base(&p, 0), go(&p, 57, o, 16384);
    base(&p, 0), p.p[P_SW1] = 60, go(&p, 57, q, 16384); LESS(1300, t_freq(q + 100, 900));
    base(&p, 0), p.c[0] = (conn_t){SRC_LFO1, M_PITCH, 60}, go(&p, 57, q, 16384); LESS(.05, t_diff(o, q, 16384));
    base(&p, 0), p.p[P_PLIE] = 90, go(&p, 57, q, 16384); t_spec(o, 16384); a = t_tone(3000); t_spec(q, 16384); LESS(10 * a, t_tone(3000));
    base(&p, 0), p.p[P_S1 + O_N + O_LEVEL] = 127, p.p[P_S1 + O_N + O_DEC] = 127, p.p[P_S1 + O_N + O_SUS] = 127, go(&p, 57, q, 16384); LESS(.05, t_diff(o, q, 16384));
    a = t_diff(o, q, 16384), p.p[P_MORD] = 24, go(&p, 57, q, 16384); LESS(t_diff(o, q, 16384), .8 * a); LESS(.05 * a, t_diff(o, q, 16384));
    p.p[P_MORD] = 0, go(&p, 57, q, 16384); LESS(t_diff(o, q, 16384), 1e-6);
    base(&p, 0), p.p[P_CUT] = near_v(P_CUT, 200), go(&p, 57, q, 16384); LESS(t_rms(q, 16384), .3 * t_rms(o, 16384));
}
SUITE(sample_projet)
{
    static uint8_t a[140000]; patch_t p, z; int i, n; const char *js;
    /* un son et un projet d'avant se relisent, chaque verrou a sa place */
    memset(&z, 0, sizeof z), lab_init(1), lab_load(14);
    CHECK(sizeof OLD_SON == PATCH_OLD && patch_read(&z, OLD_SON, PATCH_OLD)); preset_get(14, &p);
    CHECK(!strcmp(z.name, p.name) && z.engine == p.engine && !memcmp(z.p, p.p, P_N) && !memcmp(z.c, p.c, sizeof z.c));
    memcpy(lab_buffer(), OLD_SON, sizeof OLD_SON); CHECK(lab_patch_load((int)sizeof OLD_SON));
    lab_init(1), memcpy(seq_buffer(), OLD_PROJET, sizeof OLD_PROJET); CHECK(seq_read((int)sizeof OLD_PROJET));
    CHECK(seq_step_get(2, 8, 5, SK_FLAGS) == 3 && seq_step_get(2, 8, 5, SK_NOTE) == 12); CHECK(seq_lock_get(2, 8, 5, P_CUT) == 33 && seq_lock_get(2, 8, 5, P_N + 2) == 150 && seq_locks(2, 8, 5) == 2);
    CHECK(seq_song_get(0, 0) == 2 && seq_song_get(0, 1) == 4); CHECK(seq_kit(7)->engine != ENG_SAMPLE);                      /* sa huitieme piste garde son ancien son */
    n = seq_write(), memcpy(a, seq_buffer(), (size_t)n); CHECK(a[3] == '4' && seq_read(n) && seq_write() == n && !memcmp(a, seq_buffer(), (size_t)n));
    for (i = 0; i < (int)sizeof OLD_PROJET; i += 7) { memcpy(seq_buffer(), OLD_PROJET, sizeof OLD_PROJET); CHECK(!seq_read(i)); } CHECK(seq_write() == n && !memcmp(a, seq_buffer(), (size_t)n));
    /* un pas choisit la tranche, le sample et le sens */
    vide(); CHECK(smp_house() == 0); quarts();
    lab_init(1); CHECK(seq_kit(7)->engine == ENG_SAMPLE);
    lab_sel(7), lab_sample(1); CHECK(lab_engine() == ENG_SAMPLE && lab_get(P_SMP) == 1 && !strcmp(seq_kit(7)->name, "QUARTS")); lab_sample(9), lab_sample(-1), lab_sample(99); CHECK(lab_get(P_SMP) == 1);
    seq_step_set(0, 7, 0, SK_FLAGS, SF_ON); CHECK(seq_lock(0, 7, 0, P_SLICES, 2) && seq_lock(0, 7, 0, P_SLICE, 3)); seq_bpm(174), seq_play(1, 0);
    { float *f = seq_render(128); int k = 0; while (k < 8192) { for (i = 0; i < 128 && k < 8192; i++) o[k++] = f[i]; f = seq_render(128); } } NEAR(t_freq(o + 1000, 7000), 2000, 10);
    seq_play(0, 0); for (i = 0; i < 200; i++) seq_render(128); { float *f = seq_render(128); LESS(t_peak(f, 256), 1e-3); }
    /* HASARD garde le sample et le decoupage */
    lab_set(P_SLICES, 3), lab_set(P_SLICE, 5); for (i = 1; i < 30; i++) { lab_random((uint32_t)i); CHECK(lab_engine() == ENG_SAMPLE && lab_get(P_SMP) == 1 && lab_get(P_SLICES) == 3 && lab_get(P_SLICE) == 5); }
    /* le break maison : deux mesures a 174, fort, sans continu, toujours pareil */
    NEAR(smp_len(0) / 22050.0, 32 * 15.0 / 174, .01); { float *d = smp_draw(0, 32), m = 0; for (i = 0; i < 32; i++) if (d[i] > m) m = d[i]; LESS(.85, m); LESS(.3, d[0]); LESS(.3, d[4]); }
    { int16_t u[SMP_BLOCK], v[SMP_BLOCK]; smp_get(0, 50, u), n = smp_house(), smp_get(n, 50, v); CHECK(n == 2 && !memcmp(u, v, sizeof u)); }
    js = lab_params_json(); CHECK(strstr(js, "\"BOUCLE\"") && strstr(js, "\"32\"")); LESS(strlen(js), 16383);
}