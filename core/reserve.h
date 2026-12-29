/* SPDX-License-Identifier: MPL-2.0 */
/* La reserve : la banque de samples de l'utilisateur, rangee dans la flash de la machine.
 * Elle arrive en morceaux, dans le format de la page (SQB1). Secteur 0 : le sommaire, ecrit en dernier ; sans lui la reserve
 * n'existe pas, donc une coupure ne laisse jamais une banque a moitie ecrite. Ensuite les blocs, a la suite :
 * 60 par secteur, puis 56 dans les secteurs dont les octets 0xF00 a 0xF07 doivent rester vierges.
 * La page peut tenir un peu plus (SMP_BLOCKS) : une ancienne banque s'y ouvre encore, mais ne part vers la machine que si elle tient. */
#pragma once
#include <stdint.h>
#include "sample.h"
enum { RES_A = 23, RES_B = 24, RES_SECT = 1 + RES_A + RES_B, RES_BLOCKS = RES_A * 60 + RES_B * 56, RES_HEAD = 20, RES_DIR = RES_HEAD + SMP_N * 21, RES_BANK = 4 + SMP_N * 21 + RES_BLOCKS * SMP_BB };
typedef struct {                         /* la flash : des secteurs de 4096 octets ; 0 = fait */
    int (*erase)(int sector);
    int (*write)(int sector, int off, const void *src, int n);
    const uint8_t *(*at)(int sector);
} res_flash_t;
static inline int res_spot(int b, int *off)              /* le bloc b : son secteur, et sa place dedans */
{
    int k;
    if (b < RES_A * 60) { k = b * 1093 >> 16, *off = (b - k * 60) * SMP_BB; return 1 + k; }
    b -= RES_A * 60, k = b * 1171 >> 16, *off = (b - k * 56) * SMP_BB;
    return 1 + RES_A + k;
}
uint32_t res_crc(uint32_t c, const uint8_t *p, int n);   /* CRC-32 de zlib, a la suite de c */
int res_open(const res_flash_t *f);                      /* rend le nombre de samples ; 0 : pas de reserve, ou abimee */
const uint8_t *res_dir(void);                            /* le sommaire : 21 octets par sample, comme dans SQB1 */
int res_size(void);                                      /* octets de la banque SQB1 ; 0 sans reserve */
int res_read(int off, uint8_t *dst, int n);              /* 0 = lu */
int res_begin(int size);                                 /* l'ancienne reserve disparait ici */
int res_write(int off, const uint8_t *src, int n);       /* dans l'ordre */
int res_commit(int size, uint32_t crc);                  /* relit tout avant d'ecrire le sommaire */
int res_delete(void);
