/* SPDX-License-Identifier: MPL-2.0 */
/* Le sequenceur : 12 pistes, 64 pas, verrous par pas, conditions, 16 patterns, mode song. */
#pragma once
#include "presets.h"
#ifdef LAB_WASM
#define EXPORT(n) __attribute__((export_name(#n), visibility("default"))) n
#else
#define EXPORT(n) n
#endif

enum { SEQ_T = 12, SEQ_S = 64, SEQ_P = 16, SEQ_L = 512, SEQ_SONG = 64, SEQ_MAX = 128 };
enum { SF_ON = 1, SF_ACC = 2, SF_SLIDE = 4 };            /* drapeaux d'un pas ; bits 3 a 6 : roulement, 0 a 8 coups */
/* condition : 0 toujours ; 1-99 une chance sur cent ; puis premier tour, FILL et leurs contraires ; puis A:B, B de 2 a 8, et son contraire */
enum { C_FIRST = 100, C_NFIRST, C_FILL, C_NFILL, C_AB = 110, C_NAB = 150, C_ABN = 35 };
enum { LOCK_N = P_N + 6 };                               /* un reglage, ou la quantite d'une connexion (100 = zero) */
enum { SK_FLAGS, SK_NOTE, SK_GATE, SK_COND, SK_ROLL, SK_MICRO };                 /* champs d'un pas */
enum { TK_LEN, TK_SPEED };
enum { PK_LEN, PK_SWING };

typedef struct { uint8_t f; int8_t note; uint8_t gate, cond; int8_t micro; } step_t;                     /* gate : huitiemes de pas ; micro : 48es de pas */
typedef struct { uint8_t t, s, id, v; } lock_t;
typedef struct { step_t s[SEQ_T][SEQ_S]; uint8_t len[SEQ_T], spd[SEQ_T], plen, swing; uint16_t nl; lock_t l[SEQ_L]; } pat_t;
typedef struct { uint8_t pat, rep; uint16_t mute; } line_t;                      /* rep 0 : fin du morceau */

extern const char *const SEQ_TRACKS[SEQ_T];
void EXPORT(seq_init)(uint32_t seed);
/* le projet */
void EXPORT(seq_step_set)(int p, int t, int s, int field, int v);                /* hors limites : ignore */
int EXPORT(seq_step_get)(int p, int t, int s, int field);
int EXPORT(seq_lock)(int p, int t, int s, int id, int v);                        /* v < 0 : enleve ; 0 si la reserve est pleine */
int EXPORT(seq_lock_get)(int p, int t, int s, int id);                           /* -1 : pas de verrou */
int EXPORT(seq_locks)(int p, int t, int s);                                      /* combien ; s < 0 : tout le pattern */
void EXPORT(seq_track_set)(int p, int t, int field, int v);
int EXPORT(seq_track_get)(int p, int t, int field);
void EXPORT(seq_pat_set)(int p, int field, int v);
int EXPORT(seq_pat_get)(int p, int field);
int EXPORT(seq_used)(int p);
void EXPORT(seq_copy)(int from, int to);
void EXPORT(seq_clear)(int p);
void EXPORT(seq_level)(int t, int v);
int EXPORT(seq_level_get)(int t);
void EXPORT(seq_side)(int t, int v);                                             /* sidechain : 0 a 127, combien le kick creuse la piste */
int EXPORT(seq_side_get)(int t);
void EXPORT(seq_cut)(int mask);                                                  /* les pistes que le drop coupe */
int EXPORT(seq_cut_get)(void);
void EXPORT(seq_song_set)(int i, int pat, int rep, int mute);
int EXPORT(seq_song_get)(int i, int field);
void EXPORT(seq_bpm)(int bpm);
int EXPORT(seq_bpm_get)(void);
uint8_t *EXPORT(seq_buffer)(void);
int EXPORT(seq_write)(void);                                                     /* le projet en octets, dans le tampon ; rend la taille */
int EXPORT(seq_read)(int len);                                                   /* 0 si refuse, et rien ne change */
#define SEQ_FULL (6 + SEQ_T * (PATCH_BYTES + 1) + SEQ_P * (30 + 7 * SEQ_T * SEQ_S + 4 * SEQ_L) + 4 * SEQ_SONG + SEQ_T + 2)           /* le plus gros projet possible */
void EXPORT(seq_demo)(void);                                                     /* le morceau de demonstration */
void EXPORT(seq_morceau)(void);                                                  /* le second : NUIT MENTALE, avec la melodie */
/* la lecture */
void EXPORT(seq_play)(int mode, int line);                                       /* 0 arret, 1 pattern, 2 song a partir d'une ligne */
void EXPORT(seq_select)(int p);                                                  /* en lecture : a la fin du pattern en cours */
void EXPORT(seq_mute)(int mask);
void EXPORT(seq_fill)(int on);
int EXPORT(seq_mode)(void);
int EXPORT(seq_now)(int what);                                                   /* 0-11 : pas de la piste ; 12 pattern, 13 ligne, 14 repetition, 15 pattern demande */
float *EXPORT(seq_render)(int n);                                                /* n <= SEQ_MAX : n a gauche, puis n a droite */

/* le projet en blocs, pour la flash de la machine : 0 les sons, les niveaux et le song ; 1 + 2p les pas du pattern p ; 2 + 2p ses longueurs et ses verrous */
enum { SEQ_BLOB = 3840, SEQ_BLOBS = 1 + 2 * SEQ_P };
int seq_blob(int i, uint8_t *out);                                               /* rend la taille */
int seq_unblob(int i, const uint8_t *in, int len);                               /* 0 si refuse, et rien ne change */
/* enregistrer ce qu'on joue, tel quel : la date exacte (pas et micro) et la duree. Une prise remplace la piste, 64 pas au plus : a l'arret elle part a la premiere note ;
   en lecture, sur les pistes de melodie (SEQ_MEL et apres), elle suit la mesure. Sur les autres pistes en lecture, les notes s'ajoutent. */
enum { SEQ_MEL = 8 };
int seq_rec(int t, int note, int acc);                                           /* une touche enfoncee, avant track_on ; rend le pas, -1 si la prise est finie */
void seq_rec_end(int tied);                                                      /* la touche est lachee ; tied : la note suivante la remplace */
int seq_take(int k);                                                             /* 0 : la prochaine note ouvre une prise ; 1 : ferme la prise ; 2 : rien. Rend 0 rien, 1 en cours, 2 finie */
void seq_hand(int t, int on);                                                    /* une touche jouee a la main (avant track_on), ou lachee : elle et le pattern ne se coupent pas */
/* la machine a deux coeurs : seq_two confie fn(arg) au second (0 : il ne prend pas), seq_join l'attend (0 : fait) ; vides, tout se calcule ici */
extern int (*seq_two)(void (*fn)(uint32_t), uint32_t arg);
extern int (*seq_join)(void);
extern int seq_eco;                                                              /* la machine est debordee : 1 la LARGEUR se ferme, 2 la reverb aussi ; 0 : tout revient */
extern uint32_t (*seq_ticks)(void);                                              /* un compteur rapide, le meme pour les deux coeurs : les pistes se partagent selon le temps qu'elles prennent ; vide : selon une table */
track_t *seq_track(int t);
patch_t *seq_kit(int t);
void seq_pat_swap(int p, pat_t *o);                                              /* pour annuler : echange un pattern et sa copie */
const pat_t *seq_pat_at(int p);
void seq_kick(void);                                                             /* une frappe de kick jouee a la main */
int seq_hits(int t);                                                             /* pour les tests : frappes depuis le depart, et la trame de la derniere */
long seq_last(int t);
