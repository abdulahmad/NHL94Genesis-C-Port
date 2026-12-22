/* Square pixels (square.h): the rink's screens drawn 240 tall from a copy of the VDP. */
#include "square.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "frame.h"
#include "ext.h"
#include "wide.h"
#include "compose.h"
#include "view.h"
#include "xbank.h"
#include "game.h"
#include "rom.h"
#include "rosters.h"

#define T SQUARE_TOP
#define SPLIT 14                /* plane A's rows from here down are the bottom overlays (the clock and score boxes...): 16 lower */

int square_on(void) { return ext_square() != 0; }

int square_frame(const mdrt_vdp *v)
{
    return square_on() && mdrt_vdp_height(v) == 224 && (v->s.reg[1] & 0x40) && (frame_rink(FRAME_RINK_COLOURS) || frame_sideview());
}

int square_width(int wide) { return wide ? SQUARE_169 : SQUARE_43; }

static uint16_t rd(const mdrt_vdp *v, uint32_t a) { a &= 0xFFFE; return (uint16_t)(v->s.vram[a] << 8 | v->s.vram[a + 1]); }
static void wr(mdrt_vdp *v, uint32_t a, uint16_t x) { a &= 0xFFFE; v->s.vram[a] = (uint8_t)(x >> 8); v->s.vram[a + 1] = (uint8_t)x; }

/* ---- the overlays (plane A and the window): each one (a run of drawn cells, joined side by side or one above the other) keeps its
 * gap to its own edge: one whose middle is in the top half stays, one in the bottom half goes 16 lower ---- */
#define ROWS 28
#define COLS 40
static struct { int8_t lab[ROWS][COLS]; int pa[ROWS][COLS]; uint8_t win[ROWS][COLS]; int y0[64], y1[64], x0[64], x1[64], dy[64], dx[64], n; uint16_t blank; } O;

static int drawn_tile(const mdrt_vdp *v, uint32_t a) { return xbank_cell_drawn(v, a, rd(v, a)); }   /* (a second-bank tile too: xbank.h) */

static int o_width;                                       /* (the scanned VDP's width) */
/* -> 0 when plane A cannot be moved by whole cells (a scroll not on a cell) */
static int scan(const mdrt_vdp *v)
{
    o_width = mdrt_vdp_width(v);
    static const int cells[4] = { 32, 64, 32, 128 };
    int width = mdrt_vdp_width(v), cols = width / 8;
    int pw = cells[v->s.reg[16] & 3], ph = cells[(v->s.reg[16] >> 4) & 3];
    uint32_t ta = (uint32_t)(v->s.reg[2] & 0x38) << 10, hs = (uint32_t)(v->s.reg[13] & 0x3F) << 10;
    uint32_t tw = width == 320 ? (uint32_t)(v->s.reg[3] & 0x3C) << 10 : (uint32_t)(v->s.reg[3] & 0x3E) << 10;
    int vsa = v->s.vsram[0] & 0x3FF, mode = v->s.reg[11] & 3;
    if ((vsa & 7) || (v->s.reg[11] & 4) || mode == 3 || (v->s.reg[17] & 0x1F) || (v->s.reg[18] & 0x80)) return 0;
    int wrows = v->s.reg[18] & 0x1F;
    static uint8_t occ[ROWS][COLS];
    for (int r = 0; r < ROWS; r++) {
        int sh = mode ? rd(v, hs + (uint32_t)(r * 8 * 4)) & 0x3FF : rd(v, hs) & 0x3FF;
        for (int c = 0; c < COLS; c++) {
            O.lab[r][c] = -1;
            occ[r][c] = 0;
            if (c >= cols) continue;
            O.win[r][c] = r < wrows;
            if (O.win[r][c]) { O.pa[r][c] = r * (width == 320 ? 64 : 32) + c; occ[r][c] = drawn_tile(v, tw + (uint32_t)(O.pa[r][c] << 1)); continue; }
            if (sh & 7) return 0;
            int pc = (c - sh / 8) & (pw - 1), pr = (r + vsa / 8) & (ph - 1);
            O.pa[r][c] = pr * pw + pc;
            occ[r][c] = drawn_tile(v, ta + (uint32_t)(O.pa[r][c] << 1));
        }
    }
    static int stack[ROWS * COLS];
    O.n = 0;
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < cols; c++) {
            if (!occ[r][c] || O.lab[r][c] >= 0 || O.n >= 64) continue;
            int n = O.n++, sp = 0;
            O.x0[n] = O.x1[n] = c; O.y0[n] = O.y1[n] = r;
            stack[sp++] = r * COLS + c;
            O.lab[r][c] = (int8_t)n;
            while (sp) {
                int k = stack[--sp], kr = k / COLS, kc = k % COLS;
                if (kc < O.x0[n]) O.x0[n] = kc;
                if (kc > O.x1[n]) O.x1[n] = kc;
                if (kr < O.y0[n]) O.y0[n] = kr;
                if (kr > O.y1[n]) O.y1[n] = kr;
                static const int d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                for (int j = 0; j < 4; j++) {
                    int nr = kr + d[j][1], nc = kc + d[j][0];
                    if (nr < 0 || nr >= ROWS || nc < 0 || nc >= cols || !occ[nr][nc] || O.lab[nr][nc] >= 0) continue;
                    O.lab[nr][nc] = (int8_t)n;
                    stack[sp++] = nr * COLS + nc;
                }
            }
            O.dy[n] = O.y0[n] + O.y1[n] + 1 > ROWS ? 2 * T : 0;
        }
    return 1;
}

/* the window's most common cell: its blank */
static uint16_t common_cell(const mdrt_vdp *v, uint32_t tw, int wcols, int wrows)
{
    static uint16_t seen[64];
    static int cnt[64];
    int ns = 0, best = 0;
    for (int r = 0; r < wrows && r < ROWS; r++)
        for (int c = 0; c < wcols; c++) {
            uint16_t e = rd(v, tw + (uint32_t)((r * wcols + c) << 1));
            int k;
            for (k = 0; k < ns && seen[k] != e; k++) {}
            if (k == ns) { if (ns == 64) continue; seen[ns] = e; cnt[ns++] = 0; }
            if (++cnt[k] > cnt[best]) best = k;
        }
    return ns ? seen[best] : 0;
}

static void move_overlays(const mdrt_vdp *v, mdrt_vdp *S)
{
    int width = mdrt_vdp_width(v);
    uint32_t ta = (uint32_t)(v->s.reg[2] & 0x38) << 10;
    uint32_t tw = width == 320 ? (uint32_t)(v->s.reg[3] & 0x3C) << 10 : (uint32_t)(v->s.reg[3] & 0x3E) << 10;
    static const int cells[4] = { 32, 64, 32, 128 };
    int pw = cells[v->s.reg[16] & 3], ph = cells[(v->s.reg[16] >> 4) & 3], wcols = width == 320 ? 64 : 32;
    int wrows = v->s.reg[18] & 0x1F;
    O.blank = wrows ? common_cell(v, tw, wcols, wrows) : 0;   /* (the window's own blank) */
    for (int pass = 0; pass < 2; pass++)                  /* (every moved cell out first: one may land where another was) */
        for (int r = ROWS - 1; r >= 0; r--)
            for (int c = 0; c < COLS; c++) {
                int l = O.lab[r][c];
                if (l < 0 || !O.dy[l]) continue;
                uint32_t base = O.win[r][c] ? tw : ta;
                uint32_t a = base + (uint32_t)(O.pa[r][c] << 1);
                if (!pass) { wr(S, a, O.win[r][c] ? O.blank : 0x07FF); continue; }
                int down = O.dy[l] / 8;
                uint32_t b = O.win[r][c] ? tw + (uint32_t)((O.pa[r][c] + down * wcols) << 1)
                                         : ta + (uint32_t)(((((O.pa[r][c] / pw) + down) & (ph - 1)) * pw + O.pa[r][c] % pw) << 1);
                wr(S, b, rd(v, a));
                xbank_copy(a, b);                         /* (a second-bank cell moved with it: xbank.h) */
            }
    if (wrows) {                                          /* (the window's rows past the cartridge's: its blank, but where a cell moved) */
        int more = wrows >= ROWS ? 2 : 0;
        for (int r = ROWS; r < ROWS + more; r++)
            for (int c = 0; c < wcols; c++) {
                int k = c < COLS ? O.lab[r - 2][c] : -1;
                if (k < 0 || !O.dy[k] || !O.win[r - 2][c]) wr(S, tw + (uint32_t)((r * wcols + c) << 1), O.blank);
            }
        S->s.reg[18] = (uint8_t)((v->s.reg[18] & 0xE0) | (wrows + more));
    }
}

/* the overlay a high sprite (screen x, y, w, h) belongs to: at least half of it over the overlay's box (the face off window's men,
 * whose sticks and skates reach past its frame) -> its index, else -1 */
static int sprite_in(int x, int y, int w, int h)
{
    for (int k = 0; k < O.n; k++) {
        if (o_width == 320 && O.y0[k] >= VIEW_BOX_ROW) continue;   /* (the clock and score boxes hold no sprites: a man or his shadow at
                                                                   * their edge stays with the rink) */
        int ix = (x + w < (O.x1[k] + 1) * 8 ? x + w : (O.x1[k] + 1) * 8) - (x > O.x0[k] * 8 ? x : O.x0[k] * 8);
        int iy = (y + h < (O.y1[k] + 1) * 8 ? y + h : (O.y1[k] + 1) * 8) - (y > O.y0[k] * 8 ? y : O.y0[k] * 8);
        if (ix > 0 && iy > 0 && 2 * ix * iy >= w * h) return k;
    }
    return -1;
}
static int sprite_overlay(int x, int y, int w, int h) { int k = sprite_in(x, y, w, h); return k < 0 ? -1 : O.dy[k]; }

static uint8_t moved_mask[240][WIDE_MAX_W];               /* (square_moved_at) */


static mdrt_vdp S, SH;                                    /* (the copy; and it without the overlays that go sideways: square_compose) */
static const mdrt_vdp *src;                               /* (the VDP the copy is of) */
static int rink_dx, rink_dy = T;                          /* (the rink's move in the copy: square_shift) */
static int composing;                                     /* (in square_compose: what the layers draw on is the copy, or theirs of it) */
static int16_t ent_dx[80], ent_dy[80];                   /* (each sprite table entry's: square_sprite_shift) */

/* ---- the camera: the rink's picture is 16 lines taller than the cartridge's (and wider than its 320 in 16:9, or round the replay's
 * 256), so where the cartridge's camera reaches the end of the rink's picture the taller frame would see past it. The rink goes
 * from 0 to 16 lines lower (not 8), and sideways, as far as keeps the frame inside the picture (ext_square_bounds: the extension's
 * own picture; else the cartridge's map, 680 lines: plane B's y + 253, turned round about 111.5 in the reverse angle). Only the
 * picture moves: the game's camera is the cartridge's ---- */
static int sign11(int x) { x &= 0x7FF; return x >= 1024 ? x - 2048 : x; }
static int sign10(int x) { x &= 0x3FF; return x >= 512 ? x - 1024 : x; }
static int clampi(int x, int lo, int hi) { return lo > hi ? (lo + hi) / 2 : x < lo ? lo : x > hi ? hi : x; }
static int map_w;                                         /* (the cartridge's map's width the frame keeps to: 0 when the extension's picture is drawn) */
/* the cartridge's rink map's width in pixels: its header's cells a row (48: 384 pixels, plane B's columns 0 to 47; the plane's
 * 48 to 63 are never written, so a frame wider than the map, the 426 of 16:9, saw stale tiles past it: make squareviewcheck
 * 2026-12-21's garbage at the 16:9 sides. The reverse angle's map is as wide, turned round in the same columns) */
static int cart_map_w(void)
{
    uint32_t m = ART(Rinktilelist);
    int cells = rd16(rom_ptr(m + rd32(rom_ptr(m + 4))));
    return cells > 0 && cells <= 64 ? cells * 8 : 384;
}
static void camera(const mdrt_vdp *v, int W)
{
    int b[4] = { -100000, -253, 100000, 426 }, rev = frame_reverse();
    if (rev) { b[1] = 223 - 426; b[3] = 223 + 253; }
    map_w = 0;
    if (!ext_square_bounds(rev, b)) {                     /* (the cartridge's picture: its map's columns) */
        map_w = cart_map_w();
        b[0] = 0; b[2] = map_w - 1;
    }
    int vs = sign11(v->s.vsram[1]);                       /* (the frame's line 0 is plane B's vs - dy: lines 0 to 239 inside) */
    rink_dy = clampi(T, vs + 239 - b[3], vs - b[1]);
    rink_dy = clampi(rink_dy, 0, 2 * T);
    int w = mdrt_vdp_width(v), M = W > w ? (W - w) / 2 : 0, mode = v->s.reg[11] & 3, lo = -100000, hi = 100000;
    uint32_t hs = (uint32_t)(v->s.reg[13] & 0x3F) << 10;
    for (int l = 0; l < 224; l++) {                       /* (columns -M to w + M - 1: x - hscroll - dx, inside) */
        int line = mode == 3 ? l : mode == 2 ? (l & ~7) : 0;
        int h = sign10(rd(v, hs + (uint32_t)line * 4 + 2));
        if (W - 1 - M - h - b[2] > lo) lo = W - 1 - M - h - b[2];
        if (-M - h - b[0] < hi) hi = -M - h - b[0];
        if (!mode) break;
    }
    rink_dx = clampi(0, lo, hi);
}

/* the off-screen arrows (the game's sso: the controlled men's, pinned to the screen's edges): one at an edge keeps its gap to it,
 * the frame's edge now (the top's where it is, the bottom's 16 lower, a side's M further out); else it goes with the rink */
static int arrow_tile(int tile)
{
    for (int k = 0; k < 4; k++) {
        int c = g.sso[k].VRchar & 0x7FF;
        if ((int16_t)g.sso[k].frame > 0 && tile >= c && tile < c + 8) return 1;
    }
    return 0;
}

void square_shift(const mdrt_vdp *v, int *dx, int *dy)
{
    int on = composing && v && mdrt_vdp_height(v) == 240;
    *dx = on ? rink_dx : 0;
    *dy = on ? rink_dy : 0;
}

void square_sprite_shift(const mdrt_vdp *v, int e, int *dx, int *dy)
{
    int on = composing && v && mdrt_vdp_height(v) == 240 && e >= 0 && e < 80;
    *dx = on ? ent_dx[e] : 0;
    *dy = on ? ent_dy[e] : 0;
}

static const mdrt_vdp *copy_of(const mdrt_vdp *v, int W)
{
    map_w = 0;
    if (!square_frame(v)) return v;
    S = *v;
    src = v;
    S.pal = 1;
    S.s.reg[1] |= 8;                                      /* (V30: 240 lines) */
    camera(v, W);
    int width = mdrt_vdp_width(v), mode = v->s.reg[11] & 3, dy = rink_dy, dx = rink_dx;
    for (int k = 0; k < 20; k++) {                        /* the rink dy lower */
        S.s.vsram[k * 2 + 1] = (uint16_t)((v->s.vsram[k * 2 + 1] - dy) & 0x7FF);
    }
    int moves = scan(v);
    if (!moves) O.n = 0;
    for (int k = 0; k < O.n; k++) O.dx[k] = 0;
    /* the scroll table's lines: plane B's dy later (its first line carried on up) and dx to the right, plane A's as its overlays move */
    uint32_t hs = (uint32_t)(v->s.reg[13] & 0x3F) << 10;
    if (mode)
        for (int l = 239; l >= 0; l--) {
            int b = l - dy, a = l;
            if (moves && l >= 8 * (ROWS / 2)) a = l - 2 * T;   /* (the bottom half's overlays 16 lower) */
            if (b < 0) b = 0;
            if (b > 223) b = 223;
            if (a < 0) a = 0;
            if (a > 223) a = 223;
            int bl = mode == 2 ? (b & ~7) : b, al = mode == 2 ? (a & ~7) : a;
            wr(&S, hs + (uint32_t)l * 4, rd(v, hs + (uint32_t)al * 4));
            wr(&S, hs + (uint32_t)l * 4 + 2, (uint16_t)((rd(v, hs + (uint32_t)bl * 4 + 2) + dx) & 0x3FF));
        }
    else if (dx) wr(&S, hs + 2, (uint16_t)((rd(v, hs + 2) + dx) & 0x3FF));
    if (moves) move_overlays(v, &S);
    /* the sprites: the rink's with it; one inside an overlay with that; the arrows at their edges */
    int W2 = W > width ? W : width, M = (W2 - width) / 2;
    uint32_t sat = width == 320 ? (uint32_t)(v->s.reg[5] & 0x7E) << 9 : (uint32_t)(v->s.reg[5] & 0x7F) << 9;
    int total = width == 320 ? 80 : 64;
    for (int k = 0; k < 80; k++) { ent_dx[k] = (int16_t)dx; ent_dy[k] = (int16_t)dy; }
    for (int e = 0, k = 0; k < total; k++) {
        uint8_t *c = S.sat + e * 8;
        uint32_t s = sat + (uint32_t)e * 8;
        int y = ((c[0] << 8 | c[1]) & 0x3FF) - 128, sh = ((c[2] & 3) + 1) * 8, sw = (((c[2] >> 2) & 3) + 1) * 8;
        int x = (rd(v, s + 6) & 0x1FF) - 128, d = dy, ddx = dx;
        int attr = rd(v, s + 4);
        if (moves && (attr & 0x8000)) { int o = sprite_overlay(x, y, sw, sh); if (o >= 0) { d = o; ddx = 0; } }
        if (arrow_tile(attr & 0x7FF)) {
            ddx = x + sw / 2 < 24 ? -M : x + sw / 2 > width - 24 ? M : dx;
            d = y + sh / 2 < 24 ? 0 : y + sh / 2 > 200 ? 2 * T : dy;
        }
        ent_dx[e] = (int16_t)ddx; ent_dy[e] = (int16_t)d;
        int ny = ((c[0] << 8 | c[1]) + d) & 0x3FF;
        c[0] = (uint8_t)(ny >> 8); c[1] = (uint8_t)ny;
        S.s.vram[s & 0xFFFF] = c[0]; S.s.vram[(s + 1) & 0xFFFF] = c[1];
        if (ddx) wr(&S, s + 6, (uint16_t)((rd(v, s + 6) & 0xFE00) | ((rd(v, s + 6) + ddx) & 0x1FF)));
        e = c[3] & 0x7F;
        if (!e || e >= total) break;
    }
    return &S;
}

/* v (the copy) drawn into px */
void square_render(const mdrt_vdp *v, uint16_t *px, int pitch) { mdrt_vdp_render(v, px, pitch); }

/* ---- sideways: on a picture wider than the VDP's (the 426 of 16:9, the 320 round a 256 screen) the overlays near a side go out
 * to it, so each keeps the gap to its edge a 4:3 screen gives it (Abdul's rule for 16:9, 2026-11-25): the face off, referee and
 * goal windows by the 256 the cartridge placed them for, the clock and score boxes (which the wide view already puts at their
 * 4:3 gaps in its 320) by the 320. The picture is made once without them (every layer of ours drawn as ever, once), then each
 * is put in at its place from the copy as the VDP draws it, white ice on it as on the rest ---- */
static int plan(const mdrt_vdp *v, int W)
{
    int width = mdrt_vdp_width(v), any = 0;
    if (W <= width) return 0;
    for (int k = 0; k < O.n; k++) {
        int box = width == 320 && O.y0[k] >= VIEW_BOX_ROW;
        int lo = width == 320 && !box ? 4 : 0, hi = width == 320 && !box ? 35 : width / 8 - 1;
        int left = O.x0[k] - lo, right = hi - O.x1[k];
        int dir = left + 2 < right ? -1 : right + 2 < left ? 1 : 0;
        O.dx[k] = dir * (W - (box ? 320 : 256)) / 2;
        any |= O.dx[k] != 0;
    }
    /* one the extension takes out (and draws its own for) stays where it is, in the picture its layers are given (ext_square_hidden) */
    for (int r = 0; r < ROWS && any; r++)
        for (int c = 0; c < COLS; c++) {
            int l = O.lab[r][c];
            if (l >= 0 && O.dx[l] && ext_square_hidden(src, O.win[r][c], O.pa[r][c])) O.dx[l] = 0;
        }
    any = 0;
    for (int k = 0; k < O.n; k++) any |= O.dx[k] != 0;
    if (!any) return 0;
    /* SH: the copy less the overlays that move, and the sprites inside them */
    SH = S;
    const mdrt_vdp *o = src;
    uint32_t ta = (uint32_t)(o->s.reg[2] & 0x38) << 10;
    uint32_t tw = width == 320 ? (uint32_t)(o->s.reg[3] & 0x3C) << 10 : (uint32_t)(o->s.reg[3] & 0x3E) << 10;
    static const int cells[4] = { 32, 64, 32, 128 };
    int pw = cells[o->s.reg[16] & 3], ph = cells[(o->s.reg[16] >> 4) & 3], wcols = width == 320 ? 64 : 32;
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) {
            int l = O.lab[r][c];
            if (l < 0 || !O.dx[l]) continue;
            int down = O.dy[l] / 8;
            if (O.win[r][c]) wr(&SH, tw + (uint32_t)((O.pa[r][c] + down * wcols) << 1), O.blank);
            else wr(&SH, ta + (uint32_t)(((((O.pa[r][c] / pw) + down) & (ph - 1)) * pw + O.pa[r][c] % pw) << 1), 0x07FF);
        }
    uint32_t sat = width == 320 ? (uint32_t)(o->s.reg[5] & 0x7E) << 9 : (uint32_t)(o->s.reg[5] & 0x7F) << 9;
    int total = width == 320 ? 80 : 64;
    for (int e = 0, k = 0; k < total; k++) {
        const uint8_t *c = o->sat + e * 8;
        uint32_t s = sat + (uint32_t)e * 8;
        int y = ((c[0] << 8 | c[1]) & 0x3FF) - 128, sh = ((c[2] & 3) + 1) * 8, sw = (((c[2] >> 2) & 3) + 1) * 8;
        int x = (rd(o, s + 6) & 0x1FF) - 128;
        int j = (o->s.vram[(s + 4) & 0xFFFF] & 0x80) ? sprite_in(x, y, sw, sh) : -1;
        if (j >= 0 && O.dx[j]) {
            SH.sat[e * 8] = SH.sat[e * 8 + 1] = 0;           /* (off the top) */
            SH.s.vram[s & 0xFFFF] = SH.s.vram[(s + 1) & 0xFFFF] = 0;
        }
        e = c[3] & 0x7F;
        if (!e || e >= total) break;
    }
    return 1;
}

/* overlay cell (r, c)'s pixel (px, py) is drawn (not see-through to the rink, which the picture under it already has: the expanded
 * rink's art, not the cartridge's ice) */
static int cell_px(int r, int c, int px, int py)
{
    const mdrt_vdp *o = src;
    int width = mdrt_vdp_width(o);
    uint32_t base = O.win[r][c] ? (width == 320 ? (uint32_t)(o->s.reg[3] & 0x3C) << 10 : (uint32_t)(o->s.reg[3] & 0x3E) << 10)
                                : (uint32_t)(o->s.reg[2] & 0x38) << 10;
    uint32_t a = base + (uint32_t)(O.pa[r][c] << 1);
    return xbank_cell_pixel(o, a, rd(o, a), px, py) != 0;   /* (a second-bank tile too: xbank.h) */
}

/* rgb: the copy with its overlays in place, every layer drawn on it (square_compose): what is drawn on an overlay (the face off
 * window's jerseys and faces, the score box's logos, the replay panel's buttons) goes with it (make squareviewcheck 2026-12-21: from
 * the copy's raw picture, white ice alone, they were lost) */
static void paste(uint32_t *out, int opitch, int ow, int w, const uint32_t *rgb, const uint32_t *without)
{
    static uint16_t pa[320 * 240], ph_[320 * 240];
    square_render(&S, pa, 320);
    square_render(&SH, ph_, 320);
    int x0 = (ow - w) / 2;
    for (int k = 0; k < O.n; k++) {
        if (!O.dx[k]) continue;
        for (int y = O.y0[k] * 8 + O.dy[k]; y < (O.y1[k] + 1) * 8 + O.dy[k] && y < 240; y++)
            for (int x = O.x0[k] * 8; x < (O.x1[k] + 1) * 8 && x < w; x++) {
                if (y < 0 || x < 0) continue;
                int i = y * 320 + x, ox = x0 + x + O.dx[k], r = (y - O.dy[k]) >> 3, c = x >> 3;
                int cell = r >= 0 && r < ROWS && c < COLS && O.lab[r][c] == k;   /* (the overlay's own cells' drawn pixels, and what is drawn on them) */
                if ((!(cell && cell_px(r, c, x & 7, (y - O.dy[k]) & 7)) && pa[i] == ph_[i] && rgb[i] == without[i]) || ox < 0 || ox >= ow) continue;   /* (or a layer's
                                                                  * pixel on it past its drawn pixels: a button icon's edge) */
                out[(long)y * opitch + ox] = rgb[i];
                moved_mask[y][ox] = 1;
            }
    }
}

/* the sides of a frame wider than the cartridge's map (16:9, 426: the camera keeps the map in the middle, 21 pixels a side past it):
 * what is past the map's columns is black, not the plane's never written columns (nothing made up there, as the side-on screens'
 * lines above and below: Abdul 2026-12-06); a sprite there (an off-screen arrow at the frame's edge) stays. Before the overlays
 * that go out to the sides are put in */
static void past_map(const mdrt_vdp *v, uint32_t *out, int opitch, int ow, int w)
{
    int M = (ow - w) / 2, mode = v->s.reg[11] & 3;
    if (!map_w || M <= 0) return;
    uint32_t hs = (uint32_t)(v->s.reg[13] & 0x3F) << 10;
    static uint8_t spr[WIDE_MAX_W];
    for (int y = 0; y < 240; y++) {
        int line = mode == 3 ? y : mode == 2 ? (y & ~7) : 0, h = sign10(rd(v, hs + (uint32_t)line * 4 + 2)), got = 0;
        for (int x = 0; x < ow; x++) {
            if (x == M) x = M + w;                        /* (the middle is the map's: the camera keeps it there) */
            if (x >= ow) break;
            int px = (x - M - h) & 511;                   /* (plane B's column there: its 64 cells) */
            if (px < map_w) continue;
            if (!got) { wide_line(v, y, M, WIDE_S, spr); got = 1; }
            if (!spr[x]) out[(long)y * opitch + x] = 0xFF000000u;
        }
    }
}

int square_compose(const mdrt_vdp *v, int wide, uint32_t *pic, uint32_t *out, int opitch, const mdrt_vdp **shown)
{
    int W = square_width(wide), ow;
    memset(moved_mask, 0, sizeof moved_mask);
    if (frame_sideview()) {                               /* the pause and penalty screens: the cartridge's 224 lines, 8 down between black bars (Abdul
                                                           * 2026-12-06: nothing made up there), their sides as wide as the frame (stands.c) */
        static uint16_t px[320 * 224];
        int w = mdrt_vdp_width(v);
        mdrt_vdp_render(v, px, 320);
        compose_layers(v, px, 320, pic, w, 224);
        ow = wide_frame_to(v, pic, w, 224, 320, out + (long)T * opitch, opitch, W);
        for (int y = 0; y < 240; y++) {
            if (y == T) y = 224 + T;
            for (int x = 0; x < ow; x++) out[(long)y * opitch + x] = 0xFF000000u;
        }
        if (shown) *shown = v;
        return ow;
    }
    const mdrt_vdp *c = copy_of(v, W);
    composing = c != v;
    int w = mdrt_vdp_width(c);
    int sideways = plan(c, W);
    const mdrt_vdp *base = sideways ? &SH : c;
    static uint16_t px[320 * 240];
    static uint32_t with[320 * 240];                      /* (the copy whole, its overlays where the cartridge put them, drawn first: the
                                                           * picture the layers are left with is the one shown, without them) */
    if (sideways) {
        square_render(c, px, 320);
        compose_layers(c, px, 320, with, w, 240);
    }
    square_render(base, px, 320);
    compose_layers(base, px, 320, pic, w, 240);
    ow = wide_frame_to(base, pic, w, 240, 320, out, opitch, W);
    past_map(base, out, opitch, ow, w);
    if (sideways) paste(out, opitch, ow, w, with, pic);
    if (shown) *shown = base;
    composing = 0;
    return ow;
}

int square_moved_at(int x, int y) { return x >= 0 && y >= 0 && x < WIDE_MAX_W && y < 240 && moved_mask[y][x]; }
