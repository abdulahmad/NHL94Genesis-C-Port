/* The VDP's layers kept apart, drawn once a picture (vdpstack.h). The drawing rules are mdrt's (ext/pulseman src/vdp/render.c). */
#include "vdpstack.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mdrt/vdp.h"
#include "layerorder.h"
#include "xbank.h"

#define LW 320
#define LH 240
#define PRI 0x80                       /* (a plane pixel's priority, over its colour entry) */
#define WIN 0x40                       /* (plane A's pixel is the window's) */
static const mdrt_vdp *cur;
static int width, height, disp, lcb;
static uint8_t back_idx;
static uint8_t pb[LH][LW], pa[LH][LW];
static uint8_t xm[LH][LW], xl[LH];     /* (a pixel from the second tile bank: 1 plane B's, 2 plane A's or the window's; xl: the line has one) */
/* a line's sprites in link order, all of them (the limits are a view's: a hidden sprite does not count) */
struct spr { uint8_t e, sw, sh, xzero; int16_t x, y; uint16_t tile; };
static struct spr spr[80];
static int nspr;
static uint8_t online[LH][80], nline[LH];

static uint16_t vword(const mdrt_vdp *v, uint32_t a) { a &= 0xFFFE; return (uint16_t)(v->s.vram[a] << 8 | v->s.vram[a + 1]); }
static int tile_pixel(const mdrt_vdp *v, uint16_t e, int x, int y)
{
    if (e & 0x0800) x = 7 - x;
    if (e & 0x1000) y = 7 - y;
    uint8_t b = v->s.vram[(uint32_t)((e & 0x7FF) << 5) + (uint32_t)(y << 2) + (uint32_t)(x >> 1)];
    return (x & 1) ? (b & 0xF) : (b >> 4);
}
static void scroll_plane(const mdrt_vdp *v, int line, uint32_t table, int hscroll, int plane, int bug_x, uint8_t *out, int xbit)
{
    static const int cells[4] = { 32, 64, 32, 128 };
    int w = cells[v->s.reg[16] & 3], h = cells[(v->s.reg[16] >> 4) & 3];
    int fine = hscroll & 15;
    int left = (width == 320) ? (v->s.vsram[38] & v->s.vsram[39]) : 0;
    int percol = v->s.reg[11] & 4;
    int px0 = -1, py0 = -1, xt = -1;
    uint16_t e = 0;
    for (int x = 0; x < width; x++) {
        int vs = v->s.vsram[plane];
        if (percol) vs = x < fine ? left : v->s.vsram[(((x - fine) >> 4) * 2 + plane) % 40];
        int py = (line + vs) & (h * 8 - 1);
        int px = (x - hscroll + (bug_x && x >= bug_x && x < bug_x + fine ? 16 : 0)) & (w * 8 - 1);
        if ((px >> 3) != px0 || (py >> 3) != py0) {
            px0 = px >> 3; py0 = py >> 3;
            uint32_t a = table + (uint32_t)((py0 * w + px0) << 1);
            e = vword(v, a);
            xt = xbank_tile_at(v, a, e);
        }
        int c;
        if (xt >= 0) { c = xbank_pixel(xt, e, px & 7, py & 7); xm[line][x] |= (uint8_t)xbit; xl[line] = 1; }
        else c = tile_pixel(v, e, px & 7, py & 7);
        out[x] = (uint8_t)((c ? (((e >> 13) & 3) << 4) | c : 0) | ((e >> 15) ? PRI : 0));
    }
}

static unsigned gen = 1, built;
static int naliases;
void vdpstack_frame(const mdrt_vdp *v)
{
    cur = v;
    built = gen;
    naliases = 0;
    layerorder_time_begin("(vdpstack)");
    width = mdrt_vdp_width(v);
    height = mdrt_vdp_height(v);
    if (height > LH) height = LH;
    disp = v->s.reg[1] & 0x40;
    lcb = v->s.reg[0] & 0x20;
    back_idx = v->s.reg[7] & 0x3F;
    if (!disp) { layerorder_time_end(); return; }
    uint32_t ta = (uint32_t)(v->s.reg[2] & 0x38) << 10, tb = (uint32_t)(v->s.reg[4] & 7) << 13;
    uint32_t tw = width == 320 ? (uint32_t)(v->s.reg[3] & 0x3C) << 10 : (uint32_t)(v->s.reg[3] & 0x3E) << 10;
    uint32_t hs = (uint32_t)(v->s.reg[13] & 0x3F) << 10;
    int wcells = width == 320 ? 64 : 32;
    for (int line = 0; line < height; line++) {
        int hl = 0;
        if ((v->s.reg[11] & 3) == 2) hl = line & ~7;
        else if ((v->s.reg[11] & 3) == 3) hl = line;
        int hsa = vword(v, hs + (uint32_t)(hl << 2)) & 0x3FF, hsb = vword(v, hs + (uint32_t)(hl << 2) + 2) & 0x3FF;
        int w0, w1, wy = (v->s.reg[18] & 0x1F) * 8;
        if ((v->s.reg[18] & 0x80) ? line >= wy : line < wy) { w0 = 0; w1 = width; }
        else {
            int wx = (v->s.reg[17] & 0x1F) * 16;
            if (wx > width) wx = width;
            if (v->s.reg[17] & 0x80) { w0 = wx; w1 = width; } else { w0 = 0; w1 = wx; }
        }
        if (xl[line]) { memset(xm[line], 0, sizeof xm[line]); xl[line] = 0; }
        scroll_plane(v, line, tb, hsb, 1, 0, pb[line], 1);
        scroll_plane(v, line, ta, hsa, 0, (w0 == 0 && w1 > 0 && w1 < width) ? w1 : 0, pa[line], 2);
        for (int x = w0; x < w1; x++) {
            uint32_t a = tw + (uint32_t)(((line >> 3) * wcells + (x >> 3)) << 1);
            uint16_t e = vword(v, a);
            int xt = xbank_tile_at(v, a, e), c;
            if (xt >= 0) { c = xbank_pixel(xt, e, x & 7, line & 7); xm[line][x] |= 2; xl[line] = 1; }
            else { c = tile_pixel(v, e, x & 7, line & 7); if (xl[line]) xm[line][x] &= (uint8_t)~2; }
            pa[line][x] = (uint8_t)((c ? (((e >> 13) & 3) << 4) | c : 0) | ((e >> 15) ? PRI : 0) | WIN);
        }
    }
    /* the sprites, as the link order walks them */
    int h40 = width == 320, total = h40 ? 80 : 64;
    uint32_t base = h40 ? (uint32_t)(v->s.reg[5] & 0x7E) << 9 : (uint32_t)(v->s.reg[5] & 0x7F) << 9;
    memset(nline, 0, sizeof nline);
    nspr = 0;
    int link = 0, seen = 0;
    while (seen++ < total) {
        const uint8_t *c = v->sat + link * 8;
        struct spr *s = &spr[nspr];
        s->e = (uint8_t)link;
        s->y = (int16_t)(((c[0] << 8 | c[1]) & 0x3FF) - 128);
        s->sh = (uint8_t)((c[2] & 3) + 1);
        s->sw = (uint8_t)(((c[2] >> 2) & 3) + 1);
        uint32_t o = base + (uint32_t)(link << 3);
        s->tile = vword(v, o + 4);
        int rawx = vword(v, o + 6) & 0x1FF;
        s->x = (int16_t)(rawx - 128);
        s->xzero = rawx == 0;
        for (int l = s->y < 0 ? 0 : s->y; l < s->y + s->sh * 8 && l < height; l++) online[l][nline[l]++] = (uint8_t)nspr;
        nspr++;
        int next = c[3] & 0x7F;
        if (!next || next >= total) break;
        link = next;
    }
    layerorder_time_end();
}

const mdrt_vdp *vdpstack_vdp(void) { return cur; }
const uint8_t *vdpstack_xline(int line) { return cur && disp && line >= 0 && line < height && xl[line] ? xm[line] : NULL; }
static const mdrt_vdp *alias[4];
void vdpstack_next(void) { gen++; }
void vdpstack_use(const mdrt_vdp *v)
{
    if (built == gen && v == cur) return;
    if (built == gen) for (int i = 0; i < naliases; i++) if (alias[i] == v) return;
    vdpstack_frame(v);
}
void vdpstack_alias(const mdrt_vdp *v) { if (built == gen && naliases < 4) alias[naliases++] = v; }

int vdpstack_hi_line(int line, uint8_t *hi)
{
    memset(hi, 0, (size_t)width);
    if (!cur || !disp || line < 0 || line >= height) return 0;
    const uint8_t *A = pa[line], *B = pb[line];
    for (int x = 0; x < width; x++) hi[x] = (uint8_t)(((A[x] & 0x3F) && (A[x] & PRI)) || ((B[x] & 0x3F) && (B[x] & PRI)));
    return 1;
}

/* a line's sprites in the view: colour entry | PRI, and the entry */
static void sprites(const vdpstack_view *vw, int line, uint8_t *col, uint8_t *ent)
{
    memset(col, 0, (size_t)width);
    if (vw && (vw->flags & VS_NO_S)) return;
    const mdrt_vdp *v = cur;
    int per_line = width == 320 ? 20 : 16, dots = width == 320 ? 320 : 256, shown = 0, masked = 0;
    for (int k = 0; k < nline[line]; k++) {
        const struct spr *s = &spr[online[line][k]];
        if (vw && vw->hide && vw->hide[s->e]) continue;
        if (++shown > per_line) break;
        if (s->xzero && shown > 1) masked = 1;
        uint16_t e = s->tile, clr = vw && vw->clear ? vw->clear[s->e] : 0;
        int row = line - s->y, sh = s->sh, sw = s->sw;
        if (e & 0x1000) row = sh * 8 - 1 - row;
        uint8_t hi = (e >> 15) ? PRI : 0, pal = (uint8_t)(((e >> 13) & 3) << 4);
        for (int cx = 0; cx < sw * 8; cx++) {
            if (dots-- <= 0) break;
            int sx = s->x + cx;
            if (masked || sx < 0 || sx >= width || col[sx]) continue;
            int tx = (e & 0x0800) ? sw * 8 - 1 - cx : cx;
            uint16_t t = (uint16_t)((e & 0x7FF) + (tx >> 3) * sh + (row >> 3));
            int p = tile_pixel(v, (uint16_t)(t & 0x7FF), tx & 7, row & 7);
            if (!p || (clr >> p & 1)) continue;
            col[sx] = (uint8_t)(pal | p | hi);
            if (ent) ent[sx] = s->e;
        }
        if (masked || dots <= 0) break;
    }
}

void vdpstack_draw(const vdpstack_view *vw, uint8_t *idx, uint8_t *what, uint8_t *ent, int from, int to)
{
    if (!cur) return;
    if (from < 0) from = 0;
    if (to > height) to = height;
    unsigned f = vw ? vw->flags : 0;
    uint8_t bmask = (f & VS_B_LOW) ? 0x3F : 0xBF, amask = (f & VS_A_LOW) ? 0x3F : 0xBF;
    static uint8_t s[LW], se[LW];
    for (int line = from; line < to; line++) {
        uint8_t *o = idx + line * LW, *wh = what ? what + line * LW : NULL, *en = ent ? ent + line * LW : NULL;
        if (!disp) {
            memset(o, 0, (size_t)width);
            if (wh) memset(wh, VS_BACK, (size_t)width);
            if (en) memset(en, 0xFF, (size_t)width);
            continue;
        }
        sprites(vw, line, s, en ? se : NULL);
        const uint8_t *B = pb[line], *A = pa[line];
        for (int x = 0; x < width; x++) {
            uint8_t sc = s[x], ac = (f & VS_NO_A) ? 0 : A[x] & amask, bc = (f & VS_NO_B) ? 0 : B[x] & bmask, c, k;
            uint8_t aw = (A[x] & WIN) ? VS_WIN : VS_A;
            if ((sc & 0x3F) && (sc & PRI)) c = sc, k = VS_S | VS_HI;
            else if ((ac & 0x3F) && (ac & PRI)) c = ac, k = aw | VS_HI;
            else if ((bc & 0x3F) && (bc & PRI)) c = bc, k = VS_B | VS_HI;
            else if (sc & 0x3F) c = sc, k = VS_S;
            else if (ac & 0x3F) c = ac, k = aw;
            else if (bc & 0x3F) c = bc, k = VS_B;
            else c = 0, k = VS_BACK;
            if (x < 8 && lcb) c = 0, k = VS_BACK;
            o[x] = c & 0x3F;
            if (wh) wh[x] = k;
            if (en) en[x] = (k & 7) == VS_S ? se[x] : 0xFF;
        }
    }
}

/* ---- a test's (NHL94_TEST_VDPSTACK): the views against mdrt_vdp_render of changed copies, colours as entries ---- */
static int test_on = -1;
static long tests, bad;
static void test_out(void) { fprintf(stderr, "TEST vdpstack %ld views, %ld differ\n", tests, bad); }
static void compare(const char *what, const mdrt_vdp *copy, const vdpstack_view *vw)
{
    static mdrt_vdp c;
    static uint16_t px[LW * LH];
    static uint8_t ix[LW * LH];
    c = *copy;
    for (int i = 0; i < 64; i++) c.s.cram[i] = (uint16_t)i;
    mdrt_vdp_render(&c, px, LW);
    vdpstack_draw(vw, ix, NULL, NULL, 0, height);
    long n = 0;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            int i = y * LW + x;
            if (px[i] != (ix[i] ? ix[i] : back_idx)) { if (!n++ && getenv("VS_DBG")) fprintf(stderr, "TEST vdpstack   %s at %d,%d mdrt %d ours %d B %02x A %02x\n", what, x, y, px[i], ix[i], pb[y][x], pa[y][x]); }
        }
    tests++;
    if (n) { bad++; fprintf(stderr, "TEST vdpstack %s: %ld pixels differ\n", what, n); }
}
static void hide_in(mdrt_vdp *d, int e)
{
    unsigned sat = (unsigned)(mdrt_vdp_reg(d, 5) & (mdrt_vdp_width(d) == 320 ? 0x7E : 0x7F)) << 9, o = (sat + (unsigned)e * 8) & 0xFFFF;
    d->s.vram[o] = d->s.vram[(o + 1) & 0xFFFF] = 0;
    d->sat[e * 8] = d->sat[e * 8 + 1] = 0;
}
void vdpstack_test(const mdrt_vdp *v)
{
    if (test_on < 0) { test_on = getenv("NHL94_TEST_VDPSTACK") != NULL; if (test_on) atexit(test_out); }
    if (!test_on) return;
    vdpstack_use(v);
    static mdrt_vdp d;
    compare("all", v, NULL);
    /* every other sprite on the list hidden */
    uint8_t hide[80] = { 0 };
    d = *v;
    for (int k = 0; k < nspr; k += 2) { hide[spr[k].e] = 1; hide_in(&d, spr[k].e); }
    vdpstack_view vw = { 0, hide, NULL };
    compare("hide", &d, &vw);
    /* no sprites (the first off the top, the list ended) */
    d = *v;
    hide_in(&d, 0);
    d.sat[3] = 0;
    { unsigned sat = (unsigned)(mdrt_vdp_reg(&d, 5) & (width == 320 ? 0x7E : 0x7F)) << 9; d.s.vram[(sat + 3) & 0xFFFF] = 0; }
    vdpstack_view ns = { VS_NO_S, NULL, NULL };
    compare("no sprites", &d, &ns);
    /* plane B all low (its map's priority bits cleared) */
    static const int cells[4] = { 32, 64, 32, 128 };
    d = *v;
    uint32_t tb = (uint32_t)(v->s.reg[4] & 7) << 13;
    int n = cells[v->s.reg[16] & 3] * cells[(v->s.reg[16] >> 4) & 3];
    uint32_t ta = (uint32_t)(v->s.reg[2] & 0x38) << 10, tw = (uint32_t)(v->s.reg[3] & (width == 320 ? 0x3C : 0x3E)) << 10;
    uint32_t hs = (uint32_t)(v->s.reg[13] & 0x3F) << 10, st = (uint32_t)(v->s.reg[5] & (width == 320 ? 0x7E : 0x7F)) << 9;
#define IN_B(a) ((a) >= tb && (a) < tb + (uint32_t)n * 2)
    if (IN_B(ta) || IN_B(tw) || IN_B(hs) || IN_B(st)) return;   /* (another table inside plane B's map: the copy would change it too) */
    for (int k = 0; k < nspr; k++) {                            /* (or a sprite's characters there: the game keeps some in the map's unused part) */
        uint32_t t0 = (uint32_t)(spr[k].tile & 0x7FF) << 5, t1 = t0 + (uint32_t)spr[k].sw * spr[k].sh * 32;
        if (t0 < tb + (uint32_t)n * 2 && t1 > tb) return;
    }
    for (int k = 0; k < n; k++) {                               /* (or plane B's own characters) */
        uint32_t t0 = (uint32_t)(vword(v, tb + (uint32_t)k * 2) & 0x7FF) << 5;
        if (t0 + 32 > tb && t0 < tb + (uint32_t)n * 2) return;
    }
    for (int k = 0; k < n; k++) d.s.vram[(tb + (uint32_t)k * 2) & 0xFFFF] &= 0x7F;
    vdpstack_view bl = { VS_B_LOW, NULL, NULL };
    long b0 = bad;
    compare("B low", &d, &bl);
    if (bad > b0) fprintf(stderr, "TEST vdpstack B low: r16 %02x ta %04x tb %04x tw %04x hs %04x sat %04x\n", v->s.reg[16], ta, tb, tw, hs, st);
}
