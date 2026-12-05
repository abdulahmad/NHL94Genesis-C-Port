/* The animations NHL 95 Genesis's moves need (mods/moves.c), in the 94 cartridge's SPAlist format (8 direction offsets from the
 * table, an attribute word, then frame / time pairs ending in a negative time; updateanim reads them through spa_table): the fake
 * shots and the drop passes, the cartridge's own swing frames (NHL 95 has the same ones). Their numbers are mods/anims.h's; the
 * other numbers from MOD_SPA, and the frames from MODF_BASE, are an extension's (src/rules.h anims_ext; mods/cartridge.c none). */
#include "game.h"
#include "rom.h"
#include "rules.h"
#include "symbols_gen.h"
#include "anim_gen.h"
#include "anims.h"
#include <string.h>

static uint8_t tab[MA_COUNT][MA_STRIDE];
static uint8_t *cur;
static int cur_at;

static void put(uint8_t *t, int at, int v) { t[at] = (uint8_t)((uint16_t)v >> 8); t[at + 1] = (uint8_t)v; }
static void begin(int n) { cur = tab[n]; memset(cur, 0, MA_STRIDE); cur_at = 0x12; put(cur, 0x10, 0); }
static void dir(int d) { put(cur, d * 2, cur_at); }
static void add(int fr, int t) { if (cur_at + 4 <= MA_STRIDE) { put(cur, cur_at, fr); put(cur, cur_at + 2, t); cur_at += 4; } }

static void anims_init(void)
{
    static int done;
    if (done) return;
    done = 1;
    const int sw = SPFswing;
    /* NHL 95 Genesis's: the whole swing, faster, ending without the puck leaving (frames95.asm SPAfakeshotf / b) */
    static const int8_t gf[9] = { 2, 1, 0, 0, 1, 2, 3, 4, 5 }, gb[9] = { 3, 4, 5, 5, 5, 4, 3, 2, 1 };
    begin(MA_FAKEF_G);
    for (int d = 0; d < 8; d++) { dir(d); for (int k = 0; k < 9; k++) add(sw + 6 * d + gf[k], k < 8 ? 3 : -8); }
    begin(MA_FAKEB_G);
    for (int d = 0; d < 8; d++) { dir(d); for (int k = 0; k < 9; k++) add(sw + 6 * d + gb[k], k < 8 ? 3 : -8); }
    /* 95G's drop passes (SPAdroppass; SPApassb2 is 95's own backhand swing, the 94 cartridge's backhand is its forehand frames
     * back to front, as SPApassb) */
    begin(MA_DROP_G);
    for (int d = 0; d < 8; d++) { dir(d); add(sw + 6 * d + 2, 4); add(sw + 6 * d + 3, -20); }
    begin(MA_DROPB_G);
    for (int d = 0; d < 8; d++) { dir(d); add(sw + 6 * d + 3, 4); add(sw + 6 * d + 2, 4); add(sw + 6 * d + 2, -10); }
}

const uint8_t *mod_spa_table(uint16_t spa)
{
    anims_init();
    int n = ma_of(spa);
    if (n >= 0 && ma_port(n)) return tab[n];
    const uint8_t *t = anims_ext ? anims_ext->table(n) : NULL;   /* (an extension's) */
    return t ? t : tab[MA_FAKEF_G];
}

uint16_t mod_frame(uint16_t fr) { return anims_ext ? anims_ext->frame(fr) : fr; }
