# Rendering: one rule, one check

The same kinds of bug kept coming back in the host's pictures: white ice wrong at the screen's edge, junk in the
16:9 sides, sprites cut at the edges, the reverse angle's junk rows, layers in the wrong order in some places only. They are
one kind of bug: **a spot of the rink looked different depending on where on the screen it was.** This page is the rule,
the check that holds it, and the plan that makes it hard to break (Abdul, 2026-12-03; plan: project files `render-safety/`).

## The rule

A spot of the rink looks the same wherever it is on the screen: in the middle, at the 4:3 edge, in the 16:9 sides, at the
top and bottom rows. Whatever the host draws (white ice, the 16:9 sides, and any extension's layers) is drawn by what the spot *is*, never by where on the screen it happens to be, and is drawn in the
sides as in the middle.

Things that really are pinned to the screen are the exceptions: plane A and the window (score boxes, the replay's icons
and banner), the off-screen arrows.

## The check: `make rendercheck`

`tools/rendercheck.py` plays `tools/oracle/scripts/full_game_30s.txt` to the opening face-off, opens the pause menu's
Instant Replay (it opens stopped) and moves its camera over every place it can go (`NHL94_TEST_REPLAYCAM`, 510 places,
8 frames at each, a row at a time back and forth). Nothing moves, so each spot of the rink must look the same in every
frame it is in. The reference for a spot is the frame where it is nearest the screen's middle; every pixel that differs
from it fails.

| Variant | Flags (each with `--white-ice`) |
|---|---|
| `43-genesis` | |
| `169-genesis` | `--widescreen` |
| `*-rev` | the same two in the reverse angle (the replay's banner, then C: still stopped, its own map of the rink) |

Then each `169-*` variant against its `43-*` twin: at every camera place where the rink is at the same place (plane B's
scroll), the 16:9 picture's middle 256 must be the 4:3 picture, but for what is pinned to the screen's edges (the replay's
icon and banner, moved out into the sides; the off-screen arrows). A failure writes `out/rendercheck/169-*-middle.png`.

What the test knows about each pixel comes from the program, beside each shot:

* `f*.txt` (`NHL94_SHOTS_STATE`): `scroll hsA vsA hsB vsB` (the planes' scroll at the middle line: where the rink is),
  `arrows x0 y0 x1 y1` (the off-screen arrows' places);
* `f*.src` (`NHL94_SHOTS_SRC`, a PGM as wide as the picture): 0 the backdrop, 1 plane A or the window (or a replay
  window cell the 16:9 picture moved out to its 4:3 gap), 2 plane B, 3 a sprite.

A failure writes `out/rendercheck/<variant>.png`: each row the frame, the differing pixels in magenta, and the same spot
as it looks nearest the middle. `--keep` keeps the shots, `--only 169` runs some variants, `--step 16` a coarser grid.

Found and fixed when it was written (2026-12-04): white ice's starburst centres left grey in the 16:9 sides and on the
screen's edge rows and columns (the neighbour rule saw nothing past the edge; it now asks the VDP for the pixel there:
`whiteice_present`, `whiteice_sides`). With the reverse
angle: a starburst's centre left grey where its sheen was under the replay's icon (white ice told it by the picture's
pixels beside it; now by the rink's own, `rink_b`).

## The views: every feature in every one

A feature the host draws is done when it is drawn in every view below, and a check that would fail without it says so.
The standing rules are in AGENTS.md ("Anything that draws"). The table is what holds each cell today; fill a cell in when
you add its check, and treat "sameness only" and "none" as work owed, not as passing.

| View | How to get it headless | White ice |
|---|---|---|
| 4:3 live play | `full_game_30s.txt` | sameness only |
| 16:9 wide rink, live play | `--widescreen` | none |
| Screen's edge rows and columns | the replay's camera sweep | sameness: `rendercheck` |
| Instant replay, 4:3 | pause, Instant Replay, `NHL94_TEST_REPLAYCAM` | sameness: `rendercheck` |
| Instant replay, 16:9 sides | the same with `--widescreen` | sameness: `rendercheck` |
| Reverse angle | the replay's banner, then C | sameness: `rendercheck` |
| Fades (into the game, the pause out and back) | each frame kept | `pausetest` |
| Pause and penalty side views | START in play | none |

An extension that draws (docs/EXTENSIONS.md) holds the same table for its own layers and brings the checks that fill it.

"Sameness" means `rendercheck`: a spot looks the same wherever it is on the screen. It does not show the feature is there.

## When you change the picture

* Run `make rendercheck` before merging anything that draws (native/wide.c, whiteice.c, stands.c, layers.c, compose.c, the
  present path). It must print `ok` for every variant it can run.
* Draw by what a pixel is (its plane, its cell, its sprite's object), not by where it is on the screen. When a rule needs a
  pixel's neighbours, ask the VDP for the ones past the picture's edge (`wide_line` with a margin), as `whiteice_present`
  does, and use the same layers the sides use (`WIDE_BS` in the replay: plane A past the screen is not the window's).
* Whatever you draw in the 256 or 320 middle, draw in the 16:9 sides too (`wide_frame`), or it stops at the 4:3 edge.

## The plan (in order)

1. The check, and the fixes for what it finds (done: the replay sweep in 4:3 and 16:9).
2. More scenarios, each with its rule (done: the reverse angle; the 16:9 middle the same as 4:3 in the replay). Still to do: the replay playing; no pixel from the
   plane's columns past the rink (the camera past the rink); the 16:9 middle of a 256 screen the same as the 4:3 picture
   (pause, intermission, three stars, menus, the penalty side view); overlay windows the same content as 4:3 at their 4:3
   gap; every fade frame the same picture darker; leaving the replay puts the game back as it was (no skip on Resume).
3. One function puts the picture together for the window, the headless pictures and the tests (done 2026-12-04:
   `native/compose.c`, `compose_windows` and `compose_layers`; the two copies had drifted: the window never drew one
   layer). A new layer goes in `compose_layers` (or an extension's `ext_compose` stage), nowhere else.
4. One record per frame of what is on the screen (the screen's kind and width, the sides, the camera, replay / reverse
   angle / side view, the fade), worked out once; no layer asks the game's flags on its own.
   Begun 2026-12-04: `native/frame.c` answers the replay, the reverse angle, the side view, the pause and "is the rink up"
   (`frame_rink`: its three kinds, which had been four copies differing in which fades and views counted) in one place;
   wide.c, stands.c, whiteice.c and layers.c (and an extension's layers) ask it, never
   `g.sflags` and the like (byte-identical pictures over 3,000 frames in three setups). Still to do: the camera and the
   screen's width and sides in the same record. The mixed online 4:3 crop (`wide_crop`) now takes the rink from the
   composed 16:9 picture, with every layer on it, where no 16:9 overlay covers it.
5. One layer renderer for the whole width, the sides included, that keeps for each pixel its layer and what it belongs
   to (a plane cell, a sprite and its player); the extras plug into fixed places in it (over the ice, under the players,
   in place of a player's sprite, on top) in place of the copies of the VDP's drawing there are today (pulseman's,
   `wide.c`'s `compose` and `wide_hi_line`, `layers.c`'s fade render, and any an extension keeps).
6. `make rendercheck` in CI on every pull request (the `rom` job, with the vault: `VAULT_TOKEN`).
