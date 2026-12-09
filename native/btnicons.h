/* Button icons (the Game page's row): the buttons the game's screens name (the instant replay's panel and its options box, the
 * line change box, the name entry screen's help, the roster's "A - Switch Teams") drawn as a PlayStation's or an Xbox's, by
 * position (A Square / X, B Cross / A, C Circle / B, Start Options / Menu), or as the pad in use shows them (Auto). The game, its
 * RAM and the VDP are never written: native/btnicons.c finds the screens' cells on plane A and the window and draws over them. */
#pragma once
#include <stdint.h>

struct mdrt_vdp;
enum { BTNICONS_GENESIS, BTNICONS_PS, BTNICONS_XBOX, BTNICONS_AUTO };
void btnicons_set(int v);                  /* the Game page: BTNICONS_* (Genesis: the cartridge's) */
int btnicons_on(void);
/* the pad last pressed (Auto): its kind, BTNICONS_GENESIS for a keyboard or a Sega pad. pad_kind: an SDL_GameController's */
void btnicons_pad(int kind);
int btnicons_pad_kind(void *sdl_game_controller);
int btnicons_now(void);                    /* the set drawn now: BTNICONS_GENESIS .. BTNICONS_XBOX */
int btnicons_for(int kind);                /* the set for a pad of that kind (btnicons_pad_kind): the row's, or under Auto the kind */
/* a 4:3 picture (w x h, rows pitch apart): the icons over the game's cells */
void btnicons_present(const struct mdrt_vdp *v, uint32_t *pic, int w, int h, int pitch);
/* the 16:9 instant replay's moved icon and banner (wide.c rw_windows / rw_draw): the targets found on the VDP before they are moved,
 * then each pixel of a moved window cell (row r, column x, px, py in it): 0 the tile's own, 1 nothing (what is beneath), 2 *rgb */
void btnicons_rw_find(const struct mdrt_vdp *orig);
int btnicons_rw_px(int r, int x, int px, int py, uint32_t *rgb);
