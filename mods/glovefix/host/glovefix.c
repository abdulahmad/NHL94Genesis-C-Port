/* Glove and jersey pixel fixes (the NHL 94 Genesis ROM's glovefix mod). Abdul painted the skater sprites' gloves and jersey
 * shades by hand (2026-12-16): gloves drawn in the dark jersey shade put back in black, stray glove black on the dark jersey put
 * back to its shade. glovefix_pixels.inc is the ROM mod's list (tile tx ty from to: 520 pixels in 113 sprite tiles on 71 skater
 * frames, no tile shown by a frame he did not paint), made by mods/glovefix/gen_pixels.py.
 *
 * Picture only, and no cost while the game runs: the listed pixels are written into the port's own copy of the ROM in memory
 * (rom_load's malloc'd buffer, or the window's copy), so every reader of the sprite tiles sees them, as the ROM mod's build does.
 * The cartridge's check at power on (checksum.c ValidationRoutine) adds up the ROM, so the stock bytes are put back before each
 * power on (glovefix_before_start, before Start) and the fixes written again once that check has passed: at the first vblank
 * after it (glovefix_frame, from hal_native.c's vblank), which comes after the check and before the EA screen draws. Only when
 * every listed pixel holds its "from" index in the stock tiles (a roster set's own sprite art is left as it is). The PC sprites
 * draw their players from their own templates, so it changes nothing there. Off (and VANILLA=1, where nothing sets it): the
 * cartridge's tiles. Nothing hashes the ROM after it is loaded (the CRC32 checks read the file as it is handed over).
 *
 * The same writer carries the Black eyes row (mods/eyefix/host/eyefix.c: the ROM's eyefix list, the stock sprites' eyes and
 * mouths in black): each list is its own switch, checked on its own, and the bytes written are the stock bytes with the lists
 * that are on applied in turn, so two lists that touch one byte (or one pixel: both blacken two of frame 747's eye pixels)
 * never undo each other. */
#include <stdlib.h>
#include <string.h>
#include "rom.h"
#include "rosters.h"
#include "glovefix.h"
static const struct spritefix_px glove_px[] = {
#include "glovefix_pixels.inc"
};
static const struct { const struct spritefix_px *px; const unsigned *n; } lists[SPRITEFIX_LISTS] = {
    { glove_px, NULL }, { eyefix_px, &eyefix_npx },
};
#define NGLOVE (sizeof glove_px / sizeof glove_px[0])
#define MAXPX 2048
static unsigned count(int l) { return lists[l].n ? *lists[l].n : (unsigned)NGLOVE; }

static volatile int on[SPRITEFIX_LISTS];
static const uint8_t *made_for;            /* the ROM the bytes below belong to */
static int usable[SPRITEFIX_LISTS];        /* the stock tiles hold every "from" of that list */
static int applied;                        /* the lists in the ROM now (a bit each) */
static int checked;                        /* this power on's cartridge check has passed */
static uint32_t at[MAXPX];                 /* every list's bytes' offsets, in order */
static uint8_t stock[MAXPX];
static uint16_t byte_of[SPRITEFIX_LISTS][MAXPX];   /* each listed pixel's byte (its place in at[]) */
static int nbytes;

static int cmp32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

static uint8_t *rom_rw(void) { return (uint8_t *)(uintptr_t)rom_cart; }

static uint32_t offset(uint32_t tiles, const struct spritefix_px *p)
{
    return tiles + ((uint32_t)p->tile << 5) + (uint32_t)(p->ty << 2) + (uint32_t)(p->tx >> 1);
}

static void make(void)
{
    made_for = rom_cart;
    memset(usable, 0, sizeof usable);
    nbytes = 0;
    if (!rom_cart) return;
    uint32_t tiles = ART(Spritetiles);
    if (tiles >= ROM_SIZE) return;                         /* (a roster set's own art past the cartridge: left as it is) */
    static uint32_t s[MAXPX];
    int n = 0;
    for (int l = 0; l < SPRITEFIX_LISTS; l++) {
        unsigned np = count(l);
        if (np > MAXPX || n + (int)np > MAXPX) continue;
        int ok = 1;
        for (unsigned k = 0; k < np && ok; k++) {
            const struct spritefix_px *p = &lists[l].px[k];
            uint32_t a = offset(tiles, p);
            if (a >= ROM_SIZE) { ok = 0; break; }
            uint8_t b = rom_cart[a];
            if (((p->tx & 1) ? (b & 15) : (b >> 4)) != p->from) ok = 0;   /* (not the cartridge's sprite art) */
        }
        if (!ok) continue;
        usable[l] = 1;
        for (unsigned k = 0; k < np; k++) s[n++] = offset(tiles, &lists[l].px[k]);
    }
    qsort(s, n, sizeof s[0], cmp32);
    for (int k = 0; k < n; k++) if (!nbytes || s[k] != at[nbytes - 1]) { at[nbytes] = s[k]; stock[nbytes] = rom_cart[s[k]]; nbytes++; }
    for (int l = 0; l < SPRITEFIX_LISTS; l++) {
        if (!usable[l]) continue;
        for (unsigned k = 0; k < count(l); k++) {
            uint32_t a = offset(tiles, &lists[l].px[k]);
            int i = 0, j = nbytes - 1;
            while (at[(i + j) / 2] != a) { if (at[(i + j) / 2] < a) i = (i + j) / 2 + 1; else j = (i + j) / 2 - 1; }
            byte_of[l][k] = (uint16_t)((i + j) / 2);
        }
    }
}

/* the stock bytes with every list in mask applied, in turn */
static void put(int mask)
{
    static uint8_t b[MAXPX];
    memcpy(b, stock, (size_t)nbytes);
    for (int l = 0; l < SPRITEFIX_LISTS; l++) {
        if (!(mask >> l & 1)) continue;
        for (unsigned k = 0; k < count(l); k++) {
            const struct spritefix_px *p = &lists[l].px[k];
            uint8_t *x = &b[byte_of[l][k]];
            *x = (p->tx & 1) ? (uint8_t)((*x & 0xF0) | p->to) : (uint8_t)((p->to << 4) | (*x & 15));
        }
    }
    uint8_t *rom = rom_rw();
    for (int k = 0; k < nbytes; k++) rom[at[k]] = b[k];
    applied = mask;
}

/* the ROM as it should be now: the lists that are on (and usable) once the check has passed, else the stock bytes */
static void sync(void)
{
    if (rom_cart != made_for) { applied = 0; make(); }
    int want = 0;
    if (checked) for (int l = 0; l < SPRITEFIX_LISTS; l++) if (on[l] && usable[l]) want |= 1 << l;
    if (want != applied) put(want);
}

void spritefix_set(int list, int v) { if (list >= 0 && list < SPRITEFIX_LISTS) { on[list] = v != 0; sync(); } }
int spritefix_on(int list) { return list >= 0 && list < SPRITEFIX_LISTS && on[list]; }
void glovefix_set(int v) { spritefix_set(SPRITEFIX_GLOVE, v); }
int glovefix_on(void) { return spritefix_on(SPRITEFIX_GLOVE); }

void glovefix_before_start(void)
{
    if (applied) put(0);
    checked = 0;
}

void glovefix_frame(void)
{
    if (checked) return;
    checked = 1;
    sync();
}
