/* SPDX-License-Identifier: MPL-2.0 */
/* Petit banc de test : CHECK, NEAR, SUITE, et une analyse de spectre. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int t_fail, t_checks;
extern const char *t_golden;
void t_bad(const char *file, int line, const char *what, double a, double b);
#define CHECK(c) (t_checks++, (c) ? (void)0 : t_bad(__FILE__, __LINE__, #c, 0, 0))
#define NEAR(a, b, tol) do { double a_ = (a), b_ = (b); t_checks++; if (!(fabs(a_ - b_) <= (tol))) t_bad(__FILE__, __LINE__, #a " ~ " #b, a_, b_); } while (0)
#define LESS(a, b) do { double a_ = (a), b_ = (b); t_checks++; if (!(a_ < b_)) t_bad(__FILE__, __LINE__, #a " < " #b, a_, b_); } while (0)
#define SUITE(n) void suite_##n(void); void suite_##n(void)

/* spectre : fenetre de Hann, 32768 points ; t_mag[k] = amplitude a k * 44100 / 32768 Hz */
#define TN 32768
extern float t_mag[TN / 2];
void t_spec(const float *x, int n);
float t_tone(float hz);                  /* amplitude du pic a +-3 raies */
double t_band(float a, float b);         /* energie entre a et b Hz */
double t_rms(const float *x, int n);
double t_mean(const float *x, int n);
double t_peak(const float *x, int n);
double t_step(const float *x, int n);    /* plus grand ecart entre deux trames */
double t_diff(const float *a, const float *b, int n);   /* RMS de la difference */
double t_db(double x);
int t_finite(const float *x, int n);
float t_freq(const float *x, int n);     /* par passages a zero montants interpoles */
