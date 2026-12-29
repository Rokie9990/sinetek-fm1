/* SPDX-License-Identifier: MPL-2.0 */
/* Les samples de l'utilisateur dans la flash de la machine : une fausse flash NOR, avec coupures de courant. */
#include "test.h"
#include "reserve.h"
static uint8_t NOR[RES_SECT][4096]; static int ops, cut;                         /* cut : l'operation pendant laquelle le courant tombe */
static int f_erase(int s)
{
    if (s < 0 || s >= RES_SECT || (cut && ops >= cut)) return -1;
    if (++ops == cut) { memset(NOR[s], 0xFF, 2048); return -1; }
    memset(NOR[s], 0xFF, 4096); return 0;
}
static int f_write(int s, int o, const void *p, int n)
{
    int i;
    if (s < 0 || s >= RES_SECT || o < 0 || o + n > 4096 || (cut && ops >= cut)) return -1;
    ops++; if (ops == cut) n /= 2;
    for (i = 0; i < n; i++) NOR[s][o + i] &= ((const uint8_t *)p)[i];
    return ops == cut ? -1 : 0;
}
static const uint8_t *f_at(int s) { return s < 0 || s >= RES_SECT ? 0 : NOR[s]; }
static const res_flash_t FL = {f_erase, f_write, f_at};

/* le lecteur de la machine, sous d'autres noms */
#define SMP_FLASH 1
#define smp_slot m_slot
#define smp_blocks m_blocks
#define smp_get m_get
#define smp_store m_store
#define smp_bank_read m_bank_read
#define smp_map m_map
#define smp_next m_next
#define smp_hit m_hit
#define smp_off m_off
#define smp_choke m_choke
#define smp_tick m_tick
#define adpcm_next m_adpcm_next
#define ADPCM_STEP M_ADPCM_STEP
#include "../core/sample.c"
#undef smp_slot
#undef smp_blocks
#undef smp_get
#undef smp_bank_read
#undef DATA

static uint8_t G[SMP_BANK], H[SMP_BANK];
static int banque(uint8_t *o, int n, int total, uint32_t h)                      /* n samples, total blocs */
{
    uint8_t *q = o; int i, j, k;
    memcpy(q, "SQB1", 4), q += 4;
    for (i = 0; i < n; i++) {
        int b = i == n - 1 ? total : total / (n - i), fr = b * SMP_BLOCK - (i * 37) % SMP_BLOCK; total -= b;
        *q++ = (uint8_t)((i * 5 + 3) % SMP_N), memset(q, 0, 16), q[0] = (uint8_t)('A' + i % 26), q[1] = 'Z', q += 16;
        for (j = 0; j < 4; j++) *q++ = (uint8_t)(fr >> 8 * j);
        for (j = 0; j < b; j++) { for (k = 0; k < SMP_BB; k++) h = h * 1664525u + 1013904223u, *q++ = (uint8_t)(h >> 11); q[2 - SMP_BB] %= 89; }
    }
    return (int)(q - o);
}
static int envoie(const uint8_t *p, int n, int pas)
{
    int o, k;
    if (res_begin(n)) return -1;
    for (o = 0; o < n; o += k) { k = n - o < pas ? n - o : pas; if (res_write(o, p + o, k)) return -1; }
    return res_commit(n, res_crc(0, p, n));
}
SUITE(reserve_range)
{
    static const uint8_t *map[RES_SECT]; static const int CAS[5][3] = {{1, 1, 1}, {3, 60, 68}, {7, 1381, 512}, {32, RES_BLOCKS, 512}, {1, RES_BLOCKS, 509}};
    int c, i, j, o, s; int16_t a[SMP_BLOCK], b[SMP_BLOCK];
    CHECK(res_crc(0, (const uint8_t *)"123456789", 9) == 0xCBF43926u);           /* la valeur de reference de CRC-32 */
    for (i = 0; i < RES_BLOCKS; i++) {
        int x = i < 1380 ? i / 60 : (i - 1380) / 56;
        s = res_spot(i, &o);
        CHECK(s == (i < 1380 ? 1 + x : 24 + x) && o == (i < 1380 ? i % 60 : (i - 1380) % 56) * SMP_BB && s < RES_SECT && o + SMP_BB <= (s < 24 ? 4096 : 0xF00));
    }
    memset(NOR, 0x5A, sizeof NOR), cut = ops = 0;                                /* une flash pleine de restes */
    CHECK(res_open(&FL) == 0 && res_size() == 0 && res_read(0, H, 1) == -1);
    for (i = 0; i < RES_SECT; i++) map[i] = NOR[i];
    for (c = 0; c < 5; c++) {
        int n = banque(G, CAS[c][0], CAS[c][1], 77u + (uint32_t)c);
        CHECK(envoie(G, n, CAS[c][2]) == 0 && res_size() == n);
        CHECK(res_open(&FL) == CAS[c][0]);                                       /* on rallume */
        memset(H, 0, sizeof H); for (o = 0; o < n; o += s) { s = n - o < 97 ? n - o : 97; CHECK(!res_read(o, H + o, s)); }
        CHECK(!memcmp(G, H, (size_t)n) && res_read(n - 1, H, 2) == -1 && res_read(-1, H, 1) == -1 && !res_read(n, H, 0));
        for (s = 24; s <= 23 + (CAS[c][1] - 1380 + 55) / 56; s++) for (i = 0xF00; i < 0x1000; i++) CHECK(NOR[s][i] == 0xFF);       /* la regle du chargeur */
        /* la machine joue ce que la page joue */
        CHECK(smp_bank_read(G, n)), m_map(res_dir(), CAS[c][0], map);
        CHECK(m_blocks() == smp_blocks());
        for (i = 0; i < SMP_N; i++) {
            const smp_slot_t *x = smp_slot(i), *y = m_slot(i);
            CHECK(x->n == y->n && !strcmp(x->name, y->name));
            for (j = 0; j * SMP_BLOCK < x->n; j++) { smp_get(i, j, a), m_get(i, j, b); if (memcmp(a, b, sizeof a)) { CHECK(0); break; } }
        }
    }
    CHECK(!res_delete() && res_size() == 0 && res_open(&FL) == 0);
}
SUITE(reserve_refus)
{
    int n = banque(G, 4, 90, 5), k; uint32_t h = 9;
    memset(NOR, 0xFF, sizeof NOR), cut = ops = 0, res_open(&FL);
    CHECK(envoie(G, n, 512) == 0);
    CHECK(res_begin(RES_BANK + 1) == -1 && res_begin(10) == -1 && res_size() == n);       /* refuse sans toucher a l'ancienne */
    CHECK(res_begin(n) == 0 && res_write(1, G, 4) == -1 && res_write(0, G, 100) == 0 && res_write(0, G, 100) == -1 && res_commit(n, 0) == -1 && res_open(&FL) == 0);
    CHECK(res_begin(n) == 0 && res_write(0, G, n) == 0 && res_commit(n, 1) == -1 && res_open(&FL) == 0);                   /* mauvais CRC */
    CHECK(res_begin(n - 1) == 0 && res_write(0, G, n - 1) == 0 && res_commit(n - 1, res_crc(0, G, n - 1)) == -1);              /* tronquee */
    CHECK(res_begin(n) == 0 && res_write(0, G, n) == 0);
    NOR[1][100] ^= 1; CHECK(res_commit(n, res_crc(0, G, n)) == -1);              /* la flash n'a pas garde ce qu'on y a mis */
    CHECK(envoie(G, n, 512) == 0);
    NOR[2][30] ^= 4; CHECK(res_open(&FL) == 0);                                 /* un bloc abime depuis */
    { static uint8_t x[SMP_BANK]; int m = banque(x, 1, RES_BLOCKS + 1, 3); CHECK(envoie(x, m, 512) == -1 && res_open(&FL) == 0 && smp_bank_read(x, m)); m = banque(x, 32, SMP_BLOCKS, 3); CHECK(res_begin(m) == -1); }        /* trop pour la machine, pas pour la page */
    /* des octets abimes : ce que la page refuse, la machine le refuse aussi, et l'inverse */
    for (k = 0; k < 4000; k++) {
        int i, m = 1 + (k & 1), ok; memcpy(H, G, (size_t)n);
        for (i = 0; i < m; i++) { h = h * 1664525u + 1013904223u; H[k % 3 ? (h >> 8) % 26 : (h >> 8) % (uint32_t)n] = (uint8_t)(h >> 3); }
        ok = envoie(H, n, 300) == 0;
        CHECK(ok == smp_bank_read(H, n)); CHECK((res_open(&FL) > 0) == ok);
    }
}
SUITE(reserve_coupure)                                   /* le courant tombe a chaque operation, l'une apres l'autre */
{
    int a = banque(G, 3, 130, 1), k, total;
    memset(NOR, 0xFF, sizeof NOR), cut = ops = 0, res_open(&FL);
    CHECK(envoie(G, a, 512) == 0), total = ops;
    for (k = 1; k <= total; k++) {
        int n = banque(H, 5, 130, 2);
        cut = ops = 0, res_open(&FL), CHECK(envoie(G, a, 512) == 0);
        ops = 0, cut = k, CHECK(envoie(H, n, 512) == -1);
        ops = cut = 0;
        CHECK(res_open(&FL) == 0);                                               /* rien plutot qu'une banque melangee */
        CHECK(envoie(H, n, 512) == 0 && res_open(&FL) == 5);                     /* et un nouvel envoi repart */
    }
}
