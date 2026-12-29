/* SPDX-License-Identifier: MPL-2.0 */
/* Le labo : un son, un kick de reference, des rythmes. Les fonctions que la page appelle. */
#pragma once
#include "seq.h"
#define LAB_MAX 128
void EXPORT(lab_init)(uint32_t seed);
void EXPORT(lab_sel)(int t);                             /* ce que reglent les fonctions ci-dessous : -1 le son du labo, 0 a 11 une piste du sequenceur */
void EXPORT(lab_mode)(int seq);                          /* ce que rend lab_render : 0 le labo, 1 le sequenceur */
int EXPORT(lab_preset_count)(void);
const char *EXPORT(lab_preset_name)(int i);
int EXPORT(lab_preset_family)(int i);
void EXPORT(lab_load)(int preset);
void EXPORT(lab_random)(uint32_t seed);
void EXPORT(lab_sample)(int slot);                       /* un son neuf qui joue ce sample */
void EXPORT(lab_set)(int id, int v);
int EXPORT(lab_get)(int id);
float EXPORT(lab_real)(int id);                          /* la valeur reelle, pour l'affichage */
float EXPORT(lab_value)(int id, int v);                   /* ce que vaudrait le reglage avec v : pour les verrous */
void EXPORT(lab_conn)(int i, int src, int dst, int amt);
int EXPORT(lab_conn_get)(int i, int field);              /* 0 source, 1 destination, 2 quantite */
int EXPORT(lab_engine)(void);
int EXPORT(lab_family)(void);
void EXPORT(lab_note)(int note, int vel);                /* vel 0..127 ; jouee sur une note tenue, elle glisse */
void EXPORT(lab_off)(void);
void EXPORT(lab_play)(int on, int bpm, int refkick, int pattern);
/* pattern : 0 a 3, les rythmes ; 4, la melodie */
void EXPORT(lab_mel)(int i, int note, int flags);        /* pas i de la melodie ; note : demi-tons au-dessus du sol grave ; 1 joue, 2 accent, 4 glisse depuis le pas d'avant */
int EXPORT(lab_step)(void);                              /* le pas en cours, -1 a l'arret */
float *EXPORT(lab_render)(int n);                        /* n <= LAB_MAX : n valeurs a gauche, puis n a droite */
uint8_t *EXPORT(lab_patch)(void);                        /* ecrit le son en cours dans le tampon partage */
uint8_t *EXPORT(lab_buffer)(void);                       /* le tampon, sans y toucher */
int EXPORT(lab_patch_load)(int len);                     /* lit le tampon ; 0 si refuse */
const char *EXPORT(lab_params_json)(void);
float lab_kick(void);                                    /* le suiveur du kick, pour les tests */
