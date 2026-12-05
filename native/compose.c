/* The game's picture with our layers over it, one way for the window and the tests (compose.h). */
#include "compose.h"
#include <string.h>
#include "mdrt/vdp.h"
#include "native.h"
#include "wide.h"
#include "pcspr.h"
#include "shadows.h"
#include "logocolor.h"
#include "icefx.h"
#include "hats.h"
#include "cardcolor.h"
#include "pcstars.h"
#include "ext.h"

const mdrt_vdp *compose_windows(const mdrt_vdp *v, const uint16_t **px, int *pitch, int w, int h)
{
    static uint16_t moved[320 * 240];
    int from, to;
    const mdrt_vdp *mv = wide_windows(v, &from, &to);
    if (mv == v || w > 320 || h > 240) return v;
    if (*px != moved)
        for (int y = 0; y < h; y++) memcpy(moved + y * 320, *px + (long)y * *pitch, (size_t)w * 2);
    if (from < to) mdrt_vdp_render_lines(mv, moved, 320, from, to);
    *px = moved;
    *pitch = 320;
    return mv;
}

void compose_layers(const mdrt_vdp *v, const uint16_t *px, int stride, uint32_t *pic, int w, int h)
{
    for (int y = 0; y < h && y < 240; y++)
        for (int x = 0; x < w && x < 320; x++) pic[y * 320 + x] = 0xFF000000u | mdrt_vdp_rgb(px[(long)y * stride + x], MDRT_RGB_GPGX);
    shadows_begin();
    if (w > 320 || h > 240) return;
    ext_compose(EXT_COMPOSE_FIRST, v, px, stride, pic, w, h, 320);   /* (an extension's layers at each stage: native/ext.h) */
    pclayers_present(v, px, stride, pic, w, h, 320);     /* (NHL 95 PC's pictures and white ice, when on) */
    shadows_present(v, pic, w, h, 320);                 /* (the translucent shadows: what is under them) */
    logocolor_present(v, pic, w, h, 320);               /* (the roster set's logos and centre ice in full colour: under the PC's skaters, which it reads from pclayers, and the hats) */
    icefx_present(v, pic, w, h, 320);                   /* (the ice's reflections, shimmer and wear: over the ice and its markings, under the men) */
    ext_compose(EXT_COMPOSE_UNDER_MEN, v, px, stride, pic, w, h, 320);
    shadows_finish(pic, w, h, 320);                     /* (then they darken it) */
    ext_compose(EXT_COMPOSE_SHADOWS, v, px, stride, pic, w, h, 320);
    hats_present(v, pic, w, h, 320);                    /* (the hat trick hats, RULE_HATS) */
    ext_compose(EXT_COMPOSE_OVER_MEN, v, px, stride, pic, w, h, 320);
    cardcolor_present(v, pic, w, h, 320);               /* (the players' photos in colour, when on) */
    pcstars_present(pic, w, h, 320);                    /* (NHL 95 PC's three stars' text overlay, while they run) */
    olympics_present(pic, w, h, 320);                   /* (the Olympic tournament's page: its flags and medal) */
    ext_compose(EXT_COMPOSE_LAST, v, px, stride, pic, w, h, 320);
}
