/* Translucent shadows (Abdul 2026-12-02). Two rows of the Game page, both off by default and on in Recommended:
 *
 *  - Transparent shadows: the ice shadows the game draws in a solid colour (the cartridge's skaters' and goalies' in their team
 *    palette's colour 15, the puck's shadow, NHL 95 PC's skaters' and referee's in its colour 63h) drawn as black at 30% over what
 *    is under them: the ice, the lines, the crease, the lights' starbursts, the centre ice (its full-colour picture too).
 *  - Star shadow: the control star (the pads' objects, video94.asm:setffo) casts a 25% black shadow 1 pixel right and 1 down, and
 *    its number / position label's hard grey shadow (the small font's colour 2 in palette line 1) is drawn as 25% black instead.
 *
 * Done on the finished picture, as White ice is: the VDP is drawn again without the shadows' pixels (their colour cleared in a copy
 * of the sprites' characters), so what is under each one is the picture the game would show there; the full-colour centre ice
 * (logocolor.c) draws under them from that copy (shadows_vdp); then shadows_finish darkens them. Only while a game's rink is up. */
#include "frame.h"
#include "shadows.h"
#include "../src/game.h"
#include "../src/anim_gen.h"
#include "pcspr.h"
#include "whiteice.h"
#include "wide.h"
#include <mdrt/vdp.h>
#include <string.h>

#define SKATER_A 30                     /* (Abdul: 30%, of 30 / 40 / 50 / 60) */
#define STAR_A 25                       /* (the star's drop shadow and the label's) */
#define LABEL_SHADOW 18                 /* (colour RAM entry: palette line 1, colour 2, the small font's shadow grey) */
#define LABEL_FACE 17                   /* (line 1, colour 1: the label's letters) */

static volatile int on, star_on;
void shadows_set(int v) { __atomic_store_n(&on, v != 0, __ATOMIC_RELAXED); }
void shadows_star_set(int v) { __atomic_store_n(&star_on, v != 0, __ATOMIC_RELAXED); }
int shadows_on(void) { return __atomic_load_n(&on, __ATOMIC_RELAXED); }

static uint8_t mask[320 * 240];         /* each pixel's shadow: its darkening in percent (0: none) */
static int masked;
static mdrt_vdp under;                  /* (shadows_present) the VDP without the shadows' pixels */
static int have_under;

void shadows_begin(void)
{
    if (masked) memset(mask, 0, sizeof mask);
    masked = 0;
    have_under = 0;
}

void shadows_pc(int x, int y, int shadow)
{
    if (x < 0 || x >= 320 || y < 0 || y >= 240) return;
    if (shadow) { mask[y * 320 + x] = SKATER_A; masked = 1; }
    else if (masked) mask[y * 320 + x] = 0;
}

const struct mdrt_vdp *shadows_vdp(void) { return have_under ? &under : NULL; }
const uint8_t *shadows_mask(void) { return masked ? mask : NULL; }

/* (a game's rink up: as White ice's) */
static int rink_up(void) { return frame_rink(FRAME_RINK_STILL); }

static uint16_t idx_colour(int i) { return (uint16_t)((i & 7) << 1 | (i >> 3 & 7) << 5); }   /* (64 distinct colours: a pixel's entry) */
static int idx_of(uint16_t c) { return (c >> 1 & 7) | (c >> 5 & 7) << 3; }
static void as_idx(mdrt_vdp *d) { for (int i = 0; i < 64; i++) d->s.cram[i] = idx_colour(i); }
static void hide(mdrt_vdp *d, unsigned sat, int e)
{
    unsigned o = (sat + (unsigned)e * 8) & 0xFFFF;
    d->s.vram[o] = d->s.vram[(o + 1) & 0xFFFF] = 0;           /* (y = 0: off the top) */
    d->sat[e * 8] = d->sat[e * 8 + 1] = 0;
}
/* clear colour c in the characters of sprite table entry e (its size's characters from its first) */
static void clear_colour(mdrt_vdp *d, const mdrt_vdp *v, unsigned sat, int e, int c)
{
    unsigned o = (sat + (unsigned)e * 8) & 0xFFFF;
    uint16_t tw = (uint16_t)(v->s.vram[(o + 4) & 0xFFFF] << 8 | v->s.vram[(o + 5) & 0xFFFF]);
    int sz = v->sat[e * 8 + 2] & 0xF, n = (((sz >> 2) & 3) + 1) * ((sz & 3) + 1);
    for (int t = 0; t < n; t++) {
        unsigned base = (unsigned)(((tw & 0x7FF) + t) & 0x7FF) << 5;
        for (int b = 0; b < 32; b++) {
            uint8_t *p = &d->s.vram[(base + (unsigned)b) & 0xFFFF];
            if ((*p >> 4) == c) *p &= 0x0F;
            if ((*p & 15) == c) *p &= 0xF0;
        }
    }
}

void shadows_present(const struct mdrt_vdp *vdp, uint32_t *pic, int w, int h, int pitch)
{
    int sk = shadows_on(), st = __atomic_load_n(&star_on, __ATOMIC_RELAXED);
    if ((!sk && !st) || w > 320 || h > 240 || !rink_up() || !(vdp->s.reg[1] & 0x40)) return;
    const mdrt_vdp *v0 = pclayers_vdp();                       /* (the PC's skaters on: the VDP without the cartridge sprites they replace) */
    if (!v0) v0 = vdp;
    unsigned sat = (unsigned)(mdrt_vdp_reg(v0, 5) & (mdrt_vdp_width(v0) == 320 ? 0x7E : 0x7F)) << 9;
    uint16_t pad_lo = g.pads[0].VRchar, pad_hi = g.pads[6].VRchar;   /* (the six pads' characters: the stars and their labels; not the gloves) */
    uint16_t sh_lo = sortobj(15)->VRchar;                      /* (the puck's shadow, object 15: its one character) */
    int puck_sh = sortobj(15)->frame == SPFpuck;               /* (after a goal object 15 is the goal light instead, puckshadow: solid, as the
                                                                * cartridge draws it; see-through it was a dark glass circle behind the net, Abdul 2026-12-04) */
    static uint8_t kind[80], man[80];                          /* kind: 0 a sprite over the pads (before them in the list), 1 a pad, 2 under them; man: a skater's or a goalie's */
    memset(kind, 0, sizeof kind);
    memset(man, 0, sizeof man);
    static mdrt_vdp u;
    u = *v0;
    memcpy(u.s.cram, vdp->s.cram, sizeof u.s.cram);            /* (the colours as shown: a fade's) */
    int e = 0, seen_pad = 0, any = 0;
    for (int n = 0; n < 80; n++) {
        unsigned o = (sat + (unsigned)e * 8) & 0xFFFF;
        uint16_t tw = (uint16_t)(v0->s.vram[(o + 4) & 0xFFFF] << 8 | v0->s.vram[(o + 5) & 0xFFFF]), tile = tw & 0x7FF;
        int pad = tile >= pad_lo && tile < pad_hi, line = tw >> 13 & 3;
        seen_pad |= pad;
        kind[e] = (uint8_t)(pad ? 1 : seen_pad ? 2 : 0);
        if (sk && !pad && puck_sh && tile == sh_lo) { for (int c = 1; c < 16; c++) clear_colour(&u, v0, sat, e, c); any = 1; }   /* (the puck's shadow: all of it) */
        else if (sk && !pad && line >= 2) { clear_colour(&u, v0, sat, e, 15); any = 1; man[e] = 1; }   /* (a skater's or a goalie's: his team's colour 15) */
        if (st && pad && line == 1) { clear_colour(&u, v0, sat, e, LABEL_SHADOW & 15); any = 1; }
        int link = v0->sat[e * 8 + 3] & 0x7F;
        if (!link || link >= 80) break;
        e = link;
    }
    if (!any) return;
    static mdrt_vdp a, b, m;
    static uint16_t A[320 * 240], U[320 * 240], C[320 * 240], M[320 * 240];
    a = *v0; as_idx(&a);
    b = u; as_idx(&b);
    m = b;                                                     /* (and without the men: a shadow is on the ice, under every man) */
    for (int k = 0; k < 80; k++) if (man[k]) hide(&m, sat, k);
    mdrt_vdp_render(&a, A, 320);
    mdrt_vdp_render(&b, U, 320);
    mdrt_vdp_render(&u, C, 320);
    mdrt_vdp_render(&m, M, 320);
    const uint8_t *drawn = pclayers_drawn();                   /* (the host's pictures: the PC's skaters, over the cartridge's picture) */
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int i = y * 320 + x;
            if (A[i] == U[i] || (drawn && drawn[i])) continue;
            int k = idx_of(A[i]);
            uint32_t was = 0xFF000000u | mdrt_vdp_rgb(vdp->s.cram[k], MDRT_RGB_GPGX);
            if (pic[(long)y * pitch + x] != was) continue;     /* (something of the host's drawn there) */
            /* (what is under it, as the rest of the picture has that colour: white ice knows a colour only as it is without a
             *  fade, so through a fade the ice under a shadow stayed the cartridge's cyan, a teal spot where the puck's shadow
             *  was and no shadow to see, Abdul 2026-12-04. A highlight / shadow mode pixel has no plain entry: as drawn) */
            pic[(long)y * pitch + x] = C[i] == vdp->s.cram[idx_of(U[i])] ? pclayers_faded(pclayers_unfaded(vdp, idx_of(U[i])))
                                                                        : whiteice_rgb(0xFF000000u | mdrt_vdp_rgb(C[i], MDRT_RGB_GPGX));
            if (U[i] != M[i]) continue;                        /* (another man under it: he shows, not darkened) */
            mask[i] = (uint8_t)(k == LABEL_SHADOW ? STAR_A : SKATER_A);
            masked = 1;
        }
    have_under = 1;
    under = u;
    if (!st) return;
    static mdrt_vdp p, z, r;                                   /* the pads alone, no sprites, the pads and what is under them */
    static uint16_t P[320 * 240], Z[320 * 240], R[320 * 240];
    p = a; z = a; r = a;
    for (int k = 0; k < 80; k++) {
        hide(&z, sat, k);
        if (kind[k] != 1) hide(&p, sat, k);
        if (kind[k] == 0) hide(&r, sat, k);
    }
    mdrt_vdp_render(&p, P, 320);
    mdrt_vdp_render(&z, Z, 320);
    mdrt_vdp_render(&r, R, 320);
    for (int y = 1; y < h; y++)
        for (int x = 1; x < w; x++) {
            int i = y * 320 + x, s = i - 321;
            if (P[s] == Z[s] || idx_of(P[s]) == LABEL_FACE || idx_of(P[s]) == LABEL_SHADOW) continue;   /* (the star's pixel up and left) */
            if (P[i] != Z[i] || A[i] != R[i] || mask[i] || (drawn && drawn[i])) continue;   /* (not on the star, nothing in front) */
            mask[i] = STAR_A;
            masked = 1;
        }
}

void shadows_finish(uint32_t *pic, int w, int h, int pitch)
{
    if (!masked || w > 320 || h > 240) return;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int a = mask[y * 320 + x];
            if (!a) continue;
            uint32_t c = pic[(long)y * pitch + x];
            unsigned r = (c >> 16 & 255) * (unsigned)(100 - a) / 100, gg = (c >> 8 & 255) * (unsigned)(100 - a) / 100, bb = (c & 255) * (unsigned)(100 - a) / 100;
            pic[(long)y * pitch + x] = 0xFF000000u | r << 16 | gg << 8 | bb;
        }
}

/* The 16:9 sides of the instant replay (wide.c draws them from the VDP, past the screen's edges): the cartridge's shadows there
 * see-through too. wide.c draws the sides from the copy without the shadows' pixels (shadows_vdp); here each side pixel that
 * copy changed, with no other sprite showing under it, is darkened as shadows_finish does the middle. The pause and penalty
 * screens' sides too (stands.c; vm: the sides' offset in the VDP's own line, 0 in the wide view's 320). They were left solid: a
 * shadow crossing the 4:3 edge changed there (make viewcheck, the sides rule). */
void shadows_sides(const struct mdrt_vdp *vdp, uint32_t *out, int opitch, int M, int vm, int w, int h)
{
    if (!have_under || M <= 0 || M > 40) return;
    const mdrt_vdp *v0 = pclayers_vdp();
    if (!v0) v0 = vdp;
    static uint8_t ia[WIDE_MAX_W], iu[WIDE_MAX_W];
    for (int y = 0; y < h; y++) {
        wide_line(v0, y, vm, WIDE_S, ia);                       /* (the sprites alone: a shadow is a sprite's pixels) */
        wide_line(&under, y, vm, WIDE_S, iu);
        uint32_t *o = out + (long)y * opitch;
        for (int k = 0; k < 2 * M; k++) {
            int x = k < M ? k : w + k;
            if (!ia[x] || iu[x]) continue;                      /* (no shadow there, or another sprite shows under it) */
            uint32_t c = o[x];
            o[x] = 0xFF000000u | ((c >> 16 & 255) * (100 - SKATER_A) / 100) << 16 | ((c >> 8 & 255) * (100 - SKATER_A) / 100) << 8 | (c & 255) * (100 - SKATER_A) / 100;
        }
    }
}
