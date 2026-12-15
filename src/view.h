/* The wide view (RULE_VIEW): the rink 320 pixels wide (40 columns) instead of the cartridge's
 * 256. What the game places for 256 (plane A's overlays and scoreboard, the sprites) moves
 * VIEW_SHIFT to the right, to the middle; the rink, 384 pixels wide, shows all but 64 of them,
 * so the picture's camera (view_cam) goes VIEW_HPOS either way instead of $3C. The pause screen
 * (the window plane, which cannot scroll) is 256 wide as on the cartridge, as are the screens away
 * from the rink.
 *
 * RULE_VIEW 1 (what 16:9 Widescreen gives) is the picture alone: the game plays by the cartridge's
 * 256, its camera (Hpos) going $3C either way and its players off screen where the cartridge's
 * are (a pad's goalie taken as on the cartridge); only the picture is wide. */
#pragma once
#include "game.h"
#include "rules.h"
#include "symbols_gen.h"

#define VIEW_SHIFT 32
#define VIEW_HPOS 0x20

/* the picture is the wide view's (RULE_VIEW 1) */
static inline int view_wide(void) { return RULE(RULE_VIEW) != 0; }
/* the picture's extra room each side, for what is drawn (sprites, the crowd, the arrows) */
static inline int16_t view_more(void) { return view_wide() ? VIEW_SHIFT : 0; }
/* the picture's camera: the game's Hpos, kept within the wide picture's reach (VIEW_HPOS) in the wide view.
 * What is drawn on the rink goes by this; what is played, by Hpos */
static inline int16_t view_cam(void)
{
    int16_t h = (int16_t)g.Hpos;
    if (!view_wide()) return h;
    return h > VIEW_HPOS ? VIEW_HPOS : h < -VIEW_HPOS ? (int16_t)-VIEW_HPOS : h;
}
/* a shorter rink (rules.h rink_size's cut): how far the picture has the rink's (x, y) nearer the red line than the game does */
static inline int16_t view_cut(int16_t x, int16_t y)
{
#ifdef NHL94_VANILLA
    (void)x; (void)y; return 0;
#else
    const struct rink_size *r = rink_size();
    if (!r || !r->cutd) return 0;
    int16_t ax = x < 0 ? (int16_t)-x : x, a = y < 0 ? (int16_t)-y : y;
    int16_t c = ax <= r->side + 8 ? r->cut : r->cuts;
    /* (the near side's length below the red line; the reverse angle has y and the camera turned: its near side is the far one) */
    int16_t d = r->cutdn && (y < 0) != ((g.sflags4 & HI(4)) != 0) ? r->cutdn : r->cutd;
    int16_t s = a < c ? 0 : a >= c + d ? d : (int16_t)(a - c);
    return y < 0 ? (int16_t)-s : s;
#endif
}
/* the picture's y of the rink's (x, y), and of the camera (Vpos): what is drawn goes by these; what is played, by Ypos and Vpos */
static inline int16_t view_y(int16_t x, int16_t y) { return (int16_t)(y - view_cut(x, y)); }
static inline int16_t view_vpos(void) { return view_y(0, (int16_t)g.Vpos); }
/* the side view's place in the wide view (SetHor's Hscroll, and its plane B cleared beside it): the 256-wide horizontal rink in the
 * middle of the 40 columns (the penalty screen, and the side view again after a pause), at the left in the pause's 32 columns (sfpz).
 * Not the rink's shift by df32c alone: SetHor sets sfhor first, so the penalty screen after a fight stood at the left of the 320
 * with the rink's own tiles beside it (Abdul 2026-12-02). view_shift() gives this in the side view, so its sprites go with it */
static inline int16_t view_hor_shift(void)
{
    return view_wide() && (g.disflags & HI(df32c)) && !(g.sflags & HI(sfpz)) ? VIEW_SHIFT : 0;
}
/* the shift of what is placed for 256: while the rink is up (the game's 40 columns, df32c); in the side view (the pause screen, the
 * penalty screen: sfhor), the side view's own (view_hor_shift). Whatever interrupt runs: the pause's fade out runs on Pausemode's (sfpz set as it starts, the rink still on
 * the screen) and the end of a period's on the fades-only one (forceblack, vb2); going by the game's own interrupt put the windows (the
 * face off window, the line change box, the referee's) back at their 4:3 places for those fades (Abdul 2026-11-30) */
static inline int16_t view_shift(void)
{
    /* (not in the instant replay: it stays in the cartridge's 32 columns, the 16:9 sides drawn round it by native/wide.c, so
     * shifting its rink and sprites 32 to the right put the picture 32 pixels left of the game's: at the rink's left end the
     * left side showed the plane past the rink's map as junk, Abdul 2026-12-03) */
    if (g.sflags & HI(sfhor)) return view_hor_shift();   /* (the side view: its sprites go with its rink, which SetHor puts in the middle of the 320.
                                                         * At 0 the skaters and the men in the box stood 32 pixels left of the boards, the referee and
                                                         * the box door, Abdul 2026-12-05; in the pause's 32 columns both are at the left) */
    return view_wide() && (g.disflags & HI(df32c)) && !(g.sflags2 & HI(sf2replay)) ? VIEW_SHIFT : 0;
}
/* the clock box and the score box (plane A's rows VIEW_BOX_ROW on, at the left and the right of the
 * 256 the game places them for) keep their gaps to the screen's edges in the wide view: VIEW_SHIFT
 * further out each. Those rows of plane A scroll by VIEW_BOX_SCROLL instead of VIEW_SHIFT (the
 * scroll is by 8 lines in the wide view), and column x of them (64 columns) is drawn at the
 * column this gives: the left third at the screen's left edge, the right third at its right edge,
 * between them as placed. No run of a row wraps. */
/* the zamboni's crossing (in quarter pixels) VIEW_SHIFT further out each way in the wide view, so that a
 * 16:9 picture's sides (native/wide.c: the pause screen's 32 pixels a side) see it come in and go out whole */
static inline uint16_t view_zam_more(void) { return view_wide() ? VIEW_SHIFT * 4 : 0; }
#define VIEW_BOX_ROW 22
#define VIEW_BOX_SCROLL 96
static inline int view_boxes(void) { return view_wide() && (g.disflags & HI(df32c)) && !(g.sflags & HI(sfhor)); }
static inline uint16_t view_box_col(uint16_t x, uint16_t y)
{
    if (!view_boxes() || y < VIEW_BOX_ROW || y > 27 || x >= 32) return x;
    if (x < 12) return (uint16_t)(x + 52);
    if (x >= 20) return (uint16_t)(x - 4);
    return (uint16_t)(x - 8);
}
/* a column of a frame (Framer) on the boxes' rows: as view_box_col, but on the first of them (VIEW_BOX_ROW, which holds only the lower
 * line change box, at the right) while that box is not up, every column stays where the rows above show it (the scroll there is
 * VIEW_BOX_SCROLL, 8 columns more than VIEW_SHIFT): the Stars of the Game box's bottom row is on it */
static inline uint16_t view_frame_col(uint16_t x, uint16_t y)
{
    if (view_boxes() && y == VIEW_BOX_ROW && x < 32 && !(g.sflags3 & (1 << sf3llcs))) return (uint16_t)((x - 8) & 63);
    return view_box_col(x, y);
}
void view_rows_scroll(void);    /* plane A's scroll of each 8 lines, for the rink as it is now */
/* Widescreen (native/wide.c): the full-width pictures dobitmap drew (the screens' backdrops), by
 * screen row, so the sides can carry them on. Not game state: only the picture reads it */
struct view_row { uint32_t map; uint16_t maprow, start, attr, vram, colshift; };
extern struct view_row view_rows[32];
void view_note_rows(uint32_t map, uint16_t maprow, uint16_t rows, uint16_t start, uint16_t attr);    /* plane A's scroll of each 8 lines, for the rink as it is now */
/* the rink's screen mode and plane A's scroll, after a setVram or a screen over the rink */
void view_rink_mode(void);
void view_rink_resume(void);    /* (a snapshot's rink, set up in 32 columns) */
