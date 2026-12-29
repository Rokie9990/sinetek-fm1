/* SPDX-License-Identifier: MPL-2.0 */
/* SINETEK sur la FM-1 : la moitie de l'application dans le contrat de fm1-base. */
#pragma once
#include <stdint.h>
#include "plat.h"
#define APP_NAME "SINETEK"
#define APP_SPLASH_RGB RGB(255, 90, 46)
#define APP_BLOCK 256u
#define APP_SPLASH
void app_splash(void);
/* le projet : 33 blocs (sons et song, puis deux par pattern) dans 45 secteurs, 0x97000 a 0xC3FFF ; 0xC4000 a 0xDBFFF : les samples (app.c, la reserve) */
#define PROJ_N 33
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_PROJ0, OBJ_NOBJ = OBJ_PROJ0 + PROJ_N };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}
#define APP_STORE_POOL
#define APP_STORE_POOL_BASE 0x97000u
#define APP_STORE_POOL_N 45u
#define APP_STORE_POOL_OLD 45u
#define APP_STORE_POOL_OBJ0 OBJ_PROJ0
#define APP_STORE_POOL_OBJN PROJ_N
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
/* les samples de l'utilisateur : un fichier que la page web envoie par USB (docs/COMPANION.md de fm1-base) */
#define APP_FILES
#define APP_COMPANION_EXTRAS "sinetek=1"
int app_file(uint32_t i, plat_file_info_t *f);
int app_file_read(uint32_t i, uint32_t off, uint8_t *dst, uint32_t n);
int app_file_begin(uint32_t i, uint32_t size);
int app_file_write(uint32_t i, uint32_t off, const uint8_t *src, uint32_t n);
int app_file_commit(uint32_t i, uint32_t size, uint32_t crc);
int app_file_delete(uint32_t i);
int app_file_busy(void);
