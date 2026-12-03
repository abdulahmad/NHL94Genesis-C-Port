/* Hat trick hats beside the cartridge game (native/hats.c, RULE_HATS): NHL 94 SNES's throws and its own hat sprites, from the
 * player's NHL 94 SNES ROM beside the program. */
#pragma once
#include <stdint.h>
struct mdrt_vdp;

void hats_start(void);                       /* hook the game (hat_hook) and look for the ROM beside the program (a thread) */
void hats_wait(void);                        /* (headless) until the search ends */
int hats_searched(void);
int hats_found(void);                        /* 1 when the ROM was read (after the search) */
int hats_load_file(const char *path);        /* testing: a ROM read in place of the search; 1 when it was read */
int hats_active(void);                       /* 1 while hats are out (after a home hat trick, until the face off) */
void hats_present(const struct mdrt_vdp *vdp, uint32_t *pic, int w, int h, int pitch);   /* draw the hats over a finished picture */
void hats_sheet(uint32_t *out, int w, int h);   /* testing: the ten SNES frames on one sheet (after hats_load_file) */
