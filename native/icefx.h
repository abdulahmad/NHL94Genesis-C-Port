/* Ice effects (native/icefx.c): three Game page rows, done on the finished picture at the game's own pixel size, so nothing in
 * the game changes (frame hashes, saved states, replays and online play are the same with them on or off). */
#pragma once
#include <stdint.h>

struct mdrt_vdp;

enum { ICEFX_GLARE_OFF, ICEFX_GLARE_PARALLAX, ICEFX_GLARE_DEEP, ICEFX_GLARE_GLOW, ICEFX_GLARE_GLOW_DEEP, ICEFX_GLARE_N };
enum { ICEFX_SHIMMER_OFF, ICEFX_SHIMMER_SWEEP, ICEFX_SHIMMER_TWINKLE, ICEFX_SHIMMER_LIGHTS, ICEFX_SHIMMER_PATCHES, ICEFX_SHIMMER_N };
enum { ICEFX_WEAR_OFF, ICEFX_WEAR_MARKS, ICEFX_WEAR_SNOW, ICEFX_WEAR_BOTH, ICEFX_WEAR_N };

void icefx_set_glare(int v);      /* Ice reflections: the lights' starbursts move slower than the ice (a parallax) */
void icefx_set_shimmer(int v);    /* Ice line shimmer: the diagonal lines in the ice catch the light */
void icefx_set_wear(int v);       /* Ice wear: skate marks and snow build up through a period, the reflections dull */

/* after logocolor_present, before shadows_finish: over the ice and everything painted in it (lines, crease, centre ice), under
 * the players, the puck, the boards and the overlays */
void icefx_fade_rink(int on);   /* (pcspr.c, each frame) a fade of a game's colours runs: the rink is up though the game draws no frames */
int icefx_drew(void);   /* (a test's: tools/icefadetest.py) the last picture: 1 drawn over the rink, | 2 its starbursts replaced */
void icefx_sides(const struct mdrt_vdp *v, uint32_t *out, int opitch, int M, int w, int h);   /* (wide.c) the 16:9 sides past the screen, as the middle */
void icefx_present(const struct mdrt_vdp *v, uint32_t *pic, int w, int h, int pitch);
