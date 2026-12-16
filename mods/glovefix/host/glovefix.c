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
 * cartridge's tiles. Nothing hashes the ROM after it is loaded (the CRC32 checks read the file as it is handed over). */
#include <stdlib.h>
#include <string.h>
#include "rom.h"
#include "rosters.h"
#include "glovefix.h"
static const struct { uint16_t tile; uint8_t tx, ty, from, to; } px[] = {
#include "glovefix_pixels.inc"
};
#define NPX (sizeof px / sizeof px[0])

static volatile int on;
static const uint8_t *made_for;            /* the ROM the bytes below belong to */
static int usable;                         /* the stock tiles hold every "from" */
static int applied;                        /* the fixes are in the ROM now */
static int checked;                        /* this power on's cartridge check has passed */
static uint32_t at[NPX];                   /* the fixed bytes' offsets, in order */
static uint8_t stock[NPX], fixed[NPX];
static int nbytes;

static int cmp32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

static uint8_t *rom_rw(void) { return (uint8_t *)(uintptr_t)rom_cart; }

static void make(void)
{
    made_for = rom_cart;
    usable = 0;
    nbytes = 0;
    if (!rom_cart) return;
    uint32_t tiles = ART(Spritetiles);
    if (tiles >= ROM_SIZE) return;                         /* (a roster set's own art past the cartridge: left as it is) */
    uint32_t a[NPX];
    for (unsigned k = 0; k < NPX; k++) {
        a[k] = tiles + ((uint32_t)px[k].tile << 5) + (uint32_t)(px[k].ty << 2) + (uint32_t)(px[k].tx >> 1);
        if (a[k] >= ROM_SIZE) return;
        uint8_t b = rom_cart[a[k]];
        if (((px[k].tx & 1) ? (b & 15) : (b >> 4)) != px[k].from) return;   /* (not the cartridge's sprite art) */
    }
    uint32_t s[NPX];
    for (unsigned k = 0; k < NPX; k++) s[k] = a[k];
    qsort(s, NPX, sizeof s[0], cmp32);
    int n = 0;
    for (unsigned k = 0; k < NPX; k++) if (!n || s[k] != at[n - 1]) { at[n] = s[k]; stock[n] = fixed[n] = rom_cart[s[k]]; n++; }
    for (unsigned k = 0; k < NPX; k++) {
        int i = 0, j = n - 1;
        while (at[(i + j) / 2] != a[k]) { if (at[(i + j) / 2] < a[k]) i = (i + j) / 2 + 1; else j = (i + j) / 2 - 1; }
        uint8_t *b = &fixed[(i + j) / 2];
        *b = (px[k].tx & 1) ? (uint8_t)((*b & 0xF0) | px[k].to) : (uint8_t)((px[k].to << 4) | (*b & 15));
    }
    nbytes = n;
    usable = 1;
}

static void put(int fixes)
{
    uint8_t *rom = rom_rw();
    const uint8_t *src = fixes ? fixed : stock;
    for (int k = 0; k < nbytes; k++) rom[at[k]] = src[k];
    applied = fixes;
}

/* the ROM as it should be now: the fixes once the check has passed and the option is on, else the stock bytes */
static void sync(void)
{
    if (rom_cart != made_for) { applied = 0; make(); }
    if (!usable) return;
    int want = on && checked;
    if (want != applied) put(want);
}

void glovefix_set(int v) { on = v != 0; sync(); }
int glovefix_on(void) { return on; }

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
