/* Glove and jersey pixel fixes: Abdul's hand-painted skater sprite pixels (mods/glovefix/host/glovefix.c). */
#pragma once
#include <stdint.h>

void glovefix_set(int on);          /* the Game page: 0 the cartridge's sprites, 1 with the fixes */
int glovefix_on(void);
void glovefix_before_start(void);  /* before each power on (Start): the stock bytes back, for the cartridge's check */
void glovefix_frame(void);         /* each vblank: the first after a power on writes the fixes, once the check has passed */
