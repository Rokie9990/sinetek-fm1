/* SPDX-License-Identifier: MPL-2.0 */
/* Les samples : une banque en ADPCM 4 bits, mono, 22050 Hz, et la voix qui la lit. */
#pragma once
#include "osc.h"
enum { SMP_N = 32, SMP_BLOCK = 128, SMP_BB = 68, SMP_BLOCKS = 2891 };           /* un bloc : 128 trames en 68 octets ; la banque : 192 Ko, 16,8 s */
enum { SMP_ONCE, SMP_HELD, SMP_LOOP };
typedef struct { char name[16]; int at, n; uint16_t gen; } smp_slot_t;           /* at : premier bloc ; n : trames, 0 si vide ; gen change avec le contenu */

const smp_slot_t *smp_slot(int i);                       /* 0 hors limites */
int smp_blocks(void);                                    /* blocs occupes */
void smp_get(int i, int block, int16_t *out);            /* decode un bloc */
int smp_store(int i, const char *name, const uint8_t *data, int frames);         /* dans l'emplacement i, vide ; 0 si refuse */
void smp_drop(int i);
int smp_bank_write(uint8_t *out);                        /* rend la taille : au plus SMP_BANK */
int smp_bank_read(const uint8_t *in, int len);           /* 0 si refuse, et rien ne change */
void smp_map(const uint8_t *dir, int n, const uint8_t *const *sectors);           /* machine (SMP_FLASH) : la banque de la reserve (reserve.h) */
#define SMP_BANK (4 + SMP_N * 21 + SMP_BLOCKS * SMP_BB)
extern const int16_t ADPCM_STEP[89];
int adpcm_next(int *p, int *k, int code);

typedef struct {
    int16_t b[SMP_BLOCK];
    float h[4], fr, note, pe, off;       /* h : les quatre trames autour du point de lecture ; off : le saut d'une boucle, qui fond */
    ramp_t rate, lev, shp;
    env_t env;
    osc_t o;
    dek_t dk;
    int blk, i, lo, hi;
    uint16_t gen;
    uint8_t slot, on, rev, mode, kill, fresh, ring;
} smp_t;
void smp_hit(smp_t *z, const sound_t *s, float note);
void smp_off(smp_t *z);                                  /* une lecture « une fois » va au bout */
void smp_choke(smp_t *z);                                /* arret : le son s'eteint, quel que soit le mode */
void smp_tick(smp_t *z, const sound_t *s, const mod_t *m);
float smp_next(smp_t *z);                                /* la trame suivante du sample, dans l'ordre de lecture */

static inline float smp_run(smp_t *z, const mod_t *m)
{
    float x, r, a, b, c, l, f;
    if (!z->on) return dek(&z->dk, 0);
    r = ramp_run(&z->rate), l = ramp_run(&z->lev), f = ramp_run(&z->shp);
    if (m->has & 1) { r *= m->mul[0]; if (r > 4) r = 4; }
    if (m->has & 2) l = clampf(l + m->out[M_LEVEL], 0, 1);
    z->fr += r;
    while (z->fr >= 1) {
        z->fr -= 1, z->h[0] = z->h[1], z->h[1] = z->h[2], z->h[2] = z->h[3], z->h[3] = smp_next(z);
        if (!z->on) { dek_hit(&z->dk); return dek(&z->dk, 0); }
    }
    a = .5f * (z->h[2] - z->h[0]), b = .5f * (z->h[3] - z->h[1]), c = z->h[1] - z->h[2], r = z->fr;           /* Hermite */
    x = ((2 * c + a + b) * r - 3 * c - 2 * a - b) * r * r + a * r + z->h[1];
    if (f > .0005f) x = foldf(x, f);
    if (z->ring) { float s = osc_run(&z->o, m, 1, 0), d = clampf(z->o.x * env_run(&z->o.env) * z->o.k.v, 0, 1); x *= 1 - d + d * s; }
    return dek(&z->dk, x * l * env_run(&z->env) * 1.2f);
}