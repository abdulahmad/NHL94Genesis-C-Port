/* RULE_PCSPRITES's host side (mods/pcsprites/pcsprites.c draws): where its data is, and the bus window it serves to the VDP's DMA.
 *
 * The data is the NHL 94 Genesis ROM build's output/pcs folder (its mods/pcsprites, made by the jersey-templates scripts from
 * NHL 95 PC's pictures and the cartridge's sprites: never in this repository). It is looked for, in order:
 *   NHL94_PCS              a folder named in the environment;
 *   <roster set>/pcs       the roster set's own (a league's data is made for its teams: PcsNumTeams must be its team count);
 *   pcs beside the program (for the cartridge's rosters, or any set without its own). */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mdrt/vdp.h>
#include "native.h"
#include "vdpstack.h"
#include "rom.h"
#include "rules.h"
#include "skintone.h"
#include "layers.h"
#include "wide.h"
#include "../pcsprites.h"

static const char *pcs_dir(int k)
{
    static char buf[3][700];
    if (k == 0) {
        const char *env = getenv("NHL94_PCS");
        snprintf(buf[0], sizeof buf[0], "%s", env && *env ? env : "");
        return buf[0];
    }
    if (k == 1) {
        const char *d = rosters_dir();
        if (!d || !*d) buf[1][0] = 0;
        else snprintf(buf[1], sizeof buf[1], "%s/pcs", d);
        return buf[1];
    }
    if (k == 2) {
        char *base = SDL_GetBasePath();
        snprintf(buf[2], sizeof buf[2], "%spcs", base ? base : "");
        if (base) SDL_free(base);
        return buf[2];
    }
    return NULL;
}

/* the first folder is the one a change of roster set changes (the cache's key): the environment's, then the set's */
static const char *pcs_dir_keyed(int k)
{
    static char key[1400];
    if (k == 0) {
        snprintf(key, sizeof key, "%s|%s", pcs_dir(0), pcs_dir(1));
        return key;
    }
    return pcs_dir(k - 1);
}

void pcsprites_start(void)
{
    pcs_dir_hook = pcs_dir_keyed;
    rom_far_hook2 = pcs_far;
}

/* RULE_FACEOFF_PC 2: the close-up's crest in the logo's own colours (pcs_fo_crest: per char of the close-up, the crest pixels the
 * front player's jersey gives them). Each sprite pixel of the picture is traced to its char and the pixel in it (the sprite table
 * entry's size, link order and flips, as the VDP draws it); a crest pixel there is blended over what the cartridge's crest drew.
 * A whole 4:3 picture, over the men (native/layers.c), so under a fade it fades with them */
int pcs_fo_crest_on(void)
{
    uint16_t start;
    return pcs_fo_crest(&start) != NULL;
}
void pcs_fo_crest_present(const mdrt_vdp *v, uint32_t *pic, int w, int h, int pitch)
{
    uint16_t start;
    const uint32_t *map = pcs_fo_crest(&start);
    if (!map || w > 320 || h > 240 || !(v->s.reg[1] & 0x40)) return;
    static uint8_t ent[320 * 240], idx[320 * 240];
    vdpstack_use(v);
    vdpstack_draw(NULL, idx, NULL, ent, 0, h);
    unsigned sat = (unsigned)(mdrt_vdp_reg(v, 5) & (mdrt_vdp_width(v) == 320 ? 0x7E : 0x7F)) << 9;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int e = ent[y * 320 + x];
            if (e == 0xFF || !idx[y * 320 + x]) continue;
            unsigned o = (sat + (unsigned)e * 8) & 0xFFFF;
            int sy = (v->sat[e * 8] << 8 | v->sat[e * 8 + 1]) & 0x3FF, sz = v->sat[e * 8 + 2];
            unsigned tw = (unsigned)v->s.vram[(o + 4) & 0xFFFF] << 8 | v->s.vram[(o + 5) & 0xFFFF];
            int sx = (v->s.vram[(o + 6) & 0xFFFF] << 8 | v->s.vram[(o + 7) & 0xFFFF]) & 0x1FF;
            int cw = ((sz >> 2) & 3) + 1, ch = (sz & 3) + 1, dx = x - (sx - 128), dy = y - (sy - 128);
            if (dx < 0 || dy < 0 || dx >= cw * 8 || dy >= ch * 8) continue;
            if (tw & 0x0800) dx = cw * 8 - 1 - dx;                       /* (h flip) */
            if (tw & 0x1000) dy = ch * 8 - 1 - dy;                       /* (v flip) */
            int t = (int)((tw & 0x7FF) + (unsigned)(dx / 8) * (unsigned)ch + (unsigned)(dy / 8)) - start;
            if (t < 0 || t >= 179) continue;
            uint32_t c = map[t * 64 + (dy & 7) * 8 + (dx & 7)];
            if (!c) continue;
            unsigned a = c >> 24, under = pic[(long)y * pitch + x];
            unsigned r = (((c >> 16) & 255) * a + ((under >> 16) & 255) * (255 - a)) / 255;
            unsigned g = (((c >> 8) & 255) * a + ((under >> 8) & 255) * (255 - a)) / 255;
            unsigned b = ((c & 255) * a + (under & 255) * (255 - a)) / 255;
            pic[(long)y * pitch + x] = 0xFF000000u | r << 16 | g << 8 | b;
        }
}

/* The Game page's Close-up faces (Abdul 2026-12-13): PC, the close-up's takers' faces in NHL 95 PC's shading (pcs_fo_face: per char
 * of the close-up, its face pixels, their shade and whose); cartridge, the cartridge's two shades (the picture without this layer).
 * Each shade through the taker's skin tone (the Skin tones row, skintone.c): his tone's NHL 95 PC colours, or with none the PC's own
 * pinks. Traced and drawn as the full-colour crest, after it and after the skin tones (native/layers.c) */
static SDL_atomic_t fo_face_row;
void pcs_fo_face_set(int on) { SDL_AtomicSet(&fo_face_row, on != 0); }
int pcs_fo_face_on(void)
{
    uint16_t start;
    return SDL_AtomicGet(&fo_face_row) && pcs_fo_face(&start) != NULL;
}
/* shade k (0 light, 1 cheek, 2 neck, 3 jaw, 4 eye) in tone t (0 none) */
static uint32_t fo_face_rgb(int t, int k)
{
    static const uint32_t own[5] = { 0xE3A2A2, 0xE38282, 0xC36161, 0xA26161, 0xA24141 };   /* (NHL 95 PC's men: 85h, 86h, 88h, 87h, 8Ch) */
    static const int v[4] = { 0x85, 0x86, 0x49, 0x87 };
    uint32_t c;
    if (!t || !skintone_pc(t, v[k < 4 ? k : 3], &c)) return 0xFF000000u | own[k];
    if (k < 4) return c;
    return 0xFF000000u | (((c >> 16) & 255) * 6 / 10) << 16 | (((c >> 8) & 255) * 6 / 10) << 8 | (c & 255) * 6 / 10;   /* (the eye: the shade, darker) */
}
/* the screen's pixel (x, y), sprite table entry e of the face-off close-up: 1 a face pixel of its taker (pcs_fo_face's map), 0 not
 * (his stick, his gloves: the cartridge draws the close-up's sticks in the faces' two colours), -1 no map (the skin tones layer
 * then takes colours 6 and 7 as it does on the rink). Skin tones (skintone.c) keep the sticks' colour by it, Abdul 2026-12-18 */
int pcs_fo_face_at(const mdrt_vdp *v, int e, int x, int y)
{
    uint16_t start;
    const uint8_t *map = pcs_fo_face(&start);
    if (!map || e < 0 || e >= 80) return -1;
    unsigned sat = (unsigned)(mdrt_vdp_reg(v, 5) & (mdrt_vdp_width(v) == 320 ? 0x7E : 0x7F)) << 9;
    unsigned o = (sat + (unsigned)e * 8) & 0xFFFF;
    int sy = (v->sat[e * 8] << 8 | v->sat[e * 8 + 1]) & 0x3FF, sz = v->sat[e * 8 + 2];
    unsigned tw = (unsigned)v->s.vram[(o + 4) & 0xFFFF] << 8 | v->s.vram[(o + 5) & 0xFFFF];
    int sx = (v->s.vram[(o + 6) & 0xFFFF] << 8 | v->s.vram[(o + 7) & 0xFFFF]) & 0x1FF;
    int cw = ((sz >> 2) & 3) + 1, ch = (sz & 3) + 1, dx = x - (sx - 128), dy = y - (sy - 128);
    if (dx < 0 || dy < 0 || dx >= cw * 8 || dy >= ch * 8) return 0;
    if (tw & 0x0800) dx = cw * 8 - 1 - dx;
    if (tw & 0x1000) dy = ch * 8 - 1 - dy;
    int t = (int)((tw & 0x7FF) + (unsigned)(dx / 8) * (unsigned)ch + (unsigned)(dy / 8)) - start;
    if (t < 0 || t >= 179) return 0;
    unsigned f = map[t * 64 + (dy & 7) * 8 + (dx & 7)];
    return f && (f & 15) <= 5;
}
void pcs_fo_face_present(const mdrt_vdp *v, uint32_t *pic, int w, int h, int pitch)
{
    uint16_t start;
    const uint8_t *map = pcs_fo_face(&start);
    if (!map || !SDL_AtomicGet(&fo_face_row) || w > 320 || h > 240 || !(v->s.reg[1] & 0x40)) return;
    uint32_t col[2][5];
    for (int s = 0; s < 2; s++) {
        int t = skintone_fo_tone(s);
        for (int k = 0; k < 5; k++) col[s][k] = pclayers_faded(fo_face_rgb(t, k));
    }
    static uint8_t ent[320 * 240], idx[320 * 240], wh[320 * 240];
    vdpstack_use(v);
    vdpstack_draw(NULL, idx, wh, ent, 0, h);
    unsigned sat = (unsigned)(mdrt_vdp_reg(v, 5) & (mdrt_vdp_width(v) == 320 ? 0x7E : 0x7F)) << 9;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int e = ent[y * 320 + x];
            if (e == 0xFF || !idx[y * 320 + x] || (wh[y * 320 + x] & 7) != VS_S) continue;
            unsigned o = (sat + (unsigned)e * 8) & 0xFFFF;
            int sy = (v->sat[e * 8] << 8 | v->sat[e * 8 + 1]) & 0x3FF, sz = v->sat[e * 8 + 2];
            unsigned tw = (unsigned)v->s.vram[(o + 4) & 0xFFFF] << 8 | v->s.vram[(o + 5) & 0xFFFF];
            int sx = (v->s.vram[(o + 6) & 0xFFFF] << 8 | v->s.vram[(o + 7) & 0xFFFF]) & 0x1FF;
            int cw = ((sz >> 2) & 3) + 1, ch = (sz & 3) + 1, dx = x - (sx - 128), dy = y - (sy - 128);
            if (dx < 0 || dy < 0 || dx >= cw * 8 || dy >= ch * 8) continue;
            if (tw & 0x0800) dx = cw * 8 - 1 - dx;                       /* (h flip) */
            if (tw & 0x1000) dy = ch * 8 - 1 - dy;                       /* (v flip) */
            int t = (int)((tw & 0x7FF) + (unsigned)(dx / 8) * (unsigned)ch + (unsigned)(dy / 8)) - start;
            if (t < 0 || t >= 179) continue;
            unsigned f = map[t * 64 + (dy & 7) * 8 + (dx & 7)];
            if (!f || (f & 15) > 5) continue;
            pic[(long)y * pitch + x] = col[f >> 4 & 1][(f & 15) - 1];
        }
}

/* sprite table entry e's pixel at the screen's (x, y) -> its place in the close-up's chars (char from start x 64 + row x 8 +
 * column, as the VDP draws it: the entry's size, link order and flips), -1 not one of the 179 */
static int fo_char_px(const mdrt_vdp *v, unsigned sat, int e, int x, int y, uint16_t start)
{
    unsigned o = (sat + (unsigned)e * 8) & 0xFFFF;
    int sy = (v->sat[e * 8] << 8 | v->sat[e * 8 + 1]) & 0x3FF, sz = v->sat[e * 8 + 2];
    unsigned tw = (unsigned)v->s.vram[(o + 4) & 0xFFFF] << 8 | v->s.vram[(o + 5) & 0xFFFF];
    int sx = (v->s.vram[(o + 6) & 0xFFFF] << 8 | v->s.vram[(o + 7) & 0xFFFF]) & 0x1FF;
    int cw = ((sz >> 2) & 3) + 1, ch = (sz & 3) + 1, dx = x - (sx - 128), dy = y - (sy - 128);
    if (dx < 0 || dy < 0 || dx >= cw * 8 || dy >= ch * 8) return -1;
    if (tw & 0x0800) dx = cw * 8 - 1 - dx;                       /* (h flip) */
    if (tw & 0x1000) dy = ch * 8 - 1 - dy;                       /* (v flip) */
    int t = (int)((tw & 0x7FF) + (unsigned)(dx / 8) * (unsigned)ch + (unsigned)(dy / 8)) - start;
    return t < 0 || t >= 179 ? -1 : t * 64 + (dy & 7) * 8 + (dx & 7);
}

/* RULE_FACEOFF_PC 2: the close-up's takers in Abdul's whole face-off map, in full colour (pcs_fo_full: each jersey pixel's NHL 95 PC
 * colour number and whose), each in his jersey's own NHL 95 PC colours, where the cartridge's tiles have the template's slot for it.
 * Traced as the crest (each sprite pixel to its char), first of the close-up's layers: the skin tones, the crest and the faces go
 * over it. Under a fade, faded as the cartridge's colours (pclayers_faded) */
int pcs_fo_full_on(void)
{
    uint16_t start;
    return pcs_fo_full(&start) != NULL;
}
void pcs_fo_full_present(const mdrt_vdp *v, uint32_t *pic, int w, int h, int pitch)
{
    uint16_t start;
    const uint8_t *map = pcs_fo_full(&start);
    if (!map || w > 320 || h > 240 || !(v->s.reg[1] & 0x40)) return;
    uint32_t col[2][48];
    for (int s = 0; s < 2; s++)
        for (int k = 0; k < 48; k++) {
            uint32_t c = pcs_fo_colour(s, 0x90 + k);
            col[s][k] = c ? pclayers_faded(c) : 0;
        }
    static uint8_t ent[320 * 240], idx[320 * 240], wh[320 * 240];
    vdpstack_use(v);
    vdpstack_draw(NULL, idx, wh, ent, 0, h);
    unsigned sat = (unsigned)(mdrt_vdp_reg(v, 5) & (mdrt_vdp_width(v) == 320 ? 0x7E : 0x7F)) << 9;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int e = ent[y * 320 + x];
            if (e == 0xFF || !idx[y * 320 + x] || (wh[y * 320 + x] & 7) != VS_S) continue;
            int p = fo_char_px(v, sat, e, x, y, start);
            if (p < 0 || !map[p]) continue;
            uint32_t c = col[map[p] >> 6 & 1][map[p] & 63];
            if (c) pic[(long)y * pitch + x] = c;
        }
}

/* ---- the jerseys in full colour (the Game page's Colours: full colour; mods/pcsprites/pcsprites.c pcs_full_chars) ----
 * Each sprite pixel is traced to its char as the VDP draws it (the entry's size, flips, link order: vdpstack), the char checked to
 * still hold the bytes addframe2 sent there, and its pixel's place in the frame's NHL 95 PC picture read: a jersey colour ($90-$BF)
 * gets the jersey's own NHL 95 PC colour, faded as the cartridge's colours are (pclayers_faded). The rest stays as drawn. */
static SDL_atomic_t full_row;
void pcs_full_set(int on) { SDL_AtomicSet(&full_row, on != 0); }
int pcs_full_on(void) { return SDL_AtomicGet(&full_row) && RULE(RULE_PCSPRITES) && pcs_full_chars() != NULL; }

/* this picture's chars: 1 when video RAM still holds what addframe2 sent (checked once a picture) */
static uint8_t full_ok[2048];
static void full_check(const mdrt_vdp *v, const struct pcs_fchar *fc)
{
    for (int c = 0; c < 2048; c++)
        full_ok[c] = fc[c].hash && fc[c].hash == pcs_tile_hash(v->s.vram + (unsigned)c * 32);
}
/* sprite table entry e at the screen's (x, y) (sides: x may be outside the screen): its colour (0 none of ours), *drawn the entry's
 * pixel there (0 clear) */
static uint32_t full_px(const mdrt_vdp *v, unsigned sat, int e, int x, int y, const struct pcs_fchar *fc, int *drawn)
{
    unsigned o = (sat + (unsigned)e * 8) & 0xFFFF;
    int sy = (v->sat[e * 8] << 8 | v->sat[e * 8 + 1]) & 0x3FF, sz = v->sat[e * 8 + 2];
    unsigned tw = (unsigned)v->s.vram[(o + 4) & 0xFFFF] << 8 | v->s.vram[(o + 5) & 0xFFFF];
    int sx = (v->s.vram[(o + 6) & 0xFFFF] << 8 | v->s.vram[(o + 7) & 0xFFFF]) & 0x1FF;
    int cw = ((sz >> 2) & 3) + 1, ch = (sz & 3) + 1, dx = x - (sx - 128), dy = y - (sy - 128);
    *drawn = 0;
    if (dx < 0 || dy < 0 || dx >= cw * 8 || dy >= ch * 8) return 0;
    if (tw & 0x0800) dx = cw * 8 - 1 - dx;
    if (tw & 0x1000) dy = ch * 8 - 1 - dy;
    unsigned c = ((tw & 0x7FF) + (unsigned)(dx / 8) * (unsigned)ch + (unsigned)(dy / 8)) & 0x7FF;
    uint8_t b = v->s.vram[c * 32 + (dy & 7) * 4 + (dx & 7) / 2];
    *drawn = (dx & 1 ? b & 15 : b >> 4) != 0;
    if (!*drawn || !full_ok[c] || ((tw >> 13) & 3) < 2) return 0;   /* (a team's line only: 2 home, 3 visitors) */
    const struct pcs_fchar *f = &fc[c];
    int pv = f->pc[(dy & 7) * 8 + (dx & 7)];
    if (pv < 0x90 || pv > 0xBF) return 0;
    uint32_t col = pcs_side_colour(f->side, pv);
    return col ? pclayers_faded(col) : 0;
}
/* plane B's pixel at the screen's (x, y) (x may be outside the screen: the 16:9 sides): its colour (0 none of ours). The seated
 * bench men are plane B's chars (pcs_bench_*): the plane's map word there, its char and flips, by plane B's scroll */
static uint32_t full_plane_px(const mdrt_vdp *v, int x, int y, const struct pcs_fchar *fc)
{
    uint32_t ht = (uint32_t)(v->s.reg[13] & 0x3F) << 10;
    int mode = v->s.reg[11] & 3, l = mode == 3 ? y : mode == 2 ? (y & ~7) : 0;
    uint32_t o = (ht + (uint32_t)l * 4 + 2) & 0xFFFF;
    int hs = (v->s.vram[o] << 8 | v->s.vram[(o + 1) & 0xFFFF]) & 0x3FF, vs = v->s.vsram[1] & 0x3FF;
    static const int cells[4] = { 32, 64, 64, 128 };
    int pw = cells[v->s.reg[16] & 3], ph = cells[(v->s.reg[16] >> 4) & 3];
    int px = (x - hs) & (pw * 8 - 1), py = (y + vs) & (ph * 8 - 1);
    uint32_t a = (((uint32_t)(v->s.reg[4] & 7) << 13) + (uint32_t)((py >> 3) * pw + (px >> 3)) * 2) & 0xFFFF;
    unsigned e = (unsigned)v->s.vram[a] << 8 | v->s.vram[(a + 1) & 0xFFFF], c = e & 0x7FF;
    if (!full_ok[c] || ((e >> 13) & 3) < 2) return 0;
    int dx = e & 0x0800 ? 7 - (px & 7) : px & 7, dy = e & 0x1000 ? 7 - (py & 7) : py & 7;
    int pv = fc[c].pc[dy * 8 + dx];
    if (pv < 0x90 || pv > 0xBF) return 0;
    uint32_t col = pcs_side_colour(fc[c].side, pv);
    return col ? pclayers_faded(col) : 0;
}

void pcs_full_present(const mdrt_vdp *v, uint32_t *pic, int w, int h, int pitch)
{
    const struct pcs_fchar *fc = pcs_full_chars();
    if (pclayers_vdp()) v = pclayers_vdp();               /* (without the cartridge's men an extension's own pictures replace) */
    if (!fc || !SDL_AtomicGet(&full_row) || w > 320 || h > 240 || !(v->s.reg[1] & 0x40)) return;
    full_check(v, fc);
    static uint8_t ent[320 * 240], idx[320 * 240], wh[320 * 240];
    vdpstack_use(v);
    vdpstack_draw(NULL, idx, wh, ent, 0, h);
    unsigned sat = (unsigned)(mdrt_vdp_reg(v, 5) & (mdrt_vdp_width(v) == 320 ? 0x7E : 0x7F)) << 9;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int e = ent[y * 320 + x], drawn, k = wh[y * 320 + x] & 7;
            if (!idx[y * 320 + x]) continue;
            uint32_t c = k == VS_S && e != 0xFF ? full_px(v, sat, e, x, y, fc, &drawn) : k == VS_B && !(v->s.reg[11] & 4) ? full_plane_px(v, x, y, fc) : 0;
            if (c) pic[(long)y * pitch + x] = c;
        }
}
/* the instant replay's 16:9 sides (wide_frame, out M + w + M wide): the same past the screen's edges. The sides' sprites are the
 * VDP's sprite line (wide.c): the first entry in link order with a pixel there is the one shown */
void pcs_full_sides(const mdrt_vdp *vdp, uint32_t *out, int opitch, int M, int w, int h)
{
    const struct pcs_fchar *fc = pcs_full_chars();
    if (!fc || !SDL_AtomicGet(&full_row) || M <= 0 || M > 64 || !(vdp->s.reg[1] & 0x40) || pclayers_fade_now.black) return;
    const mdrt_vdp *v = pclayers_sides_vdp();
    if (!v) v = pclayers_vdp();                           /* (as wide_frame draws them: without the men an extension replaced) */
    if (!v) v = vdp;
    full_check(v, fc);
    unsigned sat = (unsigned)(mdrt_vdp_reg(v, 5) & (mdrt_vdp_width(v) == 320 ? 0x7E : 0x7F)) << 9;
    int order[80], n = 0, e = 0;
    do {                                                  /* (the link order) */
        order[n++] = e;
        e = v->sat[e * 8 + 3] & 0x7F;
    } while (e && e < 80 && n < 80);
    static uint8_t ia[WIDE_MAX_W], ib[WIDE_MAX_W], pb[WIDE_MAX_W];
    for (int y = 0; y < h; y++) {
        wide_line(v, y, M, WIDE_S, ia);
        wide_line(v, y, M, WIDE_ALL, ib);
        wide_line(v, y, M, WIDE_B, pb);
        uint32_t *o = out + (long)y * opitch;
        for (int kk = 0; kk < 2 * M; kk++) {
            int x = kk < M ? kk : w + kk;                  /* (out's column; the screen's is x - M) */
            if (!ia[x] && ib[x] && ib[x] == pb[x] && !(v->s.reg[11] & 4) && o[x] == pclayers_rgb(vdp, ib[x])) {   /* (plane B showing: the seated bench men) */
                uint32_t c = full_plane_px(v, x - M, y, fc);
                if (c) o[x] = c;
                continue;
            }
            if (!ia[x] || o[x] != pclayers_rgb(vdp, ia[x])) continue;   /* (no sprite, or something in front of it) */
            for (int k = 0; k < n; k++) {
                int drawn;
                uint32_t c = full_px(v, sat, order[k], x - M, y, fc, &drawn);
                if (!drawn) continue;
                if (c) o[x] = c;
                break;
            }
        }
    }
}
