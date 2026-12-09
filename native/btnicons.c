/* Button icons (btnicons.h). Each screen that names a button is a target (btnicons_data.inc, made by tools/btnicons_make.py
 * from frames of the game): a rectangle of plane A's (or the window's) cells, each cell's tile as the game draws it (a hash of
 * its 32 bytes and flips; 0 any), and for the PlayStation and the Xbox a picture of the rectangle: each pixel kept (the game's
 * own), the colour beneath plane A (a letter taken away), or a colour of the target's own (an icon, a word).
 *
 * Every frame the set is on, the planes' name tables are searched for each target's cells (wherever the game put them, and
 * however many times: the line box is one per team); each pixel of the picture that plane A or the window shows there (or would
 * show: a pixel of an icon where the letter was see-through) takes the target's picture, through the game's fades
 * (layers.h), under any sprite in front of it. Nothing in the game changes: frame hashes, states, replays and online play are
 * the same with it on or off.
 *
 * NHL94_BTNICONS_DUMP=dir (a tool's): each picture composed writes dir/fNNNNNN.cells, plane A's or the window's cell under each
 * 8 x 8 cell of the screen and its tile's hash, for btnicons_make.py. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mdrt/vdp.h"
#include "native.h"
#include "btnicons.h"
#include "layers.h"
#include "vdpstack.h"

typedef struct bi_target {
    const char *name;
    int w, h;                       /* cells */
    const uint32_t *hash;           /* w * h: each cell's tile (0: any) */
    const uint8_t *pix[2];          /* [PS, Xbox] (w * 8) x (h * 8): 0 keep, 1 beneath plane A, 2.. pal[k - 2] */
    const uint32_t *pal[2];
} bi_target;

#include "btnicons_data.inc"
#define NT ((int)(sizeof targets / sizeof targets[0]))

static SDL_atomic_t row, pad = { BTNICONS_GENESIS };
void btnicons_set(int v) { SDL_AtomicSet(&row, v < 0 || v > BTNICONS_AUTO ? 0 : v); }
int btnicons_on(void) { return SDL_AtomicGet(&row) != BTNICONS_GENESIS; }
void btnicons_pad(int kind) { SDL_AtomicSet(&pad, kind); }
int btnicons_for(int kind)
{
    int r = SDL_AtomicGet(&row);
    return r == BTNICONS_AUTO ? kind : r;
}
int btnicons_now(void)
{
    int r = SDL_AtomicGet(&row);
    return r == BTNICONS_AUTO ? SDL_AtomicGet(&pad) : r;
}

static int has(const char *s, const char *w)
{
    for (; s && *s; s++) {
        size_t i = 0;
        while (w[i] && s[i] && (s[i] | 32) == (w[i] | 32)) i++;
        if (!w[i]) return 1;
    }
    return 0;
}
int btnicons_pad_kind(void *gc)
{
    SDL_GameController *c = gc;
    if (!c) return BTNICONS_GENESIS;                       /* (a keyboard) */
    const char *n = SDL_GameControllerName(c);
    if (has(n, "sega") || has(n, "genesis") || has(n, "mega drive") || has(n, "megadrive") || has(n, "retro-bit") || has(n, "retrobit")
        || has(n, "8bitdo m30") || has(n, "m30 "))
        return BTNICONS_GENESIS;
#if SDL_VERSION_ATLEAST(2, 0, 12)
    switch (SDL_GameControllerGetType(c)) {
    case SDL_CONTROLLER_TYPE_PS3: case SDL_CONTROLLER_TYPE_PS4:
#if SDL_VERSION_ATLEAST(2, 0, 14)
    case SDL_CONTROLLER_TYPE_PS5:
#endif
        return BTNICONS_PS;
    default: break;
    }
#endif
    if (has(n, "playstation") || has(n, "dualshock") || has(n, "dualsense") || has(n, "ps4") || has(n, "ps5")) return BTNICONS_PS;
    return BTNICONS_XBOX;                                  /* (an Xbox pad, and any other: SDL names its buttons as an Xbox's) */
}

/* ---- the VDP ---------------------------------------------------------------------------------- */

static uint16_t vword(const mdrt_vdp *v, uint32_t a)
{
    a &= 0xFFFE;
    return (uint16_t)(v->s.vram[a] << 8 | v->s.vram[a + 1]);
}

static uint32_t tile_hash(const mdrt_vdp *v, uint16_t e)
{
    const uint8_t *t = v->s.vram + (uint32_t)(e & 0x7FF) * 32u;
    uint32_t h = 2166136261u ^ (uint32_t)((e >> 11) & 3);
    for (int i = 0; i < 32; i++) h = (h ^ t[i]) * 16777619u;
    return h ? h : 1;
}

struct planes {
    int width, pw, ph, ww;
    uint32_t ta, tw, hs;
};
static void planes_of(const mdrt_vdp *v, struct planes *p)
{
    static const int cells[4] = { 32, 64, 32, 128 };
    p->width = mdrt_vdp_width(v);
    p->pw = cells[v->s.reg[16] & 3];
    p->ph = cells[(v->s.reg[16] >> 4) & 3];
    p->ta = (uint32_t)(v->s.reg[2] & 0x38) << 10;
    p->tw = p->width == 320 ? (uint32_t)(v->s.reg[3] & 0x3C) << 10 : (uint32_t)(v->s.reg[3] & 0x3E) << 10;
    p->ww = p->width == 320 ? 64 : 32;
    p->hs = (uint32_t)(v->s.reg[13] & 0x3F) << 10;
}

/* plane A's or the window's pixel at the screen's x, y (as mdrt's render.c finds it): 1 plane A, 2 the window; its place there */
static int plane_at(const mdrt_vdp *v, const struct planes *p, int x, int y, int *px, int *py)
{
    int wy = (v->s.reg[18] & 0x1F) * 8, win;
    if ((v->s.reg[18] & 0x80) ? y >= wy : y < wy) win = 1;
    else {
        int wx = (v->s.reg[17] & 0x1F) * 16;
        win = (v->s.reg[17] & 0x80) ? x >= wx : x < wx;
    }
    if (win) { *px = x; *py = y; return 2; }
    int hl = (v->s.reg[11] & 3) == 2 ? y & ~7 : (v->s.reg[11] & 3) == 3 ? y : 0;
    int hsa = vword(v, p->hs + (uint32_t)(hl << 2)) & 0x3FF, fine = hsa & 15;
    int vs = v->s.vsram[0];
    if (v->s.reg[11] & 4) vs = x < fine ? (p->width == 320 ? (v->s.vsram[38] & v->s.vsram[39]) : 0) : v->s.vsram[(((x - fine) >> 4) * 2) % 40];
    *py = (y + vs) & (p->ph * 8 - 1);
    *px = (x - hsa) & (p->pw * 8 - 1);
    return 1;
}

/* ---- finding the targets --------------------------------------------------------------------- */

#define HITS 8
struct hit { int t, plane, cx, cy; };
static struct hit hits[HITS], rwhits[HITS];
static int nhits, nrw;

static uint32_t hash_at(const mdrt_vdp *v, uint32_t base, int w, int h, uint32_t *memo, uint8_t *ok, int cx, int cy)
{
    uint16_t e = vword(v, base + (uint32_t)((cy % h) * w + (cx % w)) * 2);
    int k = e & 0x7FF;
    if ((e >> 11) & 3) return tile_hash(v, e);
    if (!ok[k]) { memo[k] = tile_hash(v, e); ok[k] = 1; }
    return memo[k];
}

static int find_into(const mdrt_vdp *v, const struct planes *p, int planes, struct hit *out)
{
    int n = 0;
    static uint32_t memo[2048];
    static uint8_t memo_ok[2048];
    memset(memo_ok, 0, sizeof memo_ok);
    for (int plane = 1; plane <= 2; plane++) {
        if (!(planes & plane)) continue;
        int w = plane == 1 ? p->pw : p->ww, h = plane == 1 ? p->ph : 32;
        uint32_t base = plane == 1 ? p->ta : p->tw;
        for (int t = 0; t < NT; t++) {
            const bi_target *T = &targets[t];
            int a = 0;
            while (a < T->w * T->h && !T->hash[a]) a++;
            if (a == T->w * T->h) continue;
            int ax = a % T->w, ay = a / T->w;
            for (int cy = 0; cy < h; cy++)
                for (int cx = 0; cx < w; cx++) {
                    if (hash_at(v, base, w, h, memo, memo_ok, cx, cy) != T->hash[a]) continue;
                    int x0 = cx - ax + w, y0 = cy - ay + h, ok = 1;
                    for (int i = 0; i < T->w * T->h && ok; i++)
                        if (T->hash[i]) ok = hash_at(v, base, w, h, memo, memo_ok, x0 + i % T->w, y0 + i / T->w) == T->hash[i];
                    if (ok && n < HITS) out[n++] = (struct hit){ t, plane, x0 % w, y0 % h };
                }
        }
    }
    return n;
}

/* the 16:9 instant replay (wide.c): its icon and banner are taken off the window plane and drawn 32 pixels out. orig: the VDP
 * before; then each pixel of a moved cell (the window's row r, column x; px, py in it): 0 the tile's own, 1 what is beneath (draw
 * nothing), 2 *rgb */
void btnicons_rw_find(const mdrt_vdp *orig)
{
    int set = btnicons_now();
    nrw = 0;
    if (set != BTNICONS_PS && set != BTNICONS_XBOX) return;
    struct planes p;
    planes_of(orig, &p);
    nrw = find_into(orig, &p, 2, rwhits);
}
int btnicons_rw_px(int r, int x, int px, int py, uint32_t *rgb)
{
    int set = btnicons_now();
    if (!nrw || (set != BTNICONS_PS && set != BTNICONS_XBOX)) return 0;
    int k = set == BTNICONS_PS ? 0 : 1;
    for (int i = 0; i < nrw; i++) {
        const bi_target *T = &targets[rwhits[i].t];
        int dx = x - rwhits[i].cx, dy = r - rwhits[i].cy;
        if (dx < 0 || dy < 0 || dx >= T->w || dy >= T->h) continue;
        int c = T->pix[k][(dy * 8 + py) * T->w * 8 + dx * 8 + px];
        if (c == 0) return 0;
        if (c == 1) return 1;
        *rgb = pclayers_faded(T->pal[k][c - 2]);
        return 2;
    }
    return 0;
}

/* ---- the tool's dump --------------------------------------------------------------------------- */

static void dump(const mdrt_vdp *v, const struct planes *p, int w, int h)
{
    static const char *dir;
    static int checked;
    if (!checked) { checked = 1; dir = getenv("NHL94_BTNICONS_DUMP"); }
    if (!dir || !*dir) return;
    char path[1024];
    snprintf(path, sizeof path, "%s/f%06ld.cells", dir, (long)mdrt_frame_count(native_m));
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "# w %d h %d planeA %dx%d\n", w, h, p->pw, p->ph);
    for (int cy = 0; cy * 8 < h; cy++)
        for (int cx = 0; cx * 8 < w; cx++) {
            int px, py, pl = plane_at(v, p, cx * 8, cy * 8, &px, &py);
            int pw = pl == 1 ? p->pw : p->ww;
            uint32_t base = pl == 1 ? p->ta : p->tw;
            uint16_t e = vword(v, base + (uint32_t)(((py >> 3) % (pl == 1 ? p->ph : 32)) * pw + (px >> 3)) * 2);
            fprintf(f, "%d %d %d %d %d %d %d %04X %08X\n", cx, cy, pl, px >> 3, py >> 3, px & 7, py & 7, e, tile_hash(v, e));
        }
    fclose(f);
    static uint8_t under[320 * 240];                       /* (and the picture without plane A and the window: what a letter taken away shows) */
    if (w > 320 || h > 240) return;
    vdpstack_view nv = { VS_NO_A, NULL, NULL };
    vdpstack_use(v);
    vdpstack_draw(&nv, under, NULL, NULL, 0, h);
    snprintf(path, sizeof path, "%s/f%06ld.under.ppm", dir, (long)mdrt_frame_count(native_m));
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++) {
        int c = under[(i / w) * 320 + i % w];
        uint32_t rgb = mdrt_vdp_rgb(v->s.cram[c ? c : v->s.reg[7] & 0x3F], MDRT_RGB_GPGX);
        uint8_t o[3] = { (uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb };
        fwrite(o, 1, 3, f);
    }
    fclose(f);
}

/* ---- the picture -------------------------------------------------------------------------------- */

void btnicons_present(const mdrt_vdp *v, uint32_t *pic, int w, int h, int pitch)
{
    struct planes p;
    int set = btnicons_now();
    planes_of(v, &p);
    dump(v, &p, w, h);
    if (set != BTNICONS_PS && set != BTNICONS_XBOX) return;
    if (!(v->s.reg[1] & 0x40) || w > 320 || h > 240) return;
    nhits = find_into(v, &p, 3, hits);
    if (!nhits) return;
    int k = set == BTNICONS_PS ? 0 : 1;
    static uint8_t what[320 * 240], under[320 * 240], idx[320 * 240];
    vdpstack_use(v);
    vdpstack_draw(NULL, idx, what, NULL, 0, h);
    int need_under = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int px, py, pl = plane_at(v, &p, x, y, &px, &py);
            int pw = pl == 1 ? p.pw : p.ww, ph = pl == 1 ? p.ph : 32;
            for (int i = 0; i < nhits; i++) {
                const struct hit *H = &hits[i];
                if (H->plane != pl) continue;
                const bi_target *T = &targets[H->t];
                int dx = ((px >> 3) - H->cx + pw) % pw, dy = ((py >> 3) - H->cy + ph) % ph;
                if (dx >= T->w || dy >= T->h) continue;
                if ((what[y * 320 + x] & 7) == VS_S) break;   /* (a sprite in front) */
                int c = T->pix[k][(dy * 8 + (py & 7)) * T->w * 8 + dx * 8 + (px & 7)];
                if (c == 1) {
                    if (!need_under) {
                        vdpstack_view nv = { VS_NO_A, NULL, NULL };
                        vdpstack_draw(&nv, under, NULL, NULL, 0, h);
                        need_under = 1;
                    }
                    pic[y * pitch + x] = pclayers_rgb(v, under[y * 320 + x] ? under[y * 320 + x] : v->s.reg[7] & 0x3F);
                } else if (c > 1)
                    pic[y * pitch + x] = pclayers_faded(T->pal[k][c - 2]);
                break;
            }
        }
}
