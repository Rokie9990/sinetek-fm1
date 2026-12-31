/* SPDX-License-Identifier: MPL-2.0 */
#include "test.h"
#include "lab.h"
#define BAR 60480                        /* 1 mesure a 175 BPM */
#define N (2 * BAR)
static float o[N], b[N];
static void rec(float *x, int n, int blk)
{
    int i, j, k;
    for (i = 0; i < n; i += k) { float *p = lab_render(k = n - i < blk ? n - i : blk); for (j = 0; j < k; j++) x[i + j] = .5f * (p[j] + p[j + k]); }
}
static void sound(int i, float *x) { lab_init(1), lab_load(i), lab_play(1, 175, 0, 0), rec(x, N, 128); }
static uint32_t print_of(const float *x)
{
    uint32_t h = 2166136261u; int i;
    for (i = 0; i < N; i++) h = (h ^ (uint32_t)(int32_t)(x[i] * 32767)) * 16777619u;
    return h;
}
int golden_write(const char *path)
{
    FILE *f = fopen(path, "wb"); int i;
    if (!f) return 1;
    for (i = 0; i < PRESET_N; i++) sound(i, o), fprintf(f, "%08x %s\n", (unsigned)print_of(o), lab_preset_name(i));
    return fclose(f) != 0;
}
SUITE(presets)
{
    static double band[96][8]; double lo[5] = {99, 99, 99, 99, 99}, hi[5] = {-99, -99, -99, -99, -99}; int cnt[F_N] = {0}, i, j, k; patch_t p, q;
    FILE *f = fopen(t_golden, "rb");
    CHECK(f != 0); CHECK(PRESET_N == 78 && PRESET_N <= 96); CHECK(!preset_get(-1, &p)); CHECK(!preset_get(PRESET_N, &p));
    for (i = 0; i < PRESET_N; i++) {
        int cat, uses = 0; double pk, rm; unsigned g = 0; char line[64];
        CHECK(preset_get(i, &p)); cnt[p.family]++;
        CHECK(strlen(p.name) >= 1 && strlen(p.name) <= 15);
        for (j = 0; j < i; j++) preset_get(j, &q), CHECK(strcmp(p.name, q.name));
        for (j = 0; j < P_N; j++) CHECK(p.p[j] <= param_max(j));
        for (j = 0; j < 6; j++) { CHECK(conn_ok(p.c[j])); if (p.c[j].src >= SRC_LFO1 && p.c[j].src <= SRC_MENV && p.c[j].dst < 16 && p.c[j].amt) uses = 1; }
        if (p.family == F_BASS || p.family == F_LEAD) CHECK(uses);
        if (p.engine == ENG_KICK) CHECK(p.p[P_S1 + O_N + O_LEVEL] > 0);
        sound(i, o);
        cat = p.engine == ENG_KICK ? 0 : p.family == F_BASS ? 1 : p.family == F_LEAD ? 2 : p.family == F_SYNTHE ? 4 : 3;
        pk = t_peak(o, N), rm = t_db(t_rms(o, N));
        printf("  %2d %-15s crete %.2f rms %6.1f dB continu %.4f\n", i, p.name, pk, rm, t_mean(o, N));
        CHECK(pk >= .5 && pk <= 1);
        if (rm < lo[cat]) lo[cat] = rm;
        if (rm > hi[cat]) hi[cat] = rm;
        t_spec(o, 30240);
        for (k = 0; k < 8; k++) band[i][k] = 10 * log10(t_band(40 * (float)pow(2, k * 1.08), 40 * (float)pow(2, (k + 1) * 1.08)) + 1e-12);
        for (j = 0; j < i; j++) { preset_get(j, &q);
            if ((q.engine == ENG_KICK ? 0 : q.family == F_BASS ? 1 : q.family == F_LEAD ? 2 : q.family == F_SYNTHE ? 4 : 3) == cat) {
                double d = 0; for (k = 0; k < 8; k++) d += fabs(band[i][k] - band[j][k]) / 8;
                if (d < 1.5) printf("  %s et %s se ressemblent\n", p.name, q.name);
                LESS(1.5, d + 1e-9); } }
        if (f && fgets(line, sizeof line, f)) sscanf(line, "%x", &g);
        CHECK(g == print_of(o));
    }
    if (f) fclose(f);
    for (i = 0; i <= F_UPTEMPO; i++) CHECK(cnt[i] >= 1);
    CHECK(cnt[F_BASS] == 17 && cnt[F_LEAD] == 16 && cnt[F_PERC] == 7 && cnt[F_SNARE] == 3 && cnt[F_SYNTHE] == 7);
    LESS(hi[4] - lo[4], 6);
    for (i = 0; i < 3; i++) LESS(hi[i] - lo[i], 6);
}
SUITE(lab)
{
    int i, c = 0, at[16], n = 0; const char *js; patch_t p; uint8_t *buf, sav[PATCH_BYTES];
    /* quatre coups par mesure, a l'heure : le suiveur repart a chaque coup */
    lab_init(1), lab_load(0), lab_play(1, 180, 0, 0);
    for (i = 0; i < 58800 * 2; i++) { float a = lab_kick(); lab_render(1); if (lab_kick() > a + .3f && n < 16) at[n++] = i; }
    CHECK(n == 8); for (i = 0; i < n; i++) CHECK(abs(at[i] - i * 14700) <= 1);
    for (i = 0; i < PRESET_N; i++) if (lab_preset_family(i) == F_BASS) break;
    lab_init(1), lab_load(i), lab_play(1, 175, 1, 1), rec(o, N, 128);
    lab_init(1), lab_load(i), lab_play(1, 175, 1, 1), rec(b, N, 37); CHECK(!memcmp(o, b, sizeof o));
    lab_init(1), lab_load(i), lab_play(1, 60, 1, 0), rec(o, 44, 44); LESS(.5, lab_kick()); rec(o, 13230, 128); LESS(lab_kick(), .05);
    /* arret : silence, meme note tenue */
    lab_play(0, 175, 0, 0), rec(o, N, 128); LESS(t_peak(o + BAR, BAR), 1e-3);
    lab_note(50, 100), rec(o, 4410, 128); LESS(.02, t_rms(o, 4410)); lab_off();
    /* valeurs absurdes : sans effet */
    memcpy(sav, lab_patch(), sizeof sav);
    lab_load(-1), lab_load(9999), lab_set(9999, 5), lab_set(-1, 5), lab_conn(9, 1, 1, 1), lab_conn(0, 99, 0, 0), lab_conn(0, 1, -1, 0), lab_conn(0, 1, 1, 500);
    CHECK(!memcmp(sav, lab_patch(), sizeof sav)); CHECK(!lab_preset_name(-1)[0]); CHECK(lab_get(9999) == 0);
    lab_play(1, 0, 1, 99), rec(o, N, 128); CHECK(t_finite(o, N)); LESS(t_peak(o, N), 1.0001);
    lab_note(-500, 9999), lab_note(5000, -4), rec(o, 4410, 128); CHECK(t_finite(o, 4410));
    /* un son abime est refuse, le son en cours reste */
    lab_load(2), memcpy(sav, lab_patch(), sizeof sav), buf = lab_buffer();
    buf[0] = 'X'; CHECK(!lab_patch_load(PATCH_BYTES)); CHECK(!memcmp(sav, lab_patch(), sizeof sav));
    CHECK(!lab_patch_load(3)); CHECK(!lab_patch_load(99999));
    lab_load(5), memcpy(lab_buffer(), sav, sizeof sav); CHECK(lab_patch_load(PATCH_BYTES)); CHECK(!memcmp(sav, lab_patch(), sizeof sav));
    js = lab_params_json();
    for (i = 0; i < P_N; i++) { char w[40]; snprintf(w, sizeof w, "\"%s\"", PARAMS[i].id); CHECK(strstr(js, w) != 0); }
    for (i = 0; js[i]; i++) c += js[i] == '{' || js[i] == '[' ? 1 : js[i] == '}' || js[i] == ']' ? -1 : 0;
    CHECK(c == 0); CHECK(js[i - 1] == '}');
    (void)p;
}
