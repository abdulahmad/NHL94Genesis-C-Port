/* Translucent shadows (native/shadows.c): two Game page rows, both done on the finished picture, so nothing in the game
 * changes (frame hashes, saved states, replays and online play are the same with them on or off). */
#pragma once
#include <stdint.h>

struct mdrt_vdp;

void shadows_set(int on);              /* Transparent shadows: the skaters', the puck's and the referee's ice shadows see-through */
void shadows_star_set(int on);         /* Star shadow: the control star's drop shadow, the number / position label's shadow see-through */
int shadows_on(void);

void shadows_begin(void);                                   /* each picture, before the host's layers (pclayers_present) */
/* (pcspr.c) a PC picture's pixel at x, y of the picture: its ice shadow (left to the picture under it, darkened at
 * shadows_finish), or any other of its pixels (over a shadow there) */
void shadows_pc(int x, int y, int shadow);
/* the cartridge's sprites' shadows and the star's: after pclayers_present, before logocolor_present (which draws under
 * them by shadows_vdp) */
void shadows_present(const struct mdrt_vdp *v, uint32_t *pic, int w, int h, int pitch);
const struct mdrt_vdp *shadows_vdp(void);
const uint8_t *shadows_mask(void);                          /* (icefx.c) each pixel's shadow in percent, 320 a row (NULL: none this picture) */                  /* the VDP without the shadows' pixels this picture (NULL: none) */
void shadows_finish(uint32_t *pic, int w, int h, int pitch);   /* after logocolor_present: the shadows darken what is under them */
/* the instant replay's 16:9 sides (wide.c) and the side-on rink's (stands.c; vm: wide_line's M there): the cartridge's shadows there see-through as in the middle. out: the wide picture,
 * its screen's column 0 at out + M */
void shadows_sides(const struct mdrt_vdp *vdp, uint32_t *out, int opitch, int M, int vm, int w, int h);
