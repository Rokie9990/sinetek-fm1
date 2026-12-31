/* SPDX-License-Identifier: MPL-2.0 */
#include "test.h"
#define SUITES X(dsp) X(env) X(params) X(mod) X(sine4) X(ondes) X(echo) X(ondes_projet) X(larsen) X(largeur) X(filtres) X(queue) X(reverb) X(larsen_projet) X(kick3) X(drum2) X(macros) X(fuzz) X(patch) X(presets) X(lab) X(tempo) X(liaison) X(clics) X(connexions) X(fin) X(melodie) X(seq_horloge) X(seq_conditions) X(seq_notes) X(seq_verrous) X(seq_song) X(seq_projet) X(seq_rendu) X(morceau) X(sample_banque) X(sample_voix) X(sample_projet) X(live_mutes) X(live_drop) X(live_montee) X(live_filtre) X(live_stutter) X(live_sidechain) X(live_blocs) X(live_long1) X(live_long2) X(live_long3) X(blocs_flash) X(note_jouee) X(prise_libre) X(prise_lecture) X(prise_bords) X(projet_recu) X(reserve_range) X(reserve_refus) X(reserve_coupure)
#define X(n) void suite_##n(void);
SUITES
#undef X
static const struct { const char *n; void (*f)(void); } S[] = {
#define X(n) {#n, suite_##n},
SUITES
#undef X
};
int t_fail, t_checks;
const char *t_golden;
float t_mag[TN / 2];
void t_bad(const char *file, int line, const char *what, double a, double b)
{
    const char *s = strrchr(file, '\\');
    if (++t_fail <= 15) printf("  %s:%d: %s (%g / %g)\n", s ? s + 1 : file, line, what, a, b);
}
void t_spec(const float *x, int n)
{
    static double re[TN], im[TN];
    int i, j, k, len;
    if (n > TN) n = TN;
    for (i = 0; i < TN; i++) re[i] = i < n ? x[i] * (0.5 - 0.5 * cos(6.283185307 * i / n)) : 0, im[i] = 0;
    for (i = 1, j = 0; i < TN; i++) {
        for (k = TN >> 1; j & k; k >>= 1) j ^= k;
        j |= k;
        if (i < j) { double t = re[i]; re[i] = re[j]; re[j] = t; }
    }
    for (len = 2; len <= TN; len <<= 1)
        for (k = 0; k < len / 2; k++) {
            double c = cos(6.283185307179586 * k / len), s = -sin(6.283185307179586 * k / len);
            for (i = k; i < TN; i += len) {
                double *a = &re[i], *b = &im[i], ur = a[len / 2] * c - b[len / 2] * s, ui = a[len / 2] * s + b[len / 2] * c;
                a[len / 2] = *a - ur, b[len / 2] = *b - ui, *a += ur, *b += ui;
            }
        }
    for (i = 0; i < TN / 2; i++) t_mag[i] = (float)(4 * sqrt(re[i] * re[i] + im[i] * im[i]) / n);
}
float t_tone(float hz)
{
    int k = (int)(hz * TN / 44100 + 0.5f), i;
    float m = 0;
    for (i = k - 3; i <= k + 3; i++) if (i >= 0 && i < TN / 2 && t_mag[i] > m) m = t_mag[i];
    return m;
}
double t_band(float a, float b)
{
    double s = 0; int i;
    for (i = (int)(a * TN / 44100); i < TN / 2 && i < b * TN / 44100; i++) s += (double)t_mag[i] * t_mag[i];
    return s;
}
double t_rms(const float *x, int n) { double s = 0; int i; for (i = 0; i < n; i++) s += (double)x[i] * x[i]; return sqrt(s / n); }
double t_mean(const float *x, int n) { double s = 0; int i; for (i = 0; i < n; i++) s += x[i]; return s / n; }
double t_peak(const float *x, int n) { double m = 0; int i; for (i = 0; i < n; i++) if (fabs(x[i]) > m) m = fabs(x[i]); return m; }
double t_step(const float *x, int n) { double m = 0; int i; for (i = 1; i < n; i++) if (fabs(x[i] - x[i - 1]) > m) m = fabs(x[i] - x[i - 1]); return m; }
double t_diff(const float *a, const float *b, int n) { double s = 0; int i; for (i = 0; i < n; i++) s += ((double)a[i] - b[i]) * ((double)a[i] - b[i]); return sqrt(s / n); }
double t_db(double x) { return 20 * log10(x > 1e-9 ? x : 1e-9); }
int t_finite(const float *x, int n) { int i; for (i = 0; i < n; i++) if (!isfinite(x[i])) return 0; return 1; }
float t_freq(const float *x, int n)
{
    double first = -1, last = -1; int i, c = 0;
    for (i = 1; i < n; i++) if (x[i - 1] < 0 && x[i] >= 0) {
        last = i - x[i] / (x[i] - x[i - 1]);
        if (first < 0) first = last; else c++;
    }
    return c ? (float)(44100.0 * c / (last - first)) : 0;
}
int golden_write(const char *path);
int main(int ac, char **av)
{
    int i, n = (int)(sizeof S / sizeof S[0]);
    if (ac > 1 && !strcmp(av[1], "--list")) { for (i = 0; i < n; i++) puts(S[i].n); return 0; }
    if (ac > 2 && !strcmp(av[1], "--golden")) return golden_write(av[2]);
    t_golden = ac > 2 ? av[2] : "";
    for (i = 0; i < n; i++) if (ac < 2 || !strcmp(av[1], S[i].n)) {
        t_fail = t_checks = 0;
        S[i].f();
        printf("%s %s (%d verifications, %d en echec)\n", S[i].n, t_fail ? "ECHEC" : "OK", t_checks, t_fail);
        if (t_fail) return 1;
    }
    return 0;
}
