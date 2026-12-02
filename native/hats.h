/* Hat trick hats beside the cartridge game (native/hats.c, RULE_HATS). */
#pragma once
#include <stdint.h>
struct mdrt_vdp;

void hats_start(void);                       /* hook the game (hat_hook) */
int hats_active(void);                       /* 1 while hats are out (after a home hat trick, until the face off) */
void hats_present(const struct mdrt_vdp *vdp, uint32_t *pic, int w, int h, int pitch);   /* draw the hats over a finished picture */
void hats_sheet(uint32_t *out, int w, int h);   /* testing: every hat's picture on one sheet */
