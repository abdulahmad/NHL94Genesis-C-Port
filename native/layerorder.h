/* The picture's depth order, checked (tests: NHL94_TEST_LAYERS; docs/RENDERING.md "Layer order").
 *
 * Every pixel of the picture has a depth: what is in front there. The cartridge's own picture gives each pixel its depth by the
 * VDP's rules (plane B's low tiles and the backdrop: the ice; plane A's and the window's low tiles: over the ice, under the men;
 * a sprite: the men; plane B's high tiles: the near boards and the net in front of the men; plane A's and the window's high
 * tiles: the boxes and windows over everything). Each layer of ours is one depth too
 * (an ice picture, a man, an overlay) and draws a pixel only where nothing nearer is in front:
 *
 *   rule 1  no layer changes a pixel that a nearer layer of ours drew before it (the ice effects painted over the anthem's flag)
 *   rule 2  no layer changes a pixel where the cartridge shows something nearer than it (the rink drawn through the score box)
 *
 * A layer that recolours the cartridge's own picture where it is (white ice, the full-colour logos, the photos) is exempt from
 * rule 2. A men layer's pixels outside its own pictures (the rink it uncovers where it hid a cartridge man) become the ice.
 * Each layer is bracketed: layerorder_begin before it draws, layerorder_end after. Nothing is done unless the test asks. */
#ifndef NHL94_LAYERORDER_H
#define NHL94_LAYERORDER_H
#include <stdint.h>

struct mdrt_vdp;
enum { LO_ICE = 1,        /* on the ice: under the men */
       LO_MEN,            /* the men, the referee, the benches' men */
       LO_BOARDS,         /* in front of the men: the near boards and glass, the net's front */
       LO_OVER,           /* over everything of the rink: boxes, banners, the LED board, the flag */
       LO_LOWBOX,         /* (the cartridge's: plane A's or the window's low tiles, over the ice and under the men) */
       LO_RECOLOUR = 16 }; /* (or'd in) it recolours the cartridge's own picture where it is: rule 2 does not apply */

int layerorder_on(void);
/* the frame's picture is the cartridge's, w x h: each pixel's depth from the VDP v */
void layerorder_frame(const struct mdrt_vdp *v, int w, int h);
/* a layer called name, of depth depth (LO_*), is about to draw into buf (rows pitch pixels apart) */
void layerorder_begin(const char *name, int depth, const uint32_t *buf, int pitch);
/* it has drawn: own, when not 0, is 1 (rows 320 apart) where its own pictures are (the PC's men: pclayers_drawn) */
void layerorder_end(const uint32_t *buf, int pitch, const uint8_t *own);
/* (a test's shot) the frame's faults to stderr: "TEST layers <path>: ok" or "...: <layer> <rule> <what> <pixels>; ..." */
void layerorder_report(const char *path);
/* a layer that takes the cartridge's own pixel at x, y out of the picture (a see-through shadow in place of the solid shadow sprite,
 * the man under it shown) says what is there now (LO_ICE: the ice under it; LO_MEN: a man): its own change there is no fault, and
 * the layers after it may draw there as at that depth. Outside a layer (no layerorder_begin): only the depth */
void layerorder_uncover(int x, int y, int depth);
/* the depth (LO_*) of what vdpstack_draw says shows at a pixel (its "what") */
int layerorder_depth_of(int what);
/* (a test's: NHL94_TEST_LAYERTIME) the time of one part of the picture's making, by name: printed at exit, a frame's average */
void layerorder_time_begin(const char *name);
void layerorder_time_end(void);

#endif
