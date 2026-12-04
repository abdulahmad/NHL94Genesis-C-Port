/* What is on the screen this frame, worked out in one place (docs/RENDERING.md, plan step 4).
 *
 * Every layer of ours (white ice, the shadows, the ice effects, the bench floors, the PC's pictures, the 16:9 sides) used to
 * ask the game's flags on its own: four copies of "is the rink up", each a little different, and the replay / side view /
 * reverse angle tests spelt out again in each file. A layer that forgot one (the reverse angle, the pause's side view) drew
 * the wrong thing there. Here each question has one answer and one name; a layer asks these, never g.sflags and the like.
 *
 * They read the game's state when asked (the game's thread and the window's both call some), so they mean the same as the
 * copies they replace, frame for frame. */
#ifndef NHL94_FRAME_H
#define NHL94_FRAME_H

/* the instant replay runs (sf2replay) */
int frame_replay(void);
/* the instant replay's reverse angle: the rink seen from the other end, its own map (sflags4 bit 4 of the high byte) */
int frame_reverse(void);
/* the rink seen side on (sfhor): the pause menu's and the penalty screen's horizontal rink */
int frame_sideview(void);
/* the pause menu is up (sfpz: it clears dfok, the rink stays) */
int frame_paused(void);
/* the wide view (rules.view: 16:9's 320-wide rink) */
int frame_wide_view(void);

/* a fade of a game's colours the game waits through (back from the pause screen, the penalty screen): the rink is up though
 * the game draws no frames. pcspr.c says so each frame (pclayers_present) */
void frame_set_fade_rink(int on);

/* the rink is up, with what counts as up for each kind of layer:
 *   FRAME_RINK_COLOURS  a game's rink in the 32 column mode, the pause's side view, a held frame, a fade of it (white ice: the
 *                       rink's colours, wherever they show)
 *   FRAME_RINK_STILL    the same, but not through a fade (the shadows: drawn from the men, who are not drawn in a fade)
 *   FRAME_RINK_OVERHEAD the rink seen from above: not the side view, and through a fade only when it is no highlight's set up
 *                       (the ice effects, the bench floors) */
enum { FRAME_RINK_COLOURS, FRAME_RINK_STILL, FRAME_RINK_OVERHEAD };
int frame_rink(int kind);

/* the 16:9 sides of a 256-wide screen (wide.c): the instant replay's overhead rink, drawn round its 32 columns */
int frame_replay_sides(int w);

#endif
