/* Puck shadow: the puck's shadow in the players' shadow colour (mods/puckshadow/host/puckshadow.c). */
#pragma once
#include <stdint.h>

#define PUCKSHADOW_BUS 0xDC0000u   /* the recoloured tile on the 68k bus for the VDP's DMA (nothing else is there: fight93.h's 0xD80000, arenas.c's 0xD00000, PCS_MISC 0xD70000, rom.h's 0xDE0000 and 0xDF0000) */
void puckshadow_start(void);       /* put its art in front of spr_art_hook's (once, after fight93_start) */
void puckshadow_set(int on);       /* the Game page: 0 the cartridge's pale pink, 1 the players' shadow colour */
int puckshadow_on(void);
int puckshadow_bus(uint32_t addr, uint8_t *v);   /* a byte of the bus window: 1 when addr is in it */
