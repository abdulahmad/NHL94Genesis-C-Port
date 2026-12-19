/* mods/pcsprites: what its own files share (mod core, host, the vanilla build's stubs), kept out of src/ */
#pragma once
#include <stdint.h>

const uint8_t *pcs_fo_face(uint16_t *start);         /* (RULE_FACEOFF_PC: [179][64] the close-up's chars' PC face pixels, (k + 1) | side << 4, NULL none) */
const uint8_t *pcs_fo_full(uint16_t *start);         /* (RULE_FACEOFF_PC 2: [179][64] the close-up's chars' jersey pixels, 0x80 | side << 6 | (PC colour - $90), NULL none) */
uint32_t pcs_fo_colour(int side, int v);             /* (side's jersey's NHL 95 PC colour v, $80-$BF: 0xFFRRGGBB, 0 none) */
