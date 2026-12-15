/* Puck shadow option (the NHL 94 Genesis ROM's puckshadow mod). The cartridge draws the puck's shadow (SPFpuck, frame 394: one
 * 8 x 8 piece) in the rink's palette line 0, colour 8: a pale pink (216, 180, 180) on the ice. The players' shadows are their
 * team palette's colour 15, a mid blue ($A84). On: the shadow is drawn in palette line 2, its colour 8 pixels as colour 15, so
 * it is the same mid blue as a player's shadow (the ROM's mod changes the frame's piece and tile the same way).
 *
 * Picture only: the frame's piece and its 32 bytes of tile are the host's, through spr_art_hook (video.c's addframe2 takes
 * them as it takes NHL 93's fight frames, fight93.c) and the bus window at PUCKSHADOW_BUS; the game's RAM is not touched, so
 * saved states, replays and online play are the same with it on or off. Off (and VANILLA=1, where nothing sets it): the
 * cartridge's piece and tile. */
#include <string.h>
#include "game.h"
#include "rom.h"
#include "rosters.h"
#include "symbols_gen.h"
#include "puckshadow.h"

static volatile int on;
static int (*prev)(uint16_t frame, const uint8_t **pieces, int *n, uint32_t *tiles);
static uint8_t piece[8], tile[32];
static uint32_t made_from = 0xFFFFFFFFu;   /* (the Spritetiles address the tile was made from: a roster set may bring its own art) */
static int good;

void puckshadow_set(int v) { on = v != 0; }
int puckshadow_on(void) { return on; }

/* frame 394's piece and tile from the art in use, line 0 colour 8 made line 2 colour 15; 0 when the frame is not one 8 x 8
 * line 0 piece (another art's puck: left as it is) */
static int make(void)
{
    uint32_t tiles = ART(Spritetiles);
    if (tiles == made_from) return good;
    made_from = tiles;
    good = 0;
    const uint8_t *a2 = rom_ptr(ART(Sprites) + rd32(rom_ptr(ART(Sprites)) + 4));
    unsigned idx = SYM_SPFpuck * 2u;
    if (!((int16_t)idx < (int16_t)rd16(a2 + 2))) return 0;   /* (as addframe2) */
    if (rd16(a2 + idx + 2) - rd16(a2 + idx) != 8) return 0;   /* (one piece) */
    const uint8_t *p = a2 + rd16(a2 + idx);
    uint16_t attr = rd16(p + 6);
    if ((attr & 0x6000) || p[7] != 0) return 0;               /* (palette line 0, 8 x 8) */
    memcpy(piece, p, 8);
    piece[4] = piece[5] = 0;                                  /* (its tile: the window's first) */
    attr |= 0x4000;
    piece[6] = (uint8_t)(attr >> 8);
    const uint8_t *t = rom_ptr(tiles + ((uint32_t)rd16(p + 4) << 5));
    for (int k = 0; k < 32; k++) {
        uint8_t hi = t[k] >> 4, lo = t[k] & 15;
        if (hi == 8) hi = 15;
        if (lo == 8) lo = 15;
        tile[k] = (uint8_t)(hi << 4 | lo);
    }
    return good = 1;
}

static int art(uint16_t frame, const uint8_t **pieces, int *n, uint32_t *tiles)
{
    if (on && frame == SYM_SPFpuck && make()) {
        *pieces = piece;
        *n = 1;
        *tiles = PUCKSHADOW_BUS;
        return 1;
    }
    return prev ? prev(frame, pieces, n, tiles) : 0;
}

void puckshadow_start(void)
{
    if (spr_art_hook == art) return;
    prev = spr_art_hook;
    spr_art_hook = art;
}

int puckshadow_bus(uint32_t addr, uint8_t *v)
{
    if (!on || addr < PUCKSHADOW_BUS || addr - PUCKSHADOW_BUS >= sizeof tile) return 0;
    *v = tile[addr - PUCKSHADOW_BUS];
    return 1;
}
