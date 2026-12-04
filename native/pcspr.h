#ifndef PCSPR_H
#define PCSPR_H
#include <stdint.h>

void pcspr_start(void);                    /* look for NHL 95 PC's sprite banks (000_049.PPV ...) beside the program or on its disc (a thread) and hook the game */
void pcspr_wait(void);                     /* (headless) until the search ends */
int pcspr_searched(void);
int pcspr_found(void);                     /* 1 when the sprites were read (after the search) */
void pcspr_ref_set(int on);               /* the Game page: the referee on the ice (NHL 95 PC's frames) */
void pcspr_ref_phys_set(int on);              /* the Game page: the referee bumped by skaters (NHL 95 PC's checkcx), only in the picture */
void pcspr_logo_set(int on);              /* the Game page: NHL 95 PC's centre ice logos in place of the cartridge's */
int pcspr_logos(void);                    /* 1 when the disc had them (after the search) */
int pcspr_pc_frame(int fr);                 /* a cartridge frame's NHL 95 PC frame (-1 none): the skates' sounds, native/pcsfx.c */
int pcspr_skater(int tm, int which, int side, uint32_t *out, int ow, int oh);   /* the select-sides screen's skater in a jersey (0, -1 none) */
int pcspr_gen_found(void);
int pcspr_clip_report(void);              /* (PCSPR_CLIPCHECK) the sprite pictures whose pixels reach an edge of their box: their count */
void pcspr_gen_report(void);              /* (PCPOSES_REPORT) the PC frames the port can show the cartridge has none of, and their pictures */                 /* 1 when that backport was read (after the search) */
int pcspr_on(void);                        /* 1: the PC's skater sprites are on and were found */
void pcspr_set(int on);                    /* the Game page: 0 off (the cartridge's sprites), 1 on (the PC's, the cartridge's where the PC has none) */
struct mdrt_vdp;
void pcspr_present(const struct mdrt_vdp *vdp, const uint16_t *px, int pitch_px, uint32_t *pic, int w, int h, int pitch);   /* draw the PC's sprites over a finished picture (px: its VDP colours) */
/* pcspr_present and then white ice (whiteice_present), through a fade as without one, faded as the picture is (the window and the shots: in place of the two) */
void pclayers_present(const struct mdrt_vdp *vdp, const uint16_t *px, int pitch_px, uint32_t *pic, int w, int h, int pitch);
void pclayers_sides(const struct mdrt_vdp *vdp, uint32_t *out, int opitch, int M, int w, int h);   /* the 16:9 sides' bench players and floors (wide.c) */
uint32_t pclayers_rgb(const struct mdrt_vdp *vdp, int i);   /* colour RAM entry i as the picture shows it (white ice, the fade): the 16:9 sides */
/* after pclayers_present, for the layers drawn over the picture after it (logocolor.c: the centre ice under the players): the VDP
 * as the picture shows it (without the cartridge sprites the PC's skaters replaced; NULL: the VDP given), and the pixels (320 a
 * row) the PC's skaters, referee, presenter, bench players and LED boxes drew (NULL: none) */
const struct mdrt_vdp *pclayers_vdp(void);
int pcspr_unmatched(void);                  /* the hook's men this frame found in no sprite table: the cartridge's show (tools/presencecheck.py) */
const uint8_t *pclayers_drawn(void);
void pclayers_bench_audit(const struct mdrt_vdp *vdp, const uint32_t *pic, int w, int h, int pitch, int *painted, int *ice);   /* (a test's: tools/benchcheck.py) */
/* (after pclayers_present) the pixels (320 a row) of the pictures standing on the rink: the PC's skaters, goalies, referee, presenter,
 * the poses in the cartridge's style (NULL: none). The 4:3 crop of a 16:9 rink (wide.c) takes these from the picture */
const uint8_t *pclayers_sprites(void);
/* the game's fade as pclayers_present found it this frame: colour RAM entry i as it is without the fade (white ice too), and a colour
 * without the fade as the fade shows it now (logocolor.c: its pictures blended over the colours the fade comes from, then faded alike) */
uint32_t pclayers_unfaded(const struct mdrt_vdp *vdp, int i);
uint32_t pclayers_faded(uint32_t c);
void pclayers_mask_begin(const struct mdrt_vdp *vdp);   /* (hats.c) the masks below for this frame's VDP */
int pclayers_mask_low(int x0, int y0, int w, int h, int sw, int sh, uint8_t *out);   /* where a box shows as the last low sprite: out[y * 320 + x]; 0 unknown */
int pclayers_held(void);                     /* (after pclayers_present's start) a game's frame shown again: the game took longer than a frame */
int pclayers_rink(void);                     /* the rink is on the screen (play, a held frame, the pause's fade out, a fade of the rink): every overlay's test */
#endif
