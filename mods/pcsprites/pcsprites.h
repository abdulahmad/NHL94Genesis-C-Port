/* mods/pcsprites: what its own files share (mod core, host, the vanilla build's stubs), kept out of src/ */
#pragma once
#include <stdint.h>

const uint8_t *pcs_fo_face(uint16_t *start);         /* (RULE_FACEOFF_PC: [179][64] the close-up's chars' PC face pixels, (k + 1) | side << 4, NULL none) */
const uint8_t *pcs_fo_full(uint16_t *start);         /* (RULE_FACEOFF_PC 2: [179][64] the close-up's chars' jersey pixels, 0x80 | side << 6 | (PC colour - $90), NULL none) */
uint32_t pcs_fo_colour(int side, int v);             /* (side's jersey's NHL 95 PC colour v, $80-$BF: 0xFFRRGGBB, 0 none) */

/* the jerseys in full colour (the Game page's Colours, mods/pcsprites/pcsprites.c): per video RAM char, what addframe2 sent there */
struct pcs_fchar { uint32_t hash; uint8_t side, pc[64]; };   /* (hash 0: nothing noted; pc: each pixel's NHL 95 PC colour, 0xFF none) */
const struct pcs_fchar *pcs_full_chars(void);         /* ([2048] by char, NULL: no full-colour data or PC sprites off) */
uint32_t pcs_side_colour(int side, int v);            /* (side's jersey now: its NHL 95 PC colour v, $80-$BF: 0xFFRRGGBB, 0 none) */
uint32_t pcs_tile_hash(const uint8_t *b);             /* (a char's 32 bytes, never 0) */
