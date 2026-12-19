/* The second tile bank (xbank.h). */
#include "xbank.h"
#include <string.h>
#include "mdrt/mdrt.h"
#include "mdrt/vdp.h"
#include "native.h"
#include "vdpstack.h"

static uint8_t tiles[XBANK_TILES * 32];
static int used;                                          /* (tiles 0 .. used - 1 written: what a state carries) */
static uint16_t word_at[0x8000], tile_at[0x8000];         /* (by VRAM word: the word written, the bank tile + 1; 0 none) */
static int ncells;
static uint16_t list[256];                                /* (the word indexes with a cell, for a quick look whether any is shown) */
static int nlist;
static int live(const mdrt_vdp *v)
{
    for (int k = 0; k < nlist; k++) {
        unsigned a = list[k];
        if ((uint16_t)(v->s.vram[a * 2] << 8 | v->s.vram[a * 2 + 1]) == word_at[a]) return 1;
    }
    return nlist == 256;                                  /* (the list full: look in every frame) */
}

void xbank_tiles(int first, const uint8_t *data, int n)
{
    if (first < 0 || n <= 0 || first + n > XBANK_TILES) return;
    memcpy(tiles + 32 * first, data, (size_t)n * 32);
    if (first + n > used) used = first + n;
}

uint16_t xbank_word(uint16_t w)
{
    const mdrt_vdp *v = mdrt_get_vdp(native_m);
    unsigned a = (unsigned)(v->addr & 0xFFFE) >> 1;
    uint16_t put = (uint16_t)(w & 0xF800);                /* (tile 0: the cartridge's VRAM keeps no tile of ours) */
    if (!tile_at[a]) { ncells++; if (nlist < 256) list[nlist++] = (uint16_t)a; }
    word_at[a] = put;
    tile_at[a] = (uint16_t)((w & 0x7FF) + 1);
    return put;
}

int xbank_tile_at(const mdrt_vdp *v, uint32_t addr, uint16_t e)
{
    unsigned a = (addr & 0xFFFE) >> 1;
    if (!tile_at[a]) return -1;
    if (word_at[a] != e || (uint16_t)(v->s.vram[a * 2] << 8 | v->s.vram[a * 2 + 1]) != e) return -1;
    return tile_at[a] - 1;
}

void xbank_copy(uint32_t src, uint32_t dst)
{
    unsigned s = (src & 0xFFFE) >> 1, d = (dst & 0xFFFE) >> 1;
    if (!tile_at[s] || s == d) return;
    if (!tile_at[d]) { ncells++; if (nlist < 256) list[nlist++] = (uint16_t)d; }
    word_at[d] = word_at[s];
    tile_at[d] = tile_at[s];
}

int xbank_cell_pixel(const mdrt_vdp *v, uint32_t addr, uint16_t e, int x, int y)
{
    int t = tile_at[(addr & 0xFFFE) >> 1] ? xbank_tile_at(v, addr, e) : -1;
    if (t >= 0) return xbank_pixel(t, e, x, y);
    if (e & 0x0800) x = 7 - x;
    if (e & 0x1000) y = 7 - y;
    uint8_t b = v->s.vram[(uint32_t)((e & 0x7FF) << 5) + (uint32_t)(y << 2) + (uint32_t)(x >> 1)];
    return (x & 1) ? (b & 0xF) : (b >> 4);
}

int xbank_cell_drawn(const mdrt_vdp *v, uint32_t addr, uint16_t e)
{
    int t = tile_at[(addr & 0xFFFE) >> 1] ? xbank_tile_at(v, addr, e) : -1;
    const uint8_t *p = t >= 0 ? tiles + 32 * t : v->s.vram + ((uint32_t)(e & 0x7FF) << 5);
    for (int k = 0; k < 32; k++) if (p[k]) return 1;
    return 0;
}

int xbank_pixel(int t, uint16_t e, int x, int y)
{
    if (e & 0x0800) x = 7 - x;
    if (e & 0x1000) y = 7 - y;
    uint8_t b = tiles[(uint32_t)(t & 0x7FF) * 32 + (uint32_t)(y << 2) + (uint32_t)(x >> 1)];
    return (x & 1) ? (b & 0xF) : (b >> 4);
}

int xbank_any(void) { return ncells > 0; }

void xbank_fix(const mdrt_vdp *v, uint32_t *pic, int w, int h, int pitch)
{
    if (!ncells || w > 320 || h > 240 || !live(v)) return;
    vdpstack_use(v);
    static uint8_t idx[320 * 240], what[320 * 240];
    for (int y = 0; y < h; y++) {
        const uint8_t *m = vdpstack_xline(y);
        if (!m) continue;
        vdpstack_draw(NULL, idx, what, NULL, y, y + 1);
        for (int x = 0; x < w; x++) {
            int k = what[y * 320 + x] & 7;
            if (!((k == VS_B && (m[x] & 1)) || ((k == VS_A || k == VS_WIN) && (m[x] & 2)))) continue;
            pic[(long)y * pitch + x] = 0xFF000000u | mdrt_vdp_rgb(v->s.cram[idx[y * 320 + x] & 0x3F], MDRT_RGB_GPGX);
        }
    }
}

/* a state's: used, the tiles, the cells (word index, word, tile + 1), little-endian */
size_t xbank_save(uint8_t *out)
{
    size_t n = 4 + (size_t)used * 32 + (size_t)ncells * 6;
    if (!out) return n;
    out[0] = (uint8_t)used; out[1] = (uint8_t)(used >> 8); out[2] = (uint8_t)ncells; out[3] = (uint8_t)(ncells >> 8);
    memcpy(out + 4, tiles, (size_t)used * 32);
    uint8_t *o = out + 4 + (size_t)used * 32;
    for (unsigned a = 0; a < 0x8000; a++) {
        if (!tile_at[a]) continue;
        o[0] = (uint8_t)a; o[1] = (uint8_t)(a >> 8); o[2] = (uint8_t)word_at[a]; o[3] = (uint8_t)(word_at[a] >> 8);
        o[4] = (uint8_t)tile_at[a]; o[5] = (uint8_t)(tile_at[a] >> 8);
        o += 6;
    }
    return n;
}

int xbank_load(const uint8_t *in, size_t size)
{
    memset(tile_at, 0, sizeof tile_at);
    memset(word_at, 0, sizeof word_at);
    ncells = used = nlist = 0;
    if (!size) return 0;
    if (size < 4) return -1;
    int u = in[0] | in[1] << 8, nc = in[2] | in[3] << 8;
    if (u > XBANK_TILES || size != 4 + (size_t)u * 32 + (size_t)nc * 6) return -1;
    memcpy(tiles, in + 4, (size_t)u * 32);
    used = u;
    const uint8_t *i = in + 4 + (size_t)u * 32;
    for (int k = 0; k < nc; k++, i += 6) {
        unsigned a = (unsigned)(i[0] | i[1] << 8) & 0x7FFF;
        if (!tile_at[a]) { ncells++; if (nlist < 256) list[nlist++] = (uint16_t)a; }
        word_at[a] = (uint16_t)(i[2] | i[3] << 8);
        tile_at[a] = (uint16_t)(i[4] | i[5] << 8);
    }
    return 0;
}
