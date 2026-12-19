/* A second bank of 2048 tiles for the native port's mods (docs/RENDERING.md "The second tile bank").
 *
 * The cartridge's VRAM holds 2048 tiles and a map word names one by 11 bits, so a screen whose tiles are all taken (the rink with a
 * whole-circle crest, the PC benches' men and the NHL 92 score box all on) has no room for one more: a mod that took tiles there
 * pushed the game's own (the face off's close-up) into plane B's map. The native port has room to spare, so a mod's own tiles go
 * into this bank instead and never touch the cartridge's VRAM.
 *
 * A map cell shows a bank tile when a mod wrote it through xbank_word: the word it writes to VRAM is the cell's attributes (priority,
 * palette, flips) with tile 0, and the bank remembers the cell's address, that word and the bank tile. The cell shows the bank tile
 * for as long as VRAM still holds that word there; anything the game writes over it (the eraser, a new screen) ends it, with no
 * hook in the VDP. The game itself never sees the bank: what it reads back is the VDP's own.
 *
 * The one renderer draws it: vdpstack builds the planes with the bank's tiles in their cells, and xbank_fix (compose_layers' first
 * step, before any layer) puts those pixels into the game's picture from vdpstack's layers, by the VDP's own priority rules. A layer
 * that reads tiles itself asks xbank_tile_at for a cell's bank tile. A state carries the bank (state.c). */
#ifndef XBANK_H
#define XBANK_H
#include <stddef.h>
#include <stdint.h>

struct mdrt_vdp;

#define XBANK_TILES 2048
/* the bank's tiles a mod owns (each mod its own range) */
#ifndef XBANK_SCORE92
#define XBANK_SCORE92 0                 /* the NHL 92 score box's two logos: 8 (mods/scorebox92; also in src/rules.h) */
#endif

/* the bank's tiles first .. first + n - 1 = data (32 bytes a tile, the VDP's 4 bits a pixel) */
void xbank_tiles(int first, const uint8_t *data, int n);
/* the map word about to be written at the VDP's address (a mod's vdp_data next): the cell shows bank tile (w & 0x7FF) with w's
 * attributes. Returns the word to write */
uint16_t xbank_word(uint16_t w);
/* the bank tile that the cell at VRAM address addr shows (e: the word VRAM holds there), or -1 */
int xbank_tile_at(const struct mdrt_vdp *v, uint32_t addr, uint16_t e);
/* the cell at dst (a copy of the VDP that moved the word at src there: wide.c's 16:9 windows) shows what src's does */
void xbank_copy(uint32_t src, uint32_t dst);
/* a plane cell's pixel x, y (0-7, before e's flips): e the word VRAM holds at addr; the bank's tile when the cell shows one, else
 * VRAM's. The one tile lookup for a layer that reads plane tiles itself */
int xbank_cell_pixel(const struct mdrt_vdp *v, uint32_t addr, uint16_t e, int x, int y);
/* whether the cell at addr (e the word there) shows any pixel: its tile, the bank's or VRAM's, not all 0 */
int xbank_cell_drawn(const struct mdrt_vdp *v, uint32_t addr, uint16_t e);
/* pixel x, y (0-7, before e's flips) of bank tile t: its colour index 0-15 */
int xbank_pixel(int t, uint16_t e, int x, int y);
/* whether any cell shows a bank tile (nothing to do when none) */
int xbank_any(void);
/* compose_layers' first step: the game's picture pic (ARGB, w x h, rows pitch apart) with the bank's cells drawn */
void xbank_fix(const struct mdrt_vdp *v, uint32_t *pic, int w, int h, int pitch);
/* a state's: the bank's cells and tiles (out NULL: the size); load: size 0 = none (an older state) */
size_t xbank_save(uint8_t *out);
int xbank_load(const uint8_t *in, size_t size);

#endif
