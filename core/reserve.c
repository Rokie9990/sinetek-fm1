/* SPDX-License-Identifier: MPL-2.0 */
#include "reserve.h"
_Static_assert((int)RES_BLOCKS <= (int)SMP_BLOCKS, "le lecteur doit pouvoir tenir toute la reserve");
static const res_flash_t *F;
static uint8_t dir[RES_DIR + 4] __attribute__((aligned(4)));        /* le sommaire : tete, samples, CRC du sommaire */
static int count;                                        /* samples de la reserve en service ; 0 : aucune */
static struct { int on, size, pos, hn, bn, left, used, n, top; uint32_t seen; uint8_t h[21], b[SMP_BB] __attribute__((aligned(4))); } W;

uint32_t res_crc(uint32_t c, const uint8_t *p, int n)
{
    static const uint32_t T[16] = {0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    for (c = ~c; n > 0; n--) c ^= *p++, c = c >> 4 ^ T[c & 15u], c = c >> 4 ^ T[c & 15u];
    return ~c;
}
static uint32_t rd(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static int blocks(const uint8_t *h)                      /* 0 : un entete impossible */
{
    uint32_t n = rd(h + 17);
    return h[0] >= SMP_N || n < 1 || n > SMP_BLOCKS * SMP_BLOCK ? 0 : (int)(n + SMP_BLOCK - 1) / SMP_BLOCK;
}
static int fetch(int n, int size, int off, uint8_t *dst, int len)          /* la banque SQB1, refaite depuis le sommaire et les blocs */
{
    int i, at = 4, b0 = 0;
    if (off < 0 || len < 0 || off > size || len > size - off) return -1;
    for (; len && off < 4; len--) *dst++ = (uint8_t)"SQB1"[off++];
    for (i = 0; i < n && len; i++) {
        const uint8_t *h = dir + RES_HEAD + 21 * i; int b = blocks(h), end = at + 21 + b * SMP_BB;
        while (len && off < end) {
            int k = off - at, m, o;
            if (k < 21) { *dst++ = h[k], off++, len--; continue; }
            k -= 21, m = SMP_BB - k % SMP_BB; if (m > len) m = len;
            { const uint8_t *s = F->at(res_spot(b0 + k / SMP_BB, &o)); if (!s) return -1; s += o + k % SMP_BB, off += m, len -= m; while (m--) *dst++ = *s++; }
        }
        at = end, b0 += b;
    }
    return len ? -1 : 0;
}
static int whole(int n, int size, uint32_t crc)          /* tout relire */
{
    uint8_t t[256]; uint32_t c = 0; int off, k;
    for (off = 0; off < size; off += k) { k = size - off > 256 ? 256 : size - off; if (fetch(n, size, off, t, k)) return 0; c = res_crc(c, t, k); }
    return c == crc;
}
int res_open(const res_flash_t *f)
{
    const uint8_t *s; int i, n, size = 4, used = 0; uint32_t seen = 0;
    F = f, count = 0, W.on = 0;
    if (!(s = F->at(0))) return 0;
    for (i = 0; i < RES_DIR + 4; i++) dir[i] = s[i];
    if (dir[0] != 'S' || dir[1] != 'Q' || dir[2] != 'R' || dir[3] != '1' || rd(dir + RES_DIR) != res_crc(0, dir, RES_DIR)) return 0;
    n = (int)rd(dir + 4); if (n < 1 || n > SMP_N) return 0;
    for (i = 0; i < n; i++) {
        const uint8_t *h = dir + RES_HEAD + 21 * i; int b = blocks(h);
        if (!b || seen >> h[0] & 1) return 0;
        seen |= 1u << h[0], used += b, size += 21 + b * SMP_BB;
    }
    if (used > RES_BLOCKS || (int)rd(dir + 8) != size || !whole(n, size, rd(dir + 12))) return 0;
    return count = n;
}
const uint8_t *res_dir(void) { return dir + RES_HEAD; }
int res_size(void) { return count ? (int)rd(dir + 8) : 0; }
int res_read(int off, uint8_t *dst, int n) { return count ? fetch(count, res_size(), off, dst, n) : -1; }
int res_delete(void) { count = 0, W.on = 0; return F->erase(0) ? -1 : 0; }
int res_begin(int size)
{
    int i;
    if (size < 4 + 21 + SMP_BB || size > RES_BANK) return -1;            /* refuse avant de toucher a l'ancienne */
    if (res_delete()) return -1;
    for (i = 0; i < RES_DIR + 4; i++) dir[i] = 0xFF;
    W.size = size, W.pos = W.hn = W.bn = W.left = W.used = W.n = W.top = 0, W.seen = 0, W.on = 1;
    return 0;
}
static int header(void)
{
    int i, b = blocks(W.h);
    if (!b || W.seen >> W.h[0] & 1 || W.used + b > RES_BLOCKS || W.n >= SMP_N) return -1;
    for (i = 0; i < 21; i++) dir[RES_HEAD + 21 * W.n + i] = W.h[i];
    W.seen |= 1u << W.h[0], W.n++, W.left = b, W.hn = 0;
    return 0;
}
static int block(void)
{
    int o, s = res_spot(W.used, &o);
    if (W.b[2] > 88) return -1;
    if (s > W.top) { if (F->erase(s)) return -1; W.top = s; }            /* les secteurs s'effacent quand les blocs y arrivent */
    if (F->write(s, o, W.b, SMP_BB)) return -1;
    W.used++, W.left--, W.bn = 0;
    return 0;
}
int res_write(int off, const uint8_t *src, int n)
{
    if (!W.on || off != W.pos || n < 0 || n > W.size - W.pos) return -1;
    for (; n; n--, src++, W.pos++) {
        int bad = 0;
        if (W.pos < 4) bad = *src != (uint8_t)"SQB1"[W.pos];
        else if (!W.left) { W.h[W.hn++] = *src; if (W.hn == 21) bad = header(); }
        else { W.b[W.bn++] = *src; if (W.bn == SMP_BB) bad = block(); }
        if (bad) { W.on = 0; return -1; }
    }
    return 0;
}
int res_commit(int size, uint32_t crc)
{
    const uint8_t *s; int i;
    if (!W.on || W.pos != W.size || size != W.size || W.left || W.hn || !W.n) return -1;
    W.on = 0;
    if (!whole(W.n, size, crc)) return -1;
    dir[0] = 'S', dir[1] = 'Q', dir[2] = 'R', dir[3] = '1', wr(dir + 4, (uint32_t)W.n), wr(dir + 8, (uint32_t)size), wr(dir + 12, crc), wr(dir + RES_DIR, res_crc(0, dir, RES_DIR));
    if (F->write(0, 0, dir, RES_DIR + 4) || !(s = F->at(0))) return -1;
    for (i = 0; i < RES_DIR + 4; i++) if (s[i] != dir[i]) return -1;
    count = W.n;
    return 0;
}
