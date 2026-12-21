/* Black eyes (the NHL 94 Genesis ROM's eyefix mod, Abdul 2026-12-21). The cartridge draws its rink sprites' eyes and mouths
 * with whatever index sits there in the team's palette line, mostly 13, the darkest helmet / jersey shade: light grey or white
 * on a white team, dark red on Chicago's away. eyefix_pixels.inc is the ROM mod's list (tile tx ty from to: 355 pixels in 242
 * sprite tiles on 234 frames, each put in black, index 2; no tile pixel another frame shows as anything else), made by
 * mods/eyefix/gen_pixels.py.
 *
 * Picture only, and no cost while the game runs: the glovefix writer (mods/glovefix/host/glovefix.c) puts the pixels into the
 * port's copy of the ROM in memory once the cartridge's check at power on has passed, and the stock bytes back before each
 * power on, only when every listed pixel holds its "from" index in the stock tiles. With the PC sprites it changes nothing
 * (they draw their own eyes). Off (and VANILLA=1, where nothing sets it): the cartridge's eyes. */
#include "glovefix.h"
#include "eyefix.h"

const struct spritefix_px eyefix_px[] = {
#include "eyefix_pixels.inc"
};
const unsigned eyefix_npx = sizeof eyefix_px / sizeof eyefix_px[0];

void eyefix_set(int on) { spritefix_set(SPRITEFIX_EYES, on); }
int eyefix_on(void) { return spritefix_on(SPRITEFIX_EYES); }
