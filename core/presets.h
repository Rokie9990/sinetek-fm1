/* SPDX-License-Identifier: MPL-2.0 */
/* Les sons d'usine : ce qui differe du son de depart du moteur. */
#pragma once
#include "track.h"
extern const int PRESET_N;
int preset_get(int i, patch_t *out);     /* 0 si i n'existe pas, et out ne change pas */
