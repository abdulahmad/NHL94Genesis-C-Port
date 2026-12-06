/* What is on the screen this frame (frame.h): the game's flags read here and nowhere else of ours. */
#include "frame.h"
#include "native.h"
#include "layers.h"
#include "game.h"
#include "symbols_gen.h"
#include "view.h"

static volatile int fade_rink;

int frame_replay(void) { return (g.sflags2 & HI(sf2replay)) != 0; }
int frame_reverse(void) { return (g.sflags4 & HI(4)) != 0; }
int frame_sideview(void) { return (g.sflags & HI(sfhor)) != 0; }
int frame_paused(void) { return (g.sflags & HI(sfpz)) != 0; }
int frame_wide_view(void) { return view_wide(); }
void frame_set_fade_rink(int on) { fade_rink = on != 0; }

int frame_rink(int kind)
{
    if (!g.demoflag || !(g.disflags & HI(df32c))) return 0;      /* (a game, in the 32 column mode: the opening film has the mode without one) */
    int shown = (g.disflags & HI(dfok)) || pclayers_held() || frame_paused();
    switch (kind) {
    case FRAME_RINK_COLOURS: return shown || fade_rink;
    case FRAME_RINK_STILL: return shown;
    default: return (shown || (fade_rink && !(g.gmode & (1 << gmhl)))) && !frame_sideview();
    }
}

int frame_replay_sides(int w) { return w == 256 && frame_wide_view() && frame_replay() && !frame_sideview(); }
int frame_wide_rink(int w) { return w == 320 && frame_wide_view() && (g.disflags & HI(df32c)) && !frame_sideview(); }
int frame_wide_hor(int w) { return w == 320 && frame_wide_view() && frame_sideview() && (int16_t)g.Hscroll == VIEW_SHIFT; }

int frame_sides(int w, int sega_cd)
{
    if (!sega_cd && frame_wide_rink(w)) return FRAME_SIDES_NONE;
    if (!sega_cd && frame_wide_hor(w)) return FRAME_SIDES_HOR;
    if (sega_cd) return FRAME_SIDES_SEGACD;
    if (w != 256) return FRAME_SIDES_SCREEN;
    if (frame_replay_sides(w)) return FRAME_SIDES_REPLAY;
    return frame_sideview() ? FRAME_SIDES_SIDEVIEW : FRAME_SIDES_BARS;
}
