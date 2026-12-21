/* Glove and jersey pixel fixes: Abdul's hand-painted skater sprite pixels (mods/glovefix/host/glovefix.c), and the writer the
 * Black eyes row shares (mods/eyefix/host). */
#pragma once
#include <stdint.h>

struct spritefix_px { uint16_t tile; uint8_t tx, ty, from, to; };   /* a sprite tile pixel: tile, x, y in it, stock index, new one */
enum { SPRITEFIX_GLOVE, SPRITEFIX_EYES, SPRITEFIX_LISTS };
extern const struct spritefix_px eyefix_px[];   /* mods/eyefix/host/eyefix.c */
extern const unsigned eyefix_npx;
void spritefix_set(int list, int on);           /* one list on or off */
int spritefix_on(int list);

void glovefix_set(int on);          /* the Game page: 0 the cartridge's sprites, 1 with the fixes */
int glovefix_on(void);
void glovefix_before_start(void);  /* before each power on (Start): the stock bytes back, for the cartridge's check */
void glovefix_frame(void);         /* each vblank: the first after a power on writes the fixes, once the check has passed */
