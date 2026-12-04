/* One way the game's picture is put together, for the window (frontend.c's present) and the headless pictures and tests
 * (main.c's write_ppm): docs/RENDERING.md, the plan's step 3. Before it the two were copies, and they drifted (the Olympic
 * page's flags and medal were in the tests' pictures only). */
#ifndef NHL94_COMPOSE_H
#define NHL94_COMPOSE_H
#include <stdint.h>
struct mdrt_vdp;
/* 16:9: the overlay windows moved out to their 4:3 gaps (wide.c's wide_windows), the picture's lines under them drawn again
 * from the moved VDP (*px and *pitch then point at a copy). The VDP to draw the rest from. */
const struct mdrt_vdp *compose_windows(const struct mdrt_vdp *v, const uint16_t **px, int *pitch, int w, int h);
/* the VDP's picture px (pitch in pixels, w x h) into pic (320 a line) as RGB, then every layer of ours over it, in their order:
 * the PC's pictures and white ice, the shadows, the full-colour logos and centre ice, the ice's effects, the hats, the photos,
 * the three stars' text, the Olympic page */
void compose_layers(const struct mdrt_vdp *v, const uint16_t *px, int pitch, uint32_t *pic, int w, int h);
#endif
