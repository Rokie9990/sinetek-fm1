/* SPDX-License-Identifier: MPL-2.0 */
/* Sur l'ordinateur seulement : fabriquer les samples de la banque. */
#pragma once
#include "lab.h"
#define SMP_IN (22050 * 20)
int16_t *EXPORT(smp_in)(void);                           /* le tampon d'import : au plus SMP_IN trames, mono, 22050 Hz */
char *EXPORT(smp_name)(void);                            /* 16 octets : le nom du prochain sample */
int EXPORT(smp_add)(int frames);                         /* l'encode ; rend son numero, -1 plus d'emplacement, -2 banque pleine, -3 refuse */
void EXPORT(smp_del)(int i);
int EXPORT(smp_len)(int i);                              /* en trames, 0 si vide */
const char *EXPORT(smp_title)(int i);
int EXPORT(smp_room)(void);                              /* les trames encore libres ; negatif : trop pour la machine */
uint8_t *EXPORT(smp_buf)(void);                          /* le tampon de la banque */
int EXPORT(smp_save)(void);                              /* la banque dans ce tampon ; rend la taille */
int EXPORT(smp_load)(int len);                           /* 0 si refuse */
float *EXPORT(smp_draw)(int i, int w);                   /* w <= 1024 : les cretes, pour le dessin */
int EXPORT(smp_house)(void);                             /* ajoute le break maison ; rend son numero */