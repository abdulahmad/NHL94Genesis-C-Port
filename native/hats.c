/* Hat trick hats beside the cartridge game (the Game page's "Hat trick hats", RULE_HATS).
 *
 * NHL 94 SNES throws hats onto the ice after a home skater's third goal, from both sides until the next face off
 * (StartHatTrick / UpdateHatTrick in NHL94SNES): ten slots, each thrown at random on its own arc (from either edge, a
 * height that falls with gravity, a landing place), spinning through 3 steps of one of 3 kinds of hat, then sliding to
 * a stop, with a shadow under it. The throws, the arcs, the spin and the slide here are UpdateHatTrick's. NHL 95 PC
 * has none (its ChkScorerMilestone queues a hat trick note to MenuCallbackTrue2, which only returns 1; its LED board
 * has no hat trick picture).
 *
 * Changes from the SNES (Abdul 2026-12-02):
 *  - The art is drawn here in full colour (fans' own hats in mixed colours: caps, toques, cowboy hats), lit as small 3D
 *    shapes: crisp pixels in 3 shades with a darker edge with the cartridge's sprites, smoothly shaded (the PC's look)
 *    with PC sprites on. No ROM is needed.
 *  - The hats lie on the rink, not on the screen: they stay where they landed as the view moves.
 *  - The instant replay shows them: each game frame's hats are kept with the replay frame being recorded (as the PC
 *    referee is, pcspr.c), and the replay draws the frame on show's.
 *  - Their shadows go see-through with Transparent shadows.
 *  - They fade with the game's fades.
 * The game is not touched: the hats have a random generator of their own, and the SNES's 10 frame wait before the next
 * face off is not added. (RULE_HATS's one change to play, the fade to the face off after the announcer with the PC's
 * between-play, is the game's own: mods/hold.c.) */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "game.h"
#include "view.h"
#include "rules.h"
#include "hats.h"
#include "pcspr.h"
#include "shadows.h"

#define NHATS 10

static struct {
    int active;
    unsigned seed;
    struct { int step; int16_t x, y, z, vx, vy, vz; int kind, col, timer; } h[NHATS];
} H;

static int rule_on(void) { return rules[RULE_HATS] != 0; }

/* ---- UpdateHatTrick ---- */
static unsigned rnd(void)
{
    H.seed ^= H.seed << 13; H.seed ^= H.seed >> 17; H.seed ^= H.seed << 5;
    return H.seed >> 8;
}
static const int frame_time[NHATS] = { 4, 8, 9, 15, 12, 13, 10, 7, 11, 14 };

/* The SNES's throw is in screen pixels (12.4): x from -16 or 272 to a landing 80 to 175, y from 0 to 255 to a landing 96 to
 * 159. Here the same, put on the rink by the view at the throw (x the rink's = the screen's - 128 + the camera, y = Vpos + 112
 * - the screen's; the 16:9 picture's start a side's VIEW_SHIFT further out, so that a hat never pops in at its edge). */
#define NCOLS 12
static void throw_hat(int i)
{
    int d0 = (int)(rnd() & 0x3F);
    d0 = ((d0 + (d0 >> 1) + (d0 & 1)) + 0x50) * 16;                  /* the landing x */
    int d1 = (int)((rnd() & 0x3F) + 0x60) * 16;                      /* the landing y */
    int y0 = (int)((rnd() & 0xFF) * 16);
    int d2 = (int)(rnd() & 0x3F) + 0x78;                            /* the flight, in frames */
    int shift = view_shift() * 16;
    int x0 = (d0 & 0x100) ? 0x1100 + shift : -0x100 - shift;
    int cam = view_cam() * 16, vpos = (int16_t)g.Vpos * 16;
    H.h[i].vy = (int16_t)(-((d1 - y0) / d2));                       /* (the rink's y is up the screen) */
    H.h[i].vx = (int16_t)((d0 - x0) / d2);
    H.h[i].x = (int16_t)(x0 - 128 * 16 + cam);
    H.h[i].y = (int16_t)(vpos + 112 * 16 - y0);
    int q = d2 >> 2;
    H.h[i].z = (int16_t)(q * q * 3);
    int k = (int)((rnd() >> 2) & 3);
    if (k) k--;
    H.h[i].kind = k;                                                /* (0 a cap: half of them; 1 a toque; 2 a cowboy hat) */
    H.h[i].col = (int)(rnd() % NCOLS);
    H.h[i].vz = 0;
    H.h[i].step = 1;
    H.h[i].timer = frame_time[i];
}

static void move(int i)
{
    if (!(H.h[i].vx | H.h[i].vy)) return;
    H.h[i].x = (int16_t)(H.h[i].x + H.h[i].vx);
    H.h[i].y = (int16_t)(H.h[i].y + H.h[i].vy);
    if (H.h[i].z == 0) {                                             /* on the ice: slides, slowing */
        H.h[i].vz = 0;
        H.h[i].timer = 1000;
        if (H.h[i].vx < 0x10 && H.h[i].vx >= -0x10) { H.h[i].vx = H.h[i].vy = 0; return; }
        H.h[i].vx = (int16_t)(H.h[i].vx - (H.h[i].vx >> 4));
        H.h[i].vy = (int16_t)(H.h[i].vy - (H.h[i].vy >> 4));
        return;
    }
    int z = H.h[i].z - (H.h[i].vz >> 2);
    if (z < 0) { H.h[i].z = 0; return; }
    H.h[i].z = (int16_t)z;
    H.h[i].vz = (int16_t)(H.h[i].vz + 6);
}

static void frame(int steps)
{
    if (!H.active || (g.sflags & HI(sfhor)) || (g.sflags2 & HI(sf2replay))) return;
    for (int i = 0; i < NHATS; i++) {
        if (!H.h[i].step) {
            if (rnd() & 0x7C0) continue;                             /* 1 in 32 a frame */
            throw_hat(i);
            continue;
        }
        H.h[i].timer -= steps;
        if (H.h[i].timer < 0) {
            H.h[i].timer += frame_time[i];
            if (++H.h[i].step == 4) H.h[i].step = 1;
        }
        for (int s = 0; s < steps; s++) move(i);
    }
}

/* ---- the instant replay: the hats of each recorded frame ---- */
#define REP_FRAME 0x62
#define REP_END 0xFFFFAF54u
#define REP_N ((REP_END - RAM_BASE) / REP_FRAME)
typedef struct { uint8_t step, kind, col; int16_t x, y, z; } rhat;
static struct { uint8_t active; rhat h[NHATS]; } REP[REP_N];
static int rep_last = -1;

static int rep_slot(uint32_t a) { return a >= RAM_BASE && a < REP_END && (a - RAM_BASE) % REP_FRAME == 0 ? (int)((a - RAM_BASE) / REP_FRAME) : -1; }
static int rep_matches(int slot, int rev)
{
    const struct ReplayFrame *f = RAM_AT(struct ReplayFrame, ram_at(RAM_BASE + (uint32_t)slot * REP_FRAME));
    for (int i = 0; i < 12; i++) {
        uint32_t l = f->obj[i];
        int x = (int)(l & 0x3FF), y = (int)((l >> 10) & 0x3FF);
        if (x & 0x200) x -= 0x400;
        if (y & 0x200) y -= 0x400;
        if (rev) { x = -x; y = -y; }
        if (sortobj(i)->Xpos != x || sortobj(i)->Ypos != y) return 0;
    }
    return 1;
}
static void record(void)
{
    int k = rep_slot(g.recbpr);
    if (k < 0) return;
    REP[k].active = (uint8_t)H.active;
    for (int i = 0; i < NHATS; i++)
        REP[k].h[i] = (rhat){ (uint8_t)H.h[i].step, (uint8_t)H.h[i].kind, (uint8_t)H.h[i].col, H.h[i].x, H.h[i].y, H.h[i].z };
}
/* the replay frame on show (its skaters as RestoreReplayFrame put them), -1 none */
static int replay_slot(void)
{
    int rev = (g.sflags4 & HI(4)) != 0, k = -1;
    if (rep_last >= 0) for (int d = 0; d <= 8 && k < 0; d++)          /* (near the last one first: the replay steps a frame or a few) */
        for (int sg = -1; sg <= 1 && k < 0; sg += 2) { int j = ((rep_last + sg * d) % (int)REP_N + (int)REP_N) % (int)REP_N; if (rep_matches(j, rev)) k = j; }
    for (int j = 0; j < (int)REP_N && k < 0; j++) if (rep_matches(j, rev)) k = j;
    rep_last = k;
    return k;
}

static void hook(int ev, int arg)
{
    if (ev == HAT_START) {
        if (!rule_on()) return;
        memset(H.h, 0, sizeof H.h);
        if (!H.seed) H.seed = 2463534242u;
        H.active = 1;
    } else if (ev == HAT_END) H.active = 0;
    else if (ev == HAT_FRAME) {
        static int demo = -1;
        if (demo < 0) demo = SDL_getenv("HATS_DEMO") != NULL;   /* (testing: the hats from the first frame, as after a home hat trick) */
        if (!rule_on()) H.active = 0;
        else if (demo && !H.active && g.demoflag) hook(HAT_START, 0);
        frame(arg > 0 ? arg : 1);
        if (rule_on() && !(g.sflags2 & HI(sf2replay))) { record(); rep_last = -1; }
    }
}

void hats_start(void) { hat_hook = hook; }
int hats_active(void) { return H.active; }

/* ---- the art ---- */
/* Each hat is a small 3D shape (its own x right, y up, z the way its brim points), turned by its spin step (a third of a
 * turn each), seen from the game's camera (looking down at ELEV) and lit from the upper left. The cartridge's look: one
 * sample a pixel, 3 shades and a darker edge; the PC's (its 256 colour sprites): 4 x 4 samples a pixel, smooth shading, crisp edges. */
#define ELEV 0.55                                                   /* (radians: the view's slope, about 32 degrees: the sprites' own) */
#define SCALE 1.5                                                  /* (pixels a unit: a cap about 9 wide, a cowboy hat 15) */
#define BOXW 22
#define BOXH 20
#define ORGX 11                                                     /* (the hat's middle, on the ice, in its box) */
#define ORGY 13

static const uint8_t cols[NCOLS][2][3] = {                         /* a main colour and a second (a cap's front patch, a toque's stripes) */
    { { 200, 32, 40 }, { 245, 245, 245 } },   /* red, white */
    { { 28, 40, 96 }, { 245, 245, 245 } },    /* navy, white */
    { { 34, 34, 38 }, { 210, 40, 40 } },      /* black, red */
    { { 238, 238, 236 }, { 30, 50, 120 } },   /* white, navy */
    { { 36, 84, 196 }, { 245, 245, 245 } },   /* royal blue, white */
    { { 26, 116, 58 }, { 245, 245, 245 } },   /* green, white */
    { { 140, 142, 148 }, { 30, 30, 34 } },    /* grey, black */
    { { 238, 124, 32 }, { 34, 34, 38 } },     /* orange, black */
    { { 124, 28, 44 }, { 230, 200, 120 } },   /* maroon, gold */
    { { 240, 186, 34 }, { 30, 30, 34 } },     /* gold, black */
    { { 92, 48, 140 }, { 245, 245, 245 } },   /* purple, white */
    { { 22, 130, 140 }, { 30, 30, 34 } },     /* teal, black */
};
static const uint8_t cowboy[4][3] = { { 196, 156, 100 }, { 110, 70, 40 }, { 40, 36, 34 }, { 232, 226, 212 } };

typedef struct { double x, y, z; } v3;
static v3 vsub(v3 a, v3 b) { return (v3){ a.x - b.x, a.y - b.y, a.z - b.z }; }
static double vdot(v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static v3 vnorm(v3 a) { double l = sqrt(vdot(a, a)); return l > 0 ? (v3){ a.x / l, a.y / l, a.z / l } : a; }

/* the nearer hit of a ray (o, d) on the ellipsoid at c with radii r, its part with y >= ymin: t, or -1 */
static double ellipsoid(v3 o, v3 d, v3 c, v3 r, double ymin, v3 *n)
{
    v3 p = vsub(o, c);
    v3 P = { p.x / r.x, p.y / r.y, p.z / r.z }, D = { d.x / r.x, d.y / r.y, d.z / r.z };
    double a = vdot(D, D), b = 2 * vdot(P, D), cc = vdot(P, P) - 1, disc = b * b - 4 * a * cc;
    if (disc < 0) return -1;
    double s = sqrt(disc);
    for (int k = 0; k < 2; k++) {
        double t = (-b + (k ? s : -s)) / (2 * a);
        v3 h = { o.x + d.x * t, o.y + d.y * t, o.z + d.z * t };
        if (h.y < ymin) continue;
        v3 q = vsub(h, c);
        *n = vnorm((v3){ q.x / (r.x * r.x), q.y / (r.y * r.y), q.z / (r.z * r.z) });
        if (k) { n->x = -n->x; n->y = -n->y; n->z = -n->z; }         /* (the inside: seen through the open bottom) */
        return t;
    }
    return -1;
}

/* one sample of hat kind (colour set c) at screen offset (u, v) from its middle on the ice (v up), turned by ang: 1 and its
 * colour and light, or 0 (nothing there) */
static int sample(int kind, int c, double ang, double u, double v, double rgb[3], double *light)
{
    u /= SCALE; v /= SCALE;
    double ce = cos(ELEV), se = sin(ELEV), ca = cos(ang), sa = sin(ang);
    v3 dw = { 0, -se, ce }, ow = { u, v * ce + 20 * se, v * se - 20 * ce };   /* (the ray: down the view's slope, from 20 back) */
    v3 d = { dw.x * ca - dw.z * sa, dw.y, dw.x * sa + dw.z * ca }, o = { ow.x * ca - ow.z * sa, ow.y, ow.x * sa + ow.z * ca };   /* (the hat's own frame) */
    v3 lw = vnorm((v3){ -0.55, 0.75, -0.35 }), L = { lw.x * ca - lw.z * sa, lw.y, lw.x * sa + lw.z * ca };
    double best = 1e9, t;
    v3 n = { 0, 1, 0 }, hn;
    int part = -1;                                                  /* 0 crown, 1 brim, 2 pom-pom */
    v3 crown_r = kind == 1 ? (v3){ 3.1, 3.6, 3.1 } : kind == 2 ? (v3){ 2.5, 3.0, 2.8 } : (v3){ 3.1, 2.7, 3.1 };
    if ((t = ellipsoid(o, d, (v3){ 0, 0, 0 }, crown_r, 0, &hn)) >= 0 && t < best) { best = t; n = hn; part = 0; }
    if (kind == 1 && (t = ellipsoid(o, d, (v3){ 0, 3.8, 0 }, (v3){ 1.3, 1.25, 1.3 }, -10, &hn)) >= 0 && t < best) { best = t; n = hn; part = 2; }
    if (kind != 1 && d.y < 0) {                                      /* the brim: at the ice's level (a cowboy hat's lit as if curled up at the sides) */
        double tb = (0.15 - o.y) / d.y;
        v3 h = { o.x + d.x * tb, 0, o.z + d.z * tb };
        int in = kind == 0 ? h.z > 0 && (h.x * h.x) / (3.1 * 3.1) + (h.z * h.z) / (5.4 * 5.4) <= 1
                           : (h.x * h.x) / (5.3 * 5.3) + (h.z * h.z) / (4.8 * 4.8) <= 1;
        if (in && tb < best) { best = tb; n = kind == 2 ? vnorm((v3){ -0.18 * h.x, 1, 0 }) : (v3){ 0, 1, 0 }; part = 1; }
    }
    if (part < 0) return 0;
    v3 h = { o.x + d.x * best, o.y + d.y * best, o.z + d.z * best };
    const uint8_t *col = cols[c][0], *alt = cols[c][1];
    if (kind == 2) col = cowboy[c & 3];
    const uint8_t *use = col;
    if (kind == 0 && part == 0 && h.z > 1.9 && h.x > -0.9 && h.x < 0.9 && h.y > 0.7 && h.y < 1.7) use = alt;   /* (the cap's front patch) */
    if (kind == 1 && (part == 2 || h.y < 1.2 || (h.y > 2.1 && h.y < 2.7))) use = alt;                       /* (the toque's band, stripe, pom-pom) */
    double dark = 1;
    if (kind == 2 && part == 0 && h.y < 1.0) dark = 0.5;                                                    /* (the cowboy hat's band: its colour, darker) */
    if (kind == 2 && part == 0 && h.y > 2.3 && fabs(h.x) < 0.5) n = vnorm((v3){ n.x, n.y * 0.6, n.z });     /* (its crease) */
    double lam = vdot(n, L);
    *light = 0.48 + 0.72 * (lam > 0 ? lam : 0);
    for (int k = 0; k < 3; k++) rgb[k] = use[k] * dark;
    return 1;
}

/* the hat's picture (BOXW x BOXH, ARGB, premultiplied) */
static void render(int kind, int c, int step, int pc, uint32_t *out)
{
    double ang = (step - 1) * 2.0943951 + 0.5;
    int ss = pc ? 4 : 1;
    for (int py = 0; py < BOXH; py++)
        for (int px = 0; px < BOXW; px++) {
            double acc[3] = { 0, 0, 0 };
            int hits = 0;
            for (int sy = 0; sy < ss; sy++)
                for (int sx = 0; sx < ss; sx++) {
                    double u = px - ORGX + (sx + 0.5) / ss, v = ORGY - (py + (sy + 0.5) / ss), rgb[3], light;
                    if (!sample(kind, c, ang, u, v, rgb, &light)) continue;
                    if (!pc) light = light < 0.75 ? 0.62 : light < 1.0 ? 0.88 : 1.12;   /* (the cartridge's look: 3 shades) */
                    for (int k = 0; k < 3; k++) { double x = rgb[k] * light; acc[k] += x > 255 ? 255 : x; }
                    hits++;
                }
            if (!hits) { out[py * BOXW + px] = 0; continue; }
            if (!pc) {                                              /* (the cartridge's look: a darker edge) */
                int edge = 0;
                for (int e = 0; e < 4 && !edge; e++) {
                    double rgb2[3], l2, u = px - ORGX + 0.5 + (e == 0) - (e == 1), v = ORGY - (py + 0.5 + (e == 2) - (e == 3));
                    edge = !sample(kind, c, ang, u, v, rgb2, &l2);
                }
                if (edge) for (int k = 0; k < 3; k++) acc[k] *= 0.7;
            }
            if (pc && hits * 2 < ss * ss) { out[py * BOXW + px] = 0; continue; }   /* (the PC's look: crisp edges, the shading smooth) */
            uint32_t o = 0xFF000000u;
            for (int k = 0; k < 3; k++) o |= (uint32_t)(acc[k] / hits + 0.5) << (16 - 8 * k);
            out[py * BOXW + px] = o;
        }
}

static uint32_t art[3][NCOLS][3][2][BOXW * BOXH];
static int art_made;
static void make_art(void)
{
    if (art_made) return;
    for (int k = 0; k < 3; k++)
        for (int c = 0; c < NCOLS; c++)
            for (int s = 0; s < 3; s++)
                for (int pc = 0; pc < 2; pc++) render(k, c, s + 1, pc, art[k][c][s][pc]);
    art_made = 1;
}

/* ---- drawing ---- */
static uint32_t over(uint32_t dst, uint32_t src)                   /* src premultiplied over dst */
{
    unsigned a = src >> 24, o = 0xFF000000u;
    for (int k = 0; k < 3; k++) {
        int sh = 16 - 8 * k;
        unsigned d = dst >> sh & 255, s = src >> sh & 255, v = s + d * (255 - a) / 255;
        o |= (v > 255 ? 255 : v) << sh;
    }
    return o;
}
static uint32_t faded(uint32_t c)                                  /* (premultiplied: the fade on the colour, the cover kept) */
{
    unsigned a = c >> 24;
    if (!a) return 0;
    uint32_t full = 0xFF000000u;
    for (int k = 0; k < 3; k++) { int sh = 16 - 8 * k; unsigned v = (c >> sh & 255) * 255 / a; full |= (v > 255 ? 255 : v) << sh; }
    full = pclayers_faded(full);
    uint32_t o = a << 24;
    for (int k = 0; k < 3; k++) { int sh = 16 - 8 * k; o |= ((full >> sh & 255) * a / 255) << sh; }
    return o;
}

/* the shadow: the cartridge's skaters' colour (team palette colour 15), or with Transparent shadows (shadows.c) black at its 30% */
#define SHADOW_A 30
static uint32_t shadow_solid(const struct mdrt_vdp *vdp) { return pclayers_unfaded(vdp, 47); }

typedef struct { int sx, sy, sz, kind, col, step; } shown;

/* where the hats show: as the cartridge's sprites would, the last low sprite (under the skaters, the windows, the boxes and the near
 * boards: pcspr.c's layer masks), and not over the PC's pictures (pclayers_drawn) */
static uint8_t vis[320 * 240];
static int vis_ok;
static const uint8_t *drawn;
static void visible(const shown *s, int w, int h)
{
    int x0 = s->sx - ORGX - 1, y0 = s->sy - s->sz - ORGY - 1, x1 = s->sx + 7, y1 = s->sy + 4;
    if (x1 - x0 < BOXW + 2) x1 = x0 + BOXW + 2;
    if (y1 - y0 < BOXH + 2) y1 = y0 + BOXH + 2;
    vis_ok = w <= 320 && h <= 240 && pclayers_mask_low(x0, y0, x1 - x0, y1 - y0, w, h, vis);
}
static int shows(int x, int y) { return (!vis_ok || vis[y * 320 + x]) && !(drawn && drawn[y * 320 + x]); }

static void draw_shadow(uint32_t *pic, int w, int h, int pitch, const shown *s, uint32_t solid, int see)
{
    double rx = s->kind == 2 ? 5.0 : s->kind == 1 ? 3.2 : 3.6, ry = rx * 0.42;
    double cx = s->sx + (s->kind == 0 ? 0.6 : 0), cy = s->sy + 0.5;
    for (int y = (int)(cy - ry) - 1; y <= (int)(cy + ry) + 1; y++)
        for (int x = (int)(cx - rx) - 1; x <= (int)(cx + rx) + 1; x++) {
            if (x < 0 || x >= w || y < 0 || y >= h) continue;
            double dx = (x + 0.5 - cx) / rx, dy = (y + 0.5 - cy) / ry;
            if (dx * dx + dy * dy > 1) continue;
            if (!shows(x, y)) continue;
            uint32_t *p = &pic[(long)y * pitch + x];
            if (see) *p = over(*p, (uint32_t)(SHADOW_A * 255 / 100) << 24);   /* (black, see-through) */
            else *p = solid;
        }
}

static void draw_hat(uint32_t *pic, int w, int h, int pitch, const shown *s, int pc)
{
    const uint32_t *a = art[s->kind][s->col][s->step - 1][pc];
    int x0 = s->sx - ORGX, y0 = s->sy - s->sz - ORGY;
    for (int y = 0; y < BOXH; y++)
        for (int x = 0; x < BOXW; x++) {
            uint32_t c = a[y * BOXW + x];
            int px = x0 + x, py = y0 + y;
            if (!(c >> 24) || px < 0 || px >= w || py < 0 || py >= h || !shows(px, py)) continue;
            uint32_t *p = &pic[(long)py * pitch + px];
            *p = over(*p, faded(c));
        }
}

void hats_present(const struct mdrt_vdp *vdp, uint32_t *pic, int w, int h, int pitch)
{
    if (!rule_on() || !g.demoflag || !pclayers_rink()) return;
    int replay = (g.sflags2 & HI(sf2replay)) != 0, rev = (g.sflags4 & HI(4)) != 0;
    int active = H.active, k = -1;
    if (replay) { k = replay_slot(); active = k >= 0 && REP[k].active; }
    if (!active) return;
    make_art();
    shown list[NHATS];
    int n = 0;
    int cam = view_cam(), shift = view_shift(), vpos = (int16_t)g.Vpos;
    for (int i = 0; i < NHATS; i++) {
        int step, kind, col, x, y, z;
        if (replay) { const rhat *r = &REP[k].h[i]; step = r->step; kind = r->kind; col = r->col; x = r->x; y = r->y; z = r->z; if (rev) { x = -x; y = -y; } }
        else { step = H.h[i].step; kind = H.h[i].kind; col = H.h[i].col; x = H.h[i].x; y = H.h[i].y; z = H.h[i].z; }
        if (!step) continue;
        shown s = { (x >> 4) - cam + 128 + shift, 112 - ((y >> 4) - vpos), z >> 4, kind, col, step };
        int j = n++;
        while (j > 0 && list[j - 1].sy > s.sy) { list[j] = list[j - 1]; j--; }   /* (the far ones first) */
        list[j] = s;
    }
    int pc = pcspr_on(), see = shadows_on();
    uint32_t solid = pclayers_faded(shadow_solid(vdp));
    const struct mdrt_vdp *shown_vdp = pclayers_vdp();
    pclayers_mask_begin(shown_vdp ? shown_vdp : vdp);
    drawn = pclayers_drawn();
    for (int i = 0; i < n; i++) { visible(&list[i], w, h); draw_shadow(pic, w, h, pitch, &list[i], solid, see); }
    for (int i = 0; i < n; i++) { visible(&list[i], w, h); draw_hat(pic, w, h, pitch, &list[i], pc); }
}

/* testing: a sheet of every hat (kind rows, colour columns, the 3 steps), the cartridge's look then the PC's */
void hats_sheet(uint32_t *out, int w, int h)
{
    make_art();
    for (int i = 0; i < w * h; i++) out[i] = 0xFF000000u | 0xD8E0E8;
    for (int pc = 0; pc < 2; pc++)
        for (int kd = 0; kd < 3; kd++)
            for (int c = 0; c < NCOLS; c++)
                for (int s = 0; s < 3; s++) {
                    int x0 = (c * 3 + s) * BOXW, y0 = (pc * 3 + kd) * BOXH;
                    for (int y = 0; y < BOXH; y++)
                        for (int x = 0; x < BOXW; x++) {
                            uint32_t a = art[kd][c][s][pc][y * BOXW + x];
                            if ((a >> 24) && x0 + x < w && y0 + y < h) out[(y0 + y) * w + x0 + x] = over(out[(y0 + y) * w + x0 + x], a);
                        }
                }
}
