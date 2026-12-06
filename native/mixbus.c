/* The wide mix into 16 bits: a look-ahead peak limiter (mixbus.h).
 *
 * Each frame past 16 bits gets the gain that brings its peak to CEIL, just under full scale (the rest: 1). Within the block the gain
 * comes down ahead of a peak, in a straight line over ATTACK_MS (look-ahead with no delay added: the block is all here), so the
 * turn down is a smooth fade, not a click; it never goes above what any frame needs, so nothing is ever cut. After the peak it
 * comes back up to 1 over about RELEASE_MS. Both channels share one gain, so the stereo picture holds. At a gain of 1 the
 * frame is copied as it is */
#include "mixbus.h"
#include <math.h>

#define CEIL        32000.0f                                     /* (where a limited frame goes: 0.2 dB under full scale, so no two samples sit flat on it) */
#define ATTACK_MS   2.0f
#define RELEASE_MS  120.0f
#define FULL        0.99995f                                     /* (from here up: 1, the sound as it was, bit for bit) */

static long limited;
static float lowest = 1.0f;
long mixbus_limited_frames(void) { return limited; }
float mixbus_lowest_gain(void) { return lowest; }

void mixbus_limit(mixbus_limiter *l, const int32_t *in, int16_t *out, int frames, unsigned rate)
{
    static float need[4096];
    if (frames <= 0) return;
    if (!rate) rate = 48000;
    if (l->gain <= 0.0f) l->gain = 1.0f;
    int any = 0;
    for (int i = 0; i < frames && i < 4096; i++) {
        int32_t a = in[2 * i] < 0 ? -in[2 * i] : in[2 * i], b = in[2 * i + 1] < 0 ? -in[2 * i + 1] : in[2 * i + 1];
        int32_t p = a > b ? a : b;
        need[i] = p > 32767 ? CEIL / (float)p : 1.0f;
        if (p > 32767) any = 1;
    }
    if (!any && l->gain == 1.0f) {                               /* (the usual frame: as it was) */
        for (int i = 0; i < 2 * frames; i++) out[i] = (int16_t)in[i];
        return;
    }
    int n = frames < 4096 ? frames : 4096;
    float rise = 1.0f / (ATTACK_MS * 0.001f * (float)rate);      /* (the look-ahead's slope, going back from a peak) */
    for (int i = n - 2; i >= 0; i--) if (need[i] > need[i + 1] + rise) need[i] = need[i + 1] + rise;
    float rel = 1.0f - expf(-1.0f / (RELEASE_MS * 0.001f * (float)rate));
    float g = l->gain;
    for (int i = 0; i < frames; i++) {
        float want = i < n ? need[i] : 1.0f;
        g += (1.0f - g) * rel;
        if (g >= FULL) g = 1.0f;
        if (g > want) g = want;
        if (g < 1.0f) { limited++; if (g < lowest) lowest = g; }
        for (int c = 0; c < 2; c++) {
            int32_t x = in[2 * i + c];
            if (g < 1.0f) {
                float y = (float)x * g;
                x = (int32_t)lrintf(y);
            }
            out[2 * i + c] = (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
        }
    }
    l->gain = g;
}
