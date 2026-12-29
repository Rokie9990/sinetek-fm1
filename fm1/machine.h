/* SPDX-License-Identifier: MPL-2.0 */
/* Ce que le moteur change sur la machine : inclus en tete de chaque unite de core/. */
#pragma once
#define SMP_FLASH 1                      /* les samples sont lus sur place, dans la flash */
#define SEQ_BUF SEQ_FULL                 /* le projet que la page envoie, entier avant d'etre lu ; la flash, elle, le range par blocs */
#ifndef PLAT_HOST
#define BIG __attribute__((section(".pool")))
#endif
