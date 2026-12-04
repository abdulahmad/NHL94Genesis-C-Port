/* Ice effects (Abdul 2026-12-04): three rows of the Game page, off in every preset until he has tried them.
 *
 *  - Ice reflections: the rink's six banks of light starbursts (the arena's lights mirrored in the ice) move slower than the ice
 *    as the camera moves, as a reflection of something above the ice does. Each bank keeps the art's starbursts, their size and
 *    their spread: the whole picture of them slides, nothing is scaled. Parallax: at 5/8 of the ice's speed; Deep: at 3/8. Glow
 *    (Abdul liked the mock-up's soft lights, 2026-12-04): a glowing light with a halo and four thin rays in each starburst's
 *    place instead of the art's, at the game's own pixels.
 *  - Ice line shimmer: the diagonal lines in the ice catch the light as the camera moves (Abdul: the movement makes it change,
 *    a still camera a still glint). Sweep: bands of glare held by the view that the lines pass through; Twinkle: each line
 *    brightens and fades on its own, a spark running along it, by how far the camera has moved; Catch the lights: a line is
 *    bright where the starbursts are.
 *  - Ice wear: through a period the skaters' blades scratch the ice (Skate marks, from where each one skates), hard stops and
 *    turns throw snow (Snow), or both; the reflections and the lines dull as the ice wears (by the period's clock, and more
 *    where it is worn). A new period starts on clean ice (the Zamboni has been round).
 *
 * All of it at the game's own pixels (Abdul: an effect's pixel is one of the game's), over the ice and everything painted in it
 * (the lines, the crease, the centre ice, the full-colour one too), under the players, the puck, the nets, the boards and the
 * overlays. Done on the finished picture, as White ice and Transparent shadows are: the VDP is drawn again with only plane B
 * (the rink) to find each pixel's ice, so the game itself never changes. The rink's lights and its shape in plane B's
 * coordinates (x from plane B's horizontal scroll, y from its vertical scroll: the same for the wide view and the 4:3 one)
 * were measured from the game's own rink; a starburst not where the table says (another rink) turns the reflections off. */
#include "icefx.h"
#include "../src/game.h"
#include "pcspr.h"
#include "whiteice.h"
#include "shadows.h"
#include "wide.h"
#include <mdrt/vdp.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static volatile int glare, shimmer, wear;
void icefx_set_glare(int v) { __atomic_store_n(&glare, v >= 0 && v < ICEFX_GLARE_N ? v : 0, __ATOMIC_RELAXED); }
void icefx_set_shimmer(int v) { __atomic_store_n(&shimmer, v >= 0 && v < ICEFX_SHIMMER_N ? v : 0, __ATOMIC_RELAXED); }
void icefx_set_wear(int v) { __atomic_store_n(&wear, v >= 0 && v < ICEFX_WEAR_N ? v : 0, __ATOMIC_RELAXED); }

#define ICE    0xFF88EEEEu              /* the cartridge's ice, its sheen (the diagonal lines, the starbursts) and the starbursts' */
#define SHEEN  0xFFCCEEEEu              /* centres (whiteice.c) */
#define BRIGHT 0xFFEEEEEEu
#define WHITE_ICE 0xFFDAE1E8u           /* the same with White ice on (whiteice.c) */
#define WHITE_SHEEN 0xFFEEF3F8u
enum { C_OTHER, C_ICE, C_SHEEN, C_BRIGHT };

/* the starbursts: 4 columns by 12 rows (3 banks of 4 rows a side), their centres in plane B's coordinates; the row at 115 is on
 * the centre red line, which the art draws over them */
static const int16_t STAR_X[4] = { 108, 132, 252, 276 };
static const int16_t STAR_Y[12] = { -45, -29, -13, 3, 83, 99, 115, 131, 211, 227, 243, 259 };
#define NSTARS 48
#define RED_ROW 115
#define GLOW_R 12                       /* (Glow: its light's reach round its centre) */
#define BOX 10                          /* a starburst's picture: within 21 x 21 round its centre (in_star: its shape) */
#define CENTRE_X 192                    /* the rink's middle across (between its x 60 and 323) */
#define REF_VS (-48)                    /* the opening face off's vertical scroll: the reflections where the art has them there */

/* the ice's shape in plane B's coordinates: x 60 to 323, y -183 to 408; the far corners round (radius 77), the near ones less (60) */
static int rink_span(int y, int *l, int *r)
{
    if (y < -183 || y > 408) return 0;
    int cy, rad;
    if (y < -183 + 77) cy = -183 + 77, rad = 77;
    else if (y > 408 - 60) cy = 408 - 60, rad = 60;
    else { *l = 60; *r = 323; return 1; }
    int dy = y - cy;
    int dx = (int)sqrtf((float)(rad * rad - dy * dy));
    *l = 60 + rad - dx;
    *r = 323 - rad + dx;
    return *l <= *r;
}

/* (a game's rink up, its overhead view: as White ice's, not the side view, not a reverse angle replay) */
static volatile int fade_rink;
void icefx_fade_rink(int v) { fade_rink = v != 0; }
static int rink_up(void)
{
    return g.demoflag && ((g.disflags & HI(dfok)) || pclayers_held() || (g.sflags & HI(sfpz)) || (fade_rink && !(g.gmode & (1 << gmhl))))
        && (g.disflags & HI(df32c))
        && !(g.sflags & HI(sfhor));
}

static int hscroll_b(const mdrt_vdp *v, int line)
{
    uint32_t ht = (uint32_t)(v->s.reg[13] & 0x3F) << 10;
    int mode = v->s.reg[11] & 3, l = mode == 3 ? line : mode == 2 ? (line & ~7) : 0;
    uint32_t o = (ht + (uint32_t)l * 4 + 2) & 0xFFFF;
    int hs = (v->s.vram[o] << 8 | v->s.vram[(o + 1) & 0xFFFF]) & 0x3FF;
    return hs >= 512 ? hs - 1024 : hs;
}

static uint16_t idx_colour(int i) { return (uint16_t)((i & 7) << 1 | (i >> 3 & 7) << 5); }   /* (as shadows.c: a pixel's colour entry) */
static int idx_of(uint16_t c) { return (c >> 1 & 7) | (c >> 5 & 7) << 3; }

static uint32_t blend(uint32_t a, uint32_t b, int t)                /* a to b by t / 256 */
{
    if (t <= 0) return a;
    if (t >= 256) return b;
    int r = (int)(a >> 16 & 255) + (((int)(b >> 16 & 255) - (int)(a >> 16 & 255)) * t >> 8);
    int gg = (int)(a >> 8 & 255) + (((int)(b >> 8 & 255) - (int)(a >> 8 & 255)) * t >> 8);
    int bb = (int)(a & 255) + (((int)(b & 255) - (int)(a & 255)) * t >> 8);
    return 0xFF000000u | (uint32_t)r << 16 | (uint32_t)gg << 8 | (uint32_t)bb;
}

static uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16; return x; }

/* ---- the wear: in plane B's coordinates (x & 511, y + 300), kept through a period ---- */
#define WW 512
#define WH 1024
#define WY0 300
static uint8_t marks[WH][WW], snow[WH][WW];
static int worn, last_gsp = -999, last_clock = -1;
static struct { int x, y, vx, vy, ok, side; } feet[12];
static uint32_t rnd = 0x1234567u;
static uint32_t rand32(void) { rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; return rnd; }

static void wear_clear(void)
{
    if (worn) { memset(marks, 0, sizeof marks); memset(snow, 0, sizeof snow); }
    worn = 0;
    for (int i = 0; i < 12; i++) feet[i].ok = 0;
}

static void add(uint8_t (*m)[WW], int x, int y, int n)
{
    int by = y + WY0, l, r;
    if (by < 0 || by >= WH || !rink_span(y, &l, &r) || x < l || x > r) return;
    int v = m[by][x & (WW - 1)] + n;
    m[by][x & (WW - 1)] = (uint8_t)(v > 255 ? 255 : v);
    worn = 1;
}

/* one game frame of skating: each skater's blades scratch from where he was to where he is; a sharp change of speed throws snow */
static void wear_step(int mk, int sn)
{
    int len = (int16_t)g.PerTimeTotal > 0 ? (int16_t)g.PerTimeTotal : 300;
    int inc = 12 * 1200 / len;                         /* (as much wear in a short period as in a 20 minute one) */
    if (inc < 8) inc = 8;
    if (inc > 120) inc = 120;
    for (int i = 0; i < 12; i++) {
        const struct SortObj *o = sortobj(i);
        int x = o->Xpos + CENTRE_X, y = 112 - o->Ypos;   /* (the game's rink: x right, y up from centre ice) */
        if (o->Zpos < 0) { feet[i].ok = 0; continue; }
        if (!feet[i].ok) { feet[i].x = x; feet[i].y = y; feet[i].vx = feet[i].vy = 0; feet[i].ok = 1; continue; }
        int dx = x - feet[i].x, dy = y - feet[i].y;
        if (dx * dx + dy * dy > 100) { feet[i].x = x; feet[i].y = y; feet[i].vx = feet[i].vy = 0; continue; }   /* (put somewhere: a face off) */
        int moved = dx || dy;
        if (mk && moved) {
            int n = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
            if (((int)g.gameclock + i * 7) % 3 == 0) feet[i].side ^= 1;   /* (stride to stride the blade a pixel to the other side) */
            int ox = abs(dy) > abs(dx) ? (feet[i].side ? 1 : -1) : 0, oy = ox ? 0 : (feet[i].side ? 1 : -1);
            for (int s = 1; s <= n; s++)
                add(marks, feet[i].x + dx * s / n + ox, feet[i].y + dy * s / n + oy, inc);
        }
        int ax = dx - feet[i].vx, ay = dy - feet[i].vy;
        if (sn && (ax * ax + ay * ay >= 2 || (moved && rand32() % 8 == 0))) {   /* (a stop or a turn: a spray ahead of him) */
            int k = ax * ax + ay * ay >= 2 ? 10 : 1;
            for (int s = 0; s < k; s++) {
                int sx = x + feet[i].vx * (int)(rand32() % 3) + (int)(rand32() % 7) - 3;
                int sy = y + feet[i].vy * (int)(rand32() % 3) + (int)(rand32() % 7) - 3;
                add(snow, sx, sy, inc * 3 / 2);
            }
        }
        feet[i].vx = dx; feet[i].vy = dy;
        feet[i].x = x; feet[i].y = y;
    }
}

/* ---- the picture ---- */
/* a starburst's pixels (the art's): its middle, its long ray down-left to up-right (9 pixels each way) and its short one across; not
 * the next ones' rays, which reach into the square round it (the tips past a 17 x 17 square stayed as dots, and two pixels beside its
 * middle, Abdul 2026-12-04) */
static int in_star(int tx, int ty)
{
    int m = abs(tx) > abs(ty) ? abs(tx) : abs(ty);
    return m <= 5 || (abs(tx + ty) <= 1 && m <= BOX) || (abs(tx - ty) <= 1 && m <= 6);
}
static uint8_t tmpl[2 * BOX + 1][2 * BOX + 1];   /* a starburst: C_SHEEN / C_BRIGHT, learned from the rink */
static int learned, valid = 1, tmpl_rev;
#define TMPL(tx, ty) (rev != tmpl_rev ? tmpl[BOX - (ty)][BOX - (tx)] : tmpl[(ty) + BOX][(tx) + BOX])   /* (turned round in the reverse angle) */
static float travel;                    /* (how far the camera has moved, in pixels: the shimmer changes as it moves, Abdul 2026-12-04) */
static int last_vs = 1 << 20, last_hb;
/* (icefx_present's frame, for icefx_sides: the 16:9 picture's sides drawn past the screen after it, wide.c) */
static struct {
    int on, gl, sh, we, lights, glow, dull_all, vs, w, h;
    int gx[NSTARS], gy[NSTARS];
    int16_t hs[240];
    uint8_t cls[64];
    uint32_t ice_o, sheen_o, white_o, snow_o, groove_o;
} FX;
static int drew;                                   /* (the last picture: 1 over the rink, 2 the reflections in the starbursts' place) */
int icefx_drew(void) { return drew; }
/* the reverse angle replay (sflags4 bit 4): its rink map is the rink turned round, the starbursts' lattice where it was (it is the same
 * both ways round); the wear, kept the right way round, is read at the turned place */
static int rev;
#define REV_X 384                                  /* (rx: 192 the rink's middle across) */
#define REV_Y 224                                  /* (ry: 112 the red line) */
static void wear_xy(int *rx, int *ry) { if (rev) { *rx = REV_X - *rx; *ry = REV_Y - *ry; } }
static int span_at(int ry, int *l, int *r)          /* (rink_span on the screen's map, the reverse angle's turned round) */
{
    if (!rev) return rink_span(ry, l, r);
    int a = 0, b = -1, any = rink_span(REV_Y - ry, &a, &b);
    *l = REV_X - b; *r = REV_X - a;
    return any;
}
static int worn_at(int rx, int ry)
{
    wear_xy(&rx, &ry);
    return ry + WY0 >= 0 && ry + WY0 < WH ? marks[ry + WY0][rx & (WW - 1)] + snow[ry + WY0][rx & (WW - 1)] : 0;
}
/* the wear at one pixel (rx, ry plane B's): a painted marking scuffed and frosted, a scratch, its groove's edge, the snow */
static uint32_t wear_px(uint32_t p, int c, int rx, int ry, int dull_all, uint32_t ice_o, uint32_t white_o, uint32_t groove_o, uint32_t snow_o)
{
    wear_xy(&rx, &ry);
    if (ry + WY0 < 1 || ry + WY0 >= WH - 1) return p;
    int wx = rx & (WW - 1), wy = ry + WY0, upy = rev ? wy + 1 : wy - 1;   /* (the groove's edge: on the scratch's upper side on the screen) */
    int m = marks[wy][wx], up = marks[upy][wx], sw = snow[wy][wx];
    if (c == C_OTHER) {                                /* (a painted marking: the lines, the circles, the crease, the logos: scuffed and
                                                        * frosted where it is skated over, a little all over as the period goes; Abdul 2026-12-04) */
        int near = 0;
        for (int dy = -2; dy <= 2; dy++) {
            int yy = wy + dy;
            if (yy < 0 || yy >= WH) continue;
            for (int dx = -2; dx <= 2; dx++) near += marks[yy][(wx + dx) & (WW - 1)] + snow[yy][(wx + dx) & (WW - 1)];
        }
        int t = (256 - dull_all) * 40 / 154 + (near > 1600 ? 1600 : near) * 100 / 1600;
        if (t) p = blend(p, blend(ice_o, white_o, 96), t);
    }
    if (m) p = blend(p, white_o, (m > 200 ? 200 : m) * 120 / 200);   /* (a scratch: lighter) */
    else if (up) p = blend(p, groove_o, (up > 200 ? 200 : up) * 110 / 200);   /* (its groove's edge) */
    if (sw && (int)(hash32((uint32_t)(wx * 1031 + wy * 7919)) & 255) < sw)   /* (snow: speckles, thicker where more is thrown) */
        p = blend(p, snow_o, 170);
    return p;
}

/* Glow's light round one: its middle, a wide soft light and the two diagonal rays, at the game's pixels (256 the art's white) */
static const uint16_t (*glow_sprite(void))[2 * GLOW_R + 1]
{
    static uint16_t spr[2 * GLOW_R + 1][2 * GLOW_R + 1];
    static int made;
    if (!made) {
        for (int ty = -GLOW_R; ty <= GLOW_R; ty++)
            for (int tx = -GLOW_R; tx <= GLOW_R; tx++) {
                float d2 = (float)(tx * tx + ty * ty), u = (float)(tx + ty) * 0.7071f, vv = (float)(tx - ty) * 0.7071f;
                /* (the rays as the art's: the one down-left to up-right long, the other short; Abdul 2026-12-04: half way between even rays and the art's lengths) */
                float al = expf(-d2 / (2.0f * 1.6f * 1.6f)) + 0.45f * expf(-d2 / (2.0f * 5.0f * 5.0f))
                        + 0.85f * (1.17f * expf(-u * u / (2.0f * 0.5f * 0.5f)) * expf(-fabsf(vv) / 9.0f) + expf(-vv * vv / (2.0f * 0.5f * 0.5f)) * expf(-fabsf(u) / 4.0f));
                al *= 0.72f;
                spr[ty + GLOW_R][tx + GLOW_R] = (uint16_t)(al > 1.4f ? 358 : al * 256.0f);
            }
        made = 1;
    }
    return (const uint16_t (*)[2 * GLOW_R + 1])spr;
}

/* a line's pixel (x, y on the screen, rx, ry plane B's): how bright its glint is, 1 the art's own sheen */
static float line_gain(int sh, int x, int y, int rx, int ry, int vs, int hsy, const int *gx, const int *gy)
{
    float gain = 1.0f;
    if (sh == ICEFX_SHIMMER_SWEEP) {           /* (bands of light held by the view, as a glare is: the lines glint as the camera carries them through, the bands
                                                * drifting against the ice's way at 3/4 of its speed; a still camera, a still glint) */
        int u = x + y - (int)floorf(0.75f * (float)(vs - hsy));
        int d = ((u % 300) + 300) % 300;
        if (d > 150) d -= 300;
        gain = 0.8f + 1.3f * expf(-(float)(d * d) / (22.0f * 22.0f));
    } else if (sh == ICEFX_SHIMMER_TWINKLE) {   /* (each line, x + y the same along it: its own phase and speed; a spark along it; all by the camera's moves) */
        uint32_t hh = hash32((uint32_t)(rx + ry + 4096));
        float ph = (float)(hh & 1023) / 1024.0f * 6.2832f, sp = 0.6f + (float)(hh >> 10 & 1023) / 1024.0f;
        float tw = 0.5f + 0.5f * sinf(ph + travel * 0.09f * sp);
        gain = 0.35f + 1.6f * tw * tw * tw;
        int along = ((rx - ry) / 2 + (int)(hh >> 20 & 63) + (int)(travel * 0.6f * sp)) % 48;
        if (along < 0) along += 48;
        if (along == 0) gain = 2.2f;
    } else {                                   /* (bright where the starbursts are, darker away from them) */
        int best = 1 << 30;
        for (int s = 0; s < NSTARS; s++) {
            int dx = x - gx[s], dy = y - gy[s], d2 = dx * dx + dy * dy;
            if (d2 < best) best = d2;
        }
        gain = 0.5f + 1.6f * expf(-(float)best / (2.0f * 16.0f * 16.0f));
    }
    return gain;
}

/* Patches: how much of a line shows at screen pixel x, y (0 gone, 1 the art's, up to 1.6 glowing), soft patches that drift at half the
 * ice's speed as the camera moves (Abdul 2026-12-04: the lines come and go; the art's lines, a little anti-aliased) */
static float patch_v(int x, int y, int hb, int vs)
{
    float px = (float)x + 0.5f * (float)hb, py = (float)y + 0.5f * (float)vs;
    float n = sinf(px * 0.071f + 1.3f) * sinf(py * 0.083f + 0.4f) + 0.6f * sinf((px + py) * 0.047f + 2.1f) * sinf((px - py) * 0.039f);
    float v = n < 0.2f ? 0.0f : (n - 0.2f) * 1.4f;
    return v > 1.6f ? 1.6f : v;
}
#define PATCH_AA 0.3f                              /* (a line's colour on the pixels beside it: its anti-aliasing) */

void icefx_present(const mdrt_vdp *vdp, uint32_t *pic, int w, int h, int pitch)
{
    int gl = __atomic_load_n(&glare, __ATOMIC_RELAXED), sh = __atomic_load_n(&shimmer, __ATOMIC_RELAXED);
    int we = __atomic_load_n(&wear, __ATOMIC_RELAXED);
    drew = 0;
    FX.on = 0;
    if (!gl && !sh && !we) return;
    if (!g.demoflag) { wear_clear(); last_gsp = -999; }
    if (w > 320 || h > 240 || !rink_up() || !(vdp->s.reg[1] & 0x40) || (vdp->s.reg[11] & 4)) return;
    rev = (g.sflags4 & HI(4)) != 0;
    {
        unsigned lit = 0;                              /* (a fade's black: nothing of ours either) */
        for (int k = 0; k < 64; k++) lit |= vdp->s.cram[k] & 0xEEE;
        if (!lit) return;
    }

    /* the wear: a new period, a clock put back (a new game) starts clean; then a game frame's skating */
    int gsp = (int16_t)g.gsp, clock = (int16_t)g.gameclock;
    if (gsp != last_gsp || clock > last_clock + 2) wear_clear();
    last_gsp = gsp; last_clock = clock;
    int mk = we == ICEFX_WEAR_MARKS || we == ICEFX_WEAR_BOTH, sn = we == ICEFX_WEAR_SNOW || we == ICEFX_WEAR_BOTH;
    if (we && !pclayers_held() && !(g.sflags & HI(sfpz)) && !(g.sflags2 & HI(sf2replay))) wear_step(mk, sn);
    int dull_all = 256;                                /* (the period's wear: the reflections and the lines at 40% at its end) */
    if (we && (int16_t)g.PerTimeTotal > 0) {
        int left = clock < 0 ? 0 : clock > (int16_t)g.PerTimeTotal ? (int16_t)g.PerTimeTotal : clock;
        dull_all = 256 - 154 * ((int16_t)g.PerTimeTotal - left) / (int16_t)g.PerTimeTotal;
    }

    /* what is the ice: the VDP drawn as it is (A), and with plane B alone (B: plane A made a copy of it, no sprites, no window) */
    const mdrt_vdp *v0 = pclayers_vdp();               /* (the PC's skaters on: the VDP without the cartridge's sprites they replace) */
    if (!v0) v0 = vdp;
    static mdrt_vdp a, b;
    static uint16_t A[320 * 240], B[320 * 240];
    a = *v0;
    memcpy(a.s.cram, vdp->s.cram, sizeof a.s.cram);
    for (int i = 0; i < 64; i++) a.s.cram[i] = idx_colour(i);
    b = a;
    unsigned sat = (unsigned)(mdrt_vdp_reg(&b, 5) & (mdrt_vdp_width(&b) == 320 ? 0x7E : 0x7F)) << 9;
    b.s.vram[sat & 0xFFFF] = b.s.vram[(sat + 1) & 0xFFFF] = b.s.vram[(sat + 3) & 0xFFFF] = 0;   /* (the first sprite off the top, the list ended) */
    b.sat[0] = b.sat[1] = b.sat[3] = 0;
    b.s.reg[2] = (uint8_t)(((uint32_t)(b.s.reg[4] & 7) << 13 >> 10) & 0x38);   /* (plane A's map: plane B's) */
    b.s.reg[17] = b.s.reg[18] = 0;                                              /* (no window) */
    {
        uint32_t ht = (uint32_t)(b.s.reg[13] & 0x3F) << 10;
        for (int l = 0; l < 240; l++) {
            uint32_t o = (ht + (uint32_t)l * 4) & 0xFFFF;
            b.s.vram[o] = b.s.vram[(o + 2) & 0xFFFF];
            b.s.vram[(o + 1) & 0xFFFF] = b.s.vram[(o + 3) & 0xFFFF];
        }
        for (int k = 0; k < 20; k++) b.s.vsram[k * 2] = b.s.vsram[k * 2 + 1];
    }
    mdrt_vdp_render(&a, A, 320);
    mdrt_vdp_render(&b, B, 320);
    const uint8_t *drawn = pclayers_drawn();

    /* each colour entry's part of the ice, by its colour without the game's fade (pclayers_unfaded: the colours a fade comes from or
     * goes to); a fade's colours not known there, by the entries they were in last. Every colour drawn is then faded as the picture is
     * (pclayers_faded): the reflections, the lines' shimmer and the wear dim with it, none brighter (Abdul 2026-12-04: they stayed bright) */
    static uint8_t lcls[64];
    static int lknown;
    if (!g.demoflag) lknown = 0;
    uint8_t cls[64];
    int found = 0;
    for (int k = 0; k < 64; k++) {
        uint32_t c = pclayers_unfaded(vdp, k);
        cls[k] = c == ICE || c == WHITE_ICE ? C_ICE : c == SHEEN || c == WHITE_SHEEN ? C_SHEEN : c == BRIGHT ? C_BRIGHT : C_OTHER;
        found |= cls[k] == C_ICE;
    }
    if (found) { memcpy(lcls, cls, sizeof lcls); lknown = 1; }
    else if (lknown) memcpy(cls, lcls, sizeof cls);
    else return;
    uint32_t ice_o = whiteice_rgb(ICE), sheen_o = whiteice_rgb(SHEEN), white_o = whiteice_on() ? 0xFFFFFFFFu : BRIGHT;
    if (ice_o == ICE && whiteice_on()) ice_o = WHITE_ICE, sheen_o = WHITE_SHEEN;   /* (white ice: whiteice_rgb answers only while its rink is up) */
    uint32_t snow_o = 0xFFF0F2F5u, groove_o = blend(ice_o, 0xFF000000u, 30);
    ice_o = pclayers_faded(ice_o); sheen_o = pclayers_faded(sheen_o); white_o = pclayers_faded(white_o);
    snow_o = pclayers_faded(snow_o); groove_o = pclayers_faded(groove_o);

    int vs = b.s.vsram[1] & 0x7FF;
    if (vs >= 1024) vs -= 2048;
    static int16_t hs[240];
    for (int y = 0; y < h; y++) hs[y] = (int16_t)hscroll_b(vdp, y);
    {
        int dv = vs - last_vs, dh = hs[h / 2] - last_hb;
        if (last_vs != 1 << 20 && abs(dv) + abs(dh) < 40) travel += sqrtf((float)(dv * dv + dh * dh));   /* (a cut, a new view: not a move) */
        last_vs = vs; last_hb = hs[h / 2];
    }
    /* each pixel: 1 the ice (or a marking in it) showing, nothing in front */
    static uint8_t ice[320 * 240], cl[320 * 240], box[320 * 240];
    const uint8_t *sm = shadows_mask();                /* (Transparent shadows: their pixels, darkened after us; the shade blocks the light) */
    for (int y = 0; y < h; y++) {
        int l, r, any = span_at(y + vs, &l, &r);
        for (int x = 0; x < w; x++) {
            int i = y * 320 + x, rx = x - hs[y];
            cl[i] = cls[idx_of(B[i]) & 63];
            box[i] = 0;
            ice[i] = any && rx >= l && rx <= r && A[i] == B[i] && !(drawn && drawn[i]);
            if (any && rx >= l && rx <= r && sm && sm[i]) ice[i] = 2;   /* (under a see-through shadow: the ice still, in the shade) */
        }
    }

    /* the starbursts where the art has them: checked (another rink: no reflections), learned (their picture), marked (not lines) */
    int ok = 0, bad = 0;
    for (int s = 0; s < NSTARS; s++) {
        int sy = STAR_Y[s / 4] - vs;
        if (sy < -BOX || sy >= h + BOX) continue;
        int sx = STAR_X[s % 4] + hs[sy < 0 ? 0 : sy >= h ? h - 1 : sy];
        for (int ty = -BOX; ty <= BOX; ty++)
            for (int tx = -BOX; tx <= BOX; tx++) {
                int px = sx + tx, py = sy + ty;
                if (px >= 0 && px < w && py >= 0 && py < h && in_star(tx, ty)) box[py * 320 + px] = 1;
            }
        if (STAR_Y[s / 4] == RED_ROW || sx < 0 || sx >= w || sy < 0 || sy >= h || ice[sy * 320 + sx] != 1) continue;
        if (cl[sy * 320 + sx] == C_BRIGHT) ok++; else bad++;
        if (!learned && cl[sy * 320 + sx] == C_BRIGHT && sx - BOX >= 0 && sx + BOX < w && sy - BOX >= 0 && sy + BOX < h) {
            int clear = 1;
            for (int ty = -BOX; ty <= BOX && clear; ty++)
                for (int tx = -BOX; tx <= BOX; tx++) if (in_star(tx, ty) && ice[(sy + ty) * 320 + sx + tx] != 1) { clear = 0; break; }
            if (clear) {
                int n = 0;
                for (int ty = -BOX; ty <= BOX; ty++)
                    for (int tx = -BOX; tx <= BOX; tx++) {
                        int c = in_star(tx, ty) ? cl[(sy + ty) * 320 + sx + tx] : C_OTHER;
                        tmpl[ty + BOX][tx + BOX] = (uint8_t)(c == C_SHEEN || c == C_BRIGHT ? c : 0);
                        n += c == C_SHEEN || c == C_BRIGHT;
                    }
                learned = n >= 24;
                tmpl_rev = rev;                         /* (a whole starburst: its 60 odd pixels) */
            }
        }
    }
    if (ok) valid = 1;
    else if (bad) valid = 0;
    int lights = gl && valid && learned;
    drew = 1 | (lights ? 2 : 0);

    /* the wear's dulling where each pixel is worn */
    #define WORN(rx, ry) worn_at(rx, ry)

    /* the starbursts away: the ice under them (the red line, drawn over them, stays) */
    if (lights)
        for (int i = 0; i < 320 * h; i++)
            if (box[i] && ice[i] && (cl[i] == C_SHEEN || cl[i] == C_BRIGHT) && (i % 320) < w) pic[(long)(i / 320) * pitch + i % 320] = ice_o;

    /* where the reflections are this picture: the art's place moved by the camera at k / 16 of the ice's speed */
    int gx[NSTARS], gy[NSTARS];
    int k16 = gl == ICEFX_GLARE_DEEP || gl == ICEFX_GLARE_GLOW_DEEP ? 6 : 10, ref_h = w / 2 - CENTRE_X;
    for (int s = 0; s < NSTARS; s++) {
        int hb = hs[h / 2];
        int offx = (int)floorf(((float)k16 * (float)hb + (float)(16 - k16) * (float)ref_h) / 16.0f + 0.5f);
        int offy = (int)floorf(((float)k16 * (float)vs + (float)(16 - k16) * (float)REF_VS) / 16.0f + 0.5f);
        if (!lights) offx = hb, offy = vs;
        gx[s] = STAR_X[s % 4] + offx;
        gy[s] = STAR_Y[s / 4] - offy;
    }

    /* the wear: marks and snow, at their pixels in plane B's coordinates */
    if (we && worn)
        for (int y = 0; y < h; y++) {
            int ry = y + vs;
            for (int x = 0; x < w; x++) {
                int i = y * 320 + x;
                if (!ice[i]) continue;
                uint32_t *p = &pic[(long)y * pitch + x];
                *p = wear_px(*p, cl[i], x - hs[y], ry, dull_all, ice_o, white_o, groove_o, snow_o);
            }
        }

    /* Patches: the art's lines faded, shown or glowing by place, the ice (or the boards' shadow) under them where they fade, and their
     * colour a little on the pixels beside them */
    if (sh == ICEFX_SHIMMER_PATCHES) {
        static float aa[320 * 240];
        static uint32_t ac[320 * 240];
        static uint8_t isl[320 * 240];
        memset(aa, 0, sizeof aa);
        int hb0 = hs[h / 2];
        for (int i = 0; i < 320 * h; i++) isl[i] = ice[i] && cl[i] == C_SHEEN && !box[i];
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int i = y * 320 + x;
                if (!isl[i]) continue;
                uint32_t *p = &pic[(long)y * pitch + x], orig = *p, bg = ice_o;   /* (under the line: the colour beside it, the boards' shadow at the edge) */
                if (x + 1 < w && ice[i + 1] && !isl[i + 1]) bg = p[1];
                else if (x > 0 && ice[i - 1] && !isl[i - 1]) bg = p[-1];
                float v = patch_v(x, y, hb0, vs);
                if (we) { int wv = WORN(x - hs[y], y + vs); v *= 0.4f + 0.6f * (float)dull_all / 256.0f * (float)(320 - (wv > 320 ? 320 : wv)) / 320.0f; }
                if (ice[i] == 2 && v > 1.0f) v = 1.0f;     /* (in a shadow: no glow) */
                uint32_t c = v <= 1.0f ? blend(bg, orig, (int)(v * 256.0f)) : blend(orig, white_o, (int)((v - 1.0f) * 0.6f * 256.0f));
                *p = c;
                float av = (v > 1.0f ? 1.0f : v) * PATCH_AA;
                static const int ox[4] = { 1, -1, 0, 0 }, oy[4] = { 0, 0, 1, -1 };
                for (int k = 0; k < 4; k++) {
                    int xx = x + ox[k], yy = y + oy[k];
                    if (xx < 0 || xx >= w || yy < 0 || yy >= h) continue;
                    int j = yy * 320 + xx;
                    if (ice[j] && !isl[j] && av > aa[j]) { aa[j] = av; ac[j] = c; }
                }
            }
        for (int i = 0; i < 320 * h; i++) {
            if (isl[i] || aa[i] <= 0.003f || (i % 320) >= w) continue;
            uint32_t *p = &pic[(long)(i / 320) * pitch + i % 320];
            *p = blend(*p, ac[i], (int)(aa[i] * 256.0f));
        }
    }
    else
    /* the lines: their pixels outside the starbursts */
    if (sh)
        for (int y = 0; y < h; y++) {
            int ry = y + vs;
            for (int x = 0; x < w; x++) {
                int i = y * 320 + x;
                if (!ice[i] || cl[i] != C_SHEEN || box[i]) continue;
                int rx = x - hs[y];
                float gain = line_gain(sh, x, y, rx, ry, vs, hs[y], gx, gy);
                int dull = dull_all;
                if (we) { int wv = WORN(rx, ry); dull = dull * (320 - (wv > 320 ? 320 : wv)) / 320; }
                if (ice[i] == 2 && gain > 1.0f) gain = 1.0f + (gain - 1.0f) * 0.25f;   /* (in a shadow: the light that makes the glint is blocked) */
                gain = 1.0f + (gain - 1.0f) * (float)dull / 256.0f;
                if (we) gain *= 0.4f + 0.6f * (float)dull / 256.0f;   /* (and the lines themselves fade into the worn ice) */
                uint32_t c = gain < 1.0f ? blend(ice_o, sheen_o, (int)(gain * 256.0f)) : blend(sheen_o, white_o, (int)((gain - 1.0f) * 256.0f));
                pic[(long)y * pitch + x] = c;
            }
        }
    else if (we && dull_all < 256)                     /* (the lines dull with the wear, shimmer or not) */
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int i = y * 320 + x;
                if (!ice[i] || cl[i] != C_SHEEN || box[i]) continue;
                int wv = WORN(x - hs[y], y + vs), dull = dull_all * (320 - (wv > 320 ? 320 : wv)) / 320;
                pic[(long)y * pitch + x] = blend(ice_o, sheen_o, 102 + 154 * dull / 256);
            }

    /* Glow: a soft light at each one's place, its pixels' light added where two meet, then over the ice in one go */
    int glow = gl == ICEFX_GLARE_GLOW || gl == ICEFX_GLARE_GLOW_DEEP;
    if (lights && glow) {
        static uint16_t acc[320 * 240];
        const uint16_t (*spr)[2 * GLOW_R + 1] = glow_sprite();
        memset(acc, 0, sizeof acc);
        for (int s = 0; s < NSTARS; s++)
            for (int ty = -GLOW_R; ty <= GLOW_R; ty++) {
                int y = gy[s] + ty;
                if (y < 0 || y >= h) continue;
                for (int tx = -GLOW_R; tx <= GLOW_R; tx++) {
                    int x = gx[s] + tx;
                    if (x >= 0 && x < w) acc[y * 320 + x] = (uint16_t)(acc[y * 320 + x] + spr[ty + GLOW_R][tx + GLOW_R]);
                }
            }
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int i = y * 320 + x, t = acc[i];
                if (!t || !ice[i]) continue;
                if (t > 236) t = 236;
                if (ice[i] == 2) t = t * 3 / 10;          /* (in a shadow: the light mostly blocked) */
                if (we) {
                    int wv = WORN(x - hs[y], y + vs);
                    t = t * dull_all / 256 * (320 - (wv > 320 ? 320 : wv)) / 320;
                }
                uint32_t *p = &pic[(long)y * pitch + x];
                *p = blend(*p, white_o, t);
            }
    }
    /* the reflections: the learned starburst at each light's place, over the ice and its markings, at the game's pixels */
    else if (lights)
        for (int s = 0; s < NSTARS; s++)
            for (int ty = -BOX; ty <= BOX; ty++) {
                int y = gy[s] + ty;
                if (y < 0 || y >= h) continue;
                for (int tx = -BOX; tx <= BOX; tx++) {
                    int c = TMPL(tx, ty), x = gx[s] + tx;
                    if (!c || x < 0 || x >= w || !ice[y * 320 + x]) continue;
                    int t = c == C_BRIGHT ? 256 : 140;
                    if (ice[y * 320 + x] == 2) t = t * 3 / 10;   /* (in a shadow: the reflected light mostly blocked, a trace of the other lights) */
                    if (we) {
                        int wv = WORN(x - hs[y], y + vs);
                        t = t * dull_all / 256 * (320 - (wv > 320 ? 320 : wv)) / 320;
                    }
                    uint32_t *p = &pic[(long)y * pitch + x];
                    if (*p == ice_o && t == (c == C_BRIGHT ? 256 : 140)) *p = blend(ice_o, c == C_BRIGHT ? white_o : sheen_o, c == C_BRIGHT ? t : t * 256 / 140);   /* (on bare ice: the art's own two colours) */
                    else *p = blend(*p, white_o, t);
                }
            }
    else if (we && dull_all < 256 && valid)            /* (the art's own starbursts dull with the wear) */
        for (int i = 0; i < 320 * h; i++) {
            if (!box[i] || !ice[i] || (i % 320) >= w || (cl[i] != C_SHEEN && cl[i] != C_BRIGHT)) continue;
            uint32_t *p = &pic[(long)(i / 320) * pitch + i % 320];
            *p = blend(ice_o, *p, dull_all);
        }
    #undef WORN
    FX.on = 1; FX.gl = gl; FX.sh = sh; FX.we = we && worn; FX.lights = lights; FX.glow = glow; FX.dull_all = dull_all;
    FX.vs = vs; FX.w = w; FX.h = h;
    memcpy(FX.gx, gx, sizeof gx); memcpy(FX.gy, gy, sizeof gy);
    memcpy(FX.hs, hs, sizeof FX.hs); memcpy(FX.cls, cls, sizeof cls);
    FX.ice_o = ice_o; FX.sheen_o = sheen_o; FX.white_o = white_o; FX.snow_o = snow_o; FX.groove_o = groove_o;
}

/* The 16:9 picture's sides (wide.c: the instant replay's 256 rink, its sides drawn from the VDP past the screen's edges): the same
 * reflections, shimmer and wear as icefx_present drew in the middle this frame, pixel by pixel (Abdul 2026-12-04: the replay's sides had
 * none). out: the 16:9 picture, its column M the screen's column 0; pixels show plane B's ice where no sprite is over it. */
void icefx_sides(const mdrt_vdp *v, uint32_t *out, int opitch, int M, int w, int h)
{
    if (!FX.on || !v || M <= 0 || w != FX.w || h > 240 || w + 2 * M > WIDE_MAX_W) return;
    const mdrt_vdp *v0 = pclayers_vdp();              /* (the PC's skaters on: without the cartridge's sprites they replace) */
    if (!v0) v0 = v;
    static uint8_t ib[WIDE_MAX_W], is[WIDE_MAX_W];
    const uint16_t (*spr)[2 * GLOW_R + 1] = glow_sprite();
    int vs = FX.vs;
    #define WORN(rx, ry) worn_at(rx, ry)
    for (int y = 0; y < h; y++) {
        int l, r, any = span_at(y + vs, &l, &r), ry = y + vs;
        if (!any) continue;
        wide_line(v0, y, M, WIDE_B, ib);
        wide_line(v0, y, M, WIDE_BS, is);
        for (int ox = 0; ox < w + 2 * M; ox++) {
            if (ox == M) ox = w + M;                   /* (the middle is icefx_present's) */
            int x = ox - M, rx = x - FX.hs[y];
            if (rx < l || rx > r || ib[ox] != is[ox]) continue;
            int c = FX.cls[ib[ox] & 63], in_box = 0;
            for (int st = 0; st < NSTARS && !in_box; st++) {
                int tx = rx - STAR_X[st % 4], ty = ry - STAR_Y[st / 4];
                if (abs(tx) <= BOX && abs(ty) <= BOX && in_star(tx, ty)) in_box = 1;
            }
            uint32_t *p = &out[(long)y * opitch + ox];
            if (FX.lights && in_box && (c == C_SHEEN || c == C_BRIGHT)) *p = FX.ice_o;
            int wv = FX.we ? WORN(rx, ry) : 0;
            if (FX.we) *p = wear_px(*p, c, rx, ry, FX.dull_all, FX.ice_o, FX.white_o, FX.groove_o, FX.snow_o);
            if (c == C_SHEEN && !in_box && FX.sh == ICEFX_SHIMMER_PATCHES) {
                int nx = ox + 1 < w + 2 * M ? ox + 1 : ox - 1;   /* (the colour beside it: the boards' shadow at the edge) */
                uint32_t bg = FX.cls[ib[nx] & 63] != C_SHEEN && ib[nx] == is[nx] ? out[(long)y * opitch + nx] : FX.ice_o;
                float pv = patch_v(x, y, FX.hs[h / 2], vs);
                if (FX.we) pv *= 0.4f + 0.6f * (float)FX.dull_all / 256.0f * (float)(320 - (wv > 320 ? 320 : wv)) / 320.0f;
                *p = pv <= 1.0f ? blend(bg, *p, (int)(pv * 256.0f)) : blend(*p, FX.white_o, (int)((pv - 1.0f) * 0.6f * 256.0f));
            } else if (c == C_SHEEN && !in_box) {
                if (FX.sh) {
                    float gain = line_gain(FX.sh, x, y, rx, ry, vs, FX.hs[y], FX.gx, FX.gy);
                    int dull = FX.dull_all;
                    if (FX.we) dull = dull * (320 - (wv > 320 ? 320 : wv)) / 320;
                    gain = 1.0f + (gain - 1.0f) * (float)dull / 256.0f;
                    if (FX.we) gain *= 0.4f + 0.6f * (float)dull / 256.0f;
                    *p = gain < 1.0f ? blend(FX.ice_o, FX.sheen_o, (int)(gain * 256.0f)) : blend(FX.sheen_o, FX.white_o, (int)((gain - 1.0f) * 256.0f));
                } else if (FX.we && FX.dull_all < 256) {
                    int dull = FX.dull_all * (320 - (wv > 320 ? 320 : wv)) / 320;
                    *p = blend(FX.ice_o, FX.sheen_o, 102 + 154 * dull / 256);
                }
            }
            if (FX.lights && FX.glow) {
                int t = 0;
                for (int st = 0; st < NSTARS; st++) {
                    int tx = x - FX.gx[st], ty = y - FX.gy[st];
                    if (abs(tx) <= GLOW_R && abs(ty) <= GLOW_R) t += spr[ty + GLOW_R][tx + GLOW_R];
                }
                if (t > 236) t = 236;
                if (FX.we) t = t * FX.dull_all / 256 * (320 - (wv > 320 ? 320 : wv)) / 320;
                if (t) *p = blend(*p, FX.white_o, t);
            } else if (FX.lights)
                for (int st = 0; st < NSTARS; st++) {
                    int tx = x - FX.gx[st], ty = y - FX.gy[st];
                    if (abs(tx) > BOX || abs(ty) > BOX || !TMPL(tx, ty)) continue;
                    int cc = TMPL(tx, ty), t = cc == C_BRIGHT ? 256 : 140;
                    if (FX.we) t = t * FX.dull_all / 256 * (320 - (wv > 320 ? 320 : wv)) / 320;
                    if (*p == FX.ice_o && t == (cc == C_BRIGHT ? 256 : 140)) *p = blend(FX.ice_o, cc == C_BRIGHT ? FX.white_o : FX.sheen_o, cc == C_BRIGHT ? t : t * 256 / 140);
                    else *p = blend(*p, FX.white_o, t);
                }
            else if (FX.we && FX.dull_all < 256 && valid && in_box && (c == C_SHEEN || c == C_BRIGHT)) *p = blend(FX.ice_o, *p, FX.dull_all);
        }
    }
    #undef WORN
}
