/* The wide mix: the game's sound and every sound mixed into it (the Sega CD disc, the Sound limit row's copy of the driver,
 * an extension's) are summed in 32 bits, then brought to 16 bits once, here, by a limiter. Nothing is cut on the way, so loud
 * moments (a goal's siren over a roaring crowd) never crackle. While the sum stays in 16 bits the limiter does nothing: the
 * game's own sound, with nothing mixed into it, comes out bit for bit as it was */
#ifndef MIXBUS_H
#define MIXBUS_H
#include <stdint.h>

typedef struct { float gain; } mixbus_limiter;                  /* (zero it to start: gain 0 is taken as 1) */

/* frames stereo frames of the wide mix at rate into 16 bits */
void mixbus_limit(mixbus_limiter *l, const int32_t *in, int16_t *out, int frames, unsigned rate);
/* (a test's) how many frames the limiter has turned down, and the lowest gain it used */
long mixbus_limited_frames(void);
float mixbus_lowest_gain(void);
#endif
