/* Square pixels (an extension's option, ext_square): the rink's screens drawn 240 lines tall, every pixel square.
 *
 * The cartridge draws 224 lines; its 4:3 screen shows them with pixels wider than tall. With this on, the screens of the rink
 * (play, the instant replay and its reverse angle, the pause and penalty screens, their fades) are 240 lines: 8 more of the
 * rink above and 8 below, and as wide as a 4:3 screen of square pixels needs (320), or a 16:9 one (426). The VDP is drawn
 * again in its 30 row mode (V30) from a copy: plane B (the rink) and the rink's sprites 8 lower (0 to 16, and sideways, where
 * that keeps the frame inside the rink's picture: ext_square_bounds, else the cartridge's 384 pixel map, past which a 16:9
 * frame's sides are black), plane A's and the window's overlays at their gaps to their
 * own edge (the top ones where they are, the bottom ones 16 lower), the sprites inside them with them, the off-screen arrows at
 * their edges. The pause and penalty screens: all 8 lower, black bars above and below. Every layer of ours then draws on the taller picture from the copy, as on the cartridge's.
 * Only the picture: the game is not changed (but for the wide view's 320 rink, which the 4:3 picture needs as 16:9 does). */
#pragma once
#include <stdint.h>
#include "mdrt/vdp.h"

#define SQUARE_TOP 8            /* the lines added above (and below) */
#define SQUARE_43 320           /* the picture's width: a 4:3 screen */
#define SQUARE_169 426          /* and a 16:9 one (240 x 16 / 9) */

int square_on(void);            /* the option is on */
/* this frame is one of the rink's screens, drawn square */
int square_frame(const mdrt_vdp *v);
/* v (the copy square_compose drew) drawn into px, the side-on screens' added lines black */
void square_render(const mdrt_vdp *v, uint16_t *px, int pitch);
/* the rink's move in v, the copy square_compose drew (0, 0 for any other VDP): what draws on the rink by the game's camera, not by
 * the VDP's scroll, adds it */
void square_shift(const mdrt_vdp *v, int *dx, int *dy);
/* and sprite table entry e's move there (with the rink, its overlay or its edge): what matches the game's sprites takes it off */
void square_sprite_shift(const mdrt_vdp *v, int e, int *dx, int *dy);
/* the width the frame is drawn at, for a 16:9 (wide 1) or 4:3 screen */
int square_width(int wide);
/* the whole square frame: the copy drawn with every layer of ours (pic: its 320 x 240 middle, as compose_layers leaves it), made
 * wide (out, opitch a row) with the overlays near a side moved out to it -> its width; *shown: the VDP the picture is of */
int square_compose(const mdrt_vdp *v, int wide, uint32_t *pic, uint32_t *out, int opitch, const mdrt_vdp **shown);
int square_moved_at(int x, int y);   /* (tests) a pixel of the last square_compose that is an overlay moved out to its 4:3 gap */
