/* SPDX-License-Identifier: MPL-2.0 */
/* Les voix de FTEK-1, a part : ses noms sont aussi les notres. */
#include "../tests/ref/voices.h"
static const synp_t SY = {.name = "REF", .wave = 0, .uni = 3, .nch = 1, .det = 14, .pw = .5f, .sub = .3f, .cut = 900, .res = .5f, .env = 2, .fdec = 200, .att = 1, .dec = 300, .sus = .7f, .rel = 60, .drive = .4f, .hp = 30, .lfo = 4, .lfoc = .5f, .lvl = .8f};
static const kickp_t KI = {"REF", 0, 40, 18, 6, 80, 50, 340, 200, .50f, 4.0f, 240, 1.0f, 1.8f, .12f, 7000, .30f, .76f};
float ref_syn(int n) { static syn_t s; float a = 0; int i; syn_on(&s, &SY, 43, 0, 0); for (i = 0; i < n; i++) a += syn_run(&s); return a; }
float ref_kick(int n) { static kick_t k; float a = 0; int i; for (i = 0; i < n; i++) { if (!(i % 8000)) kick_hit(&k, &KI, 31, 1); a += kick_run(&k); } return a; }
