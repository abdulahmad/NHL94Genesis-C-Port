/* The VDP's picture drawn once a frame with every layer kept apart, so that a layer of ours that needs the picture another way
 * (without some sprites, without plane A, a sprite's colours cleared, as colour entries, which layer shows) asks for it here
 * instead of drawing the whole VDP again (docs/RENDERING.md "One render a frame").
 *
 * vdpstack_frame keeps, for every line, plane B's and plane A's (the window in its area) colour and priority, and the sprites on
 * the line in link order. vdpstack_draw then puts the layers together as the VDP does (mdrt's render.c: the same priority, the
 * per-line sprite and dot limits, the X 0 mask, the left column blank), with the view's sprites hidden or colours cleared: the
 * sprites are walked again (cheap), the planes are not. The result is each pixel's colour entry (palette << 4 | index, 0 the
 * backdrop), as an mdrt_vdp_render of a copy with the same changes and the colours as entries would give, which layer it is, and the
 * sprite table entry when a sprite's.
 *
 * NHL94_TEST_VDPSTACK: every frame checks the views against mdrt_vdp_render of changed copies (a test's, prints mismatches). */
#ifndef VDPSTACK_H
#define VDPSTACK_H
#include <stdint.h>

struct mdrt_vdp;

/* which layer shows (vdpstack_draw's what), with VS_HI when its pixel is high priority */
enum { VS_BACK = 0, VS_B = 1, VS_A = 2, VS_S = 3, VS_WIN = 4, VS_HI = 8 };
/* a view's planes */
enum {
    VS_NO_A = 1,        /* plane A and the window gone */
    VS_NO_B = 2,        /* plane B gone */
    VS_NO_S = 4,        /* every sprite gone */
    VS_B_LOW = 8,       /* plane B's tiles all low priority */
    VS_A_LOW = 16,      /* plane A's (and the window's) all low */
};

typedef struct vdpstack_view {
    unsigned flags;              /* VS_NO_A ... */
    const uint8_t *hide;         /* [80] nonzero: the sprite table entry off the screen (as its Y 0), so out of the line limits too */
    const uint16_t *clear;       /* [80] bit c set: colour c (1-15) of the entry transparent (it still counts in the limits). Only that
                                  * entry's pixels: a copy with the colour cleared in its characters clears it in every sprite and tile
                                  * that shares them too */
} vdpstack_view;

/* a new picture (compose_layers, before any layer): what was kept is old */
void vdpstack_next(void);
/* this picture's layers from v (the VDP's state as the picture shows it): kept apart once, then again only for another VDP or the next
 * picture. A layer that changes a copy of the VDP after asking must not ask with that copy again in the same picture */
void vdpstack_use(const struct mdrt_vdp *v);
/* v has the same layers as the VDP last used (a copy with only its colours changed): vdpstack_use(v) draws nothing again */
void vdpstack_alias(const struct mdrt_vdp *v);
/* (vdpstack_use, always kept again) */
void vdpstack_frame(const struct mdrt_vdp *v);
/* lines from .. to - 1 (pitch 320) of the view: idx the colour entry (0 the backdrop), what VS_* (NULL: not wanted), ent the
 * sprite table entry when a sprite shows (else 0xFF; NULL: not wanted). The VDP is the last vdpstack_use's */
void vdpstack_draw(const vdpstack_view *view, uint8_t *idx, uint8_t *what, uint8_t *ent, int from, int to);
/* line's high priority plane pixels (plane A's, the window's or plane B's, not transparent): hi[x] = 1, else 0, for the VDP's width;
 * returns 0 when the display is off (wide.h's wide_hi_line, from what is kept) */
int vdpstack_hi_line(int line, uint8_t *hi);
/* the VDP of the last vdpstack_use (NULL: none yet) */
const struct mdrt_vdp *vdpstack_vdp(void);
/* this picture's line: which pixels of plane B (1) and plane A or the window (2) are a second-bank tile's (xbank.h), or NULL: none */
const uint8_t *vdpstack_xline(int line);
/* a test's (NHL94_TEST_VDPSTACK): this picture's views against mdrt_vdp_render of changed copies */
void vdpstack_test(const struct mdrt_vdp *v);

#endif
