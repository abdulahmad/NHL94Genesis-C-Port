/* The animations of mods/moves.c, built in mods/anims.c: each is SPA MOD_SPA + its number * MA_STRIDE (src/rules.h). The numbers
 * the game leaves out are an extension's (anims_ext), kept as they were so that states and replays read the same. */
#pragma once
#include "rules.h"

enum {
    MA_FAKEF_G = 2, MA_FAKEB_G,           /* NHL 95 Genesis's fake shots (frames95.asm SPAfakeshotf, SPAfakeshotb) */
    MA_DROP_G, MA_DROPB_G,                /* 95G's drop pass, forehand and backhand (SPAdroppass, SPApassb2) */
    MA_COUNT = 31                         /* (0, 1 and 6 on: an extension's) */
};
static inline int ma_port(int n) { return n >= MA_FAKEF_G && n <= MA_DROPB_G; }
#define MA_STRIDE 0x200                       /* (the table bytes each: 95G's fake shots take 306) */
#define MA_SPA(n) ((uint16_t)(MOD_SPA + (n) * MA_STRIDE))
static inline int ma_of(uint16_t spa) { return spa >= MOD_SPA && spa < MOD_SPA + MA_COUNT * MA_STRIDE ? (int)((spa - MOD_SPA) / MA_STRIDE) : -1; }
