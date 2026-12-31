/* SPDX-License-Identifier: MPL-2.0 */
/* Une piste : un moteur, ses modulations, puis filtre, distorsion, volume et panoramique. */
#pragma once
#include "sine4.h"
#include "kick3.h"
#include "drum2.h"
#include "sample.h"
#include "larsen.h"

enum { F_TRIBE, F_HARDTEK, F_MENTAL, F_MCORE, F_ACID, F_GABBER, F_FRENCH, F_UPTEMPO, F_BASS, F_LEAD, F_PERC, F_SNARE, F_SAMPLE, F_SYNTHE, F_N };
extern const char *const FAM_NAMES[F_N];

typedef struct track {
    sound_t s;
    mod_t m;
    sine4_t y;
    kick3_t k;
    drum2_t d;
    smp_t z;
    svf_t lp, f2, f3;                    /* f2, f3 : les deux autres bandes de la voyelle */
    larsen_t la; queue_t q; wide_t w;
    float cut, res, cset, rset, dlp, ddc, ddx, dc, dcx, vel;
    ramp_t amt, l, r;
    dek_t ek, dk;                        /* contre les sauts : a la sortie du moteur, a la sortie de la piste */
    int n;
    uint8_t ft, type, jump, loud, still;     /* loud : on l'a entendue depuis le dernier bloc ; still : muette, on ne la calcule plus */
} track_t;

void track_init(track_t *t, uint32_t seed);
void track_patch(track_t *t, const patch_t *p);
void track_set(track_t *t, int id, int v);               /* borne v, ignore un id inconnu */
void track_conn(track_t *t, int i, conn_t c);            /* ignore une connexion invalide */
void track_on(track_t *t, float note, float vel, int slide);
void track_off(track_t *t);
void track_choke(track_t *t);                            /* comme track_off, et un sample se tait aussi */
void track_render(track_t *t, float *l, float *r, int n, float bpm, float kick);
void track_render_w(track_t *t, float *l, float *r, int n, float bpm, const float *kick, int h, work_t *b);  /* kick[0] avant la trame h, kick[1] apres ; b : la place de travail, une par coeur */
int conn_ok(conn_t c);
extern float track_large;                                /* 1 ; vers 0 quand la machine est debordee : la LARGEUR se referme */
float patch_root(const patch_t *p);                      /* la note de base d'un son */

void patch_random(patch_t *p, uint32_t seed);            /* garde le moteur et la famille */
#define PATCH_BYTES (4 + 16 + 2 + P_N + 18)              /* "STK1", nom, moteur, famille, reglages, connexions */
#define PATCH_OLD (PATCH_BYTES - P_N + P_OLD)            /* un son d'avant les samples : lu aussi */
#define PATCH_MID (PATCH_BYTES - P_N + P_MID)            /* un son d'avant les ondes : lu aussi */
#define PATCH_WAV (PATCH_BYTES - P_N + P_WAV)            /* un son d'avant le larsen : lu aussi */
void patch_sample(patch_t *p, int slot, const char *name);
void patch_write(const patch_t *p, uint8_t *out);
int patch_read(patch_t *p, const uint8_t *in, int len);  /* 0 si refuse, et p ne change pas */

static inline float softlim(float x)                     /* droit jusqu'a 0.8, puis courbe jusqu'a 1 */
{
    float a = x < 0 ? -x : x;
    if (a <= .8f) return x;
    a = .8f + .2f * sat((a - .8f) * 5);
    return x < 0 ? -a : a;
}
