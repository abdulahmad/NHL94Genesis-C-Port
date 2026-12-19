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
| 4:3 live play | `full_game_30s.txt` | sameness; drawn: `viewcheck` |
| 16:9 wide rink, live play | `--widescreen` | drawn: `viewcheck` |
| Screen's edge rows and columns | the replay's camera sweep | sameness: `rendercheck` |
| Instant replay, 4:3 | pause, Instant Replay, `NHL94_TEST_REPLAYCAM` | sameness: `rendercheck`; drawn: `viewcheck` |
| Instant replay, 16:9 sides | the same with `--widescreen` | sameness: `rendercheck`; drawn: `viewcheck` |
| Reverse angle | the replay's banner, then C | sameness: `rendercheck`; drawn: `viewcheck` |
| Fades (into the game, the pause, the penalty screen, the replay, out and back) | each frame kept | `pausetest`; drawn: `viewcheck` |
| Pause and penalty side views | START in play; `HOLDTEST=pen:300 HOLDPEN=30` | drawn: `viewcheck` |

Button icons (native/btnicons.c) draw on the cartridge's own windows and menus, not the rink: its targets are found as the game
wrote them (the name tables of plane A and the window, each cell's tile bytes), never by the colours on screen; the 16:9 replay's
moved icon and banner through wide.c's rw_draw. `make viewcheck` has its replay rows; `make btniconstest` its menus and line box.

An extension that draws (docs/EXTENSIONS.md) holds the same table for its own layers and brings the checks that fill it.

"Sameness" means `rendercheck`: a spot looks the same wherever it is on the screen. It does not show the feature is there.

## Every option in every view: `make viewcheck`

The picture bugs Abdul kept finding by eye (2026-12-04 and 05) were one kind: an option drawn in the view its author looked
at and not in another: in the middle and not in the 16:9 sides of the instant replay, not in the reverse angle, gone
through a fade. No test saw them because each test picked its own few options and its own few views.

`tools/viewcheck.py` takes the options from one table (`FEATURES`: the name, the headless flags, the Game page rows it
stands for) and the views from the game itself (each shot's `f*.txt` says replay, reverse angle, side view, paused, and
whether a fade is part way). One scripted game with the current roster set: play, a forced penalty (the penalty screen and
its fades), the pause, the instant replay played to its end (so the men are spread over the rink, not at the face off) with
the camera then moved over it, the reverse angle the same, and out again. It runs in 4:3 and 16:9 with every option on,
then once more for each option with that option alone off. Where the two pictures differ is where the option draws. For
each option and each view:

* **seen**: it draws there, or its entry says why it has nothing to draw there (`"not": {view: reason}`, printed);
* **fades**: part way through a fade it still draws, and on a fade to black what of it stood out from the picture beside
  it still does (something see-through simply not drawn still "differs" from the cartridge's solid one, so differing alone
  is not enough);
* **reverse**: the reverse angle shows as much of it as the normal angle;
* **16:9**: the 16:9 picture's middle shows what the 4:3 picture does;
* **sides**: in the replay two camera places 32 apart show the same strip of the rink, one inside the 4:3 edge and one in
  the side: what the option draws on it inside it draws outside too. On the side-on rink, what crosses the edge as it plays.

An option whose run changes the game itself (the scroll or state of any frame) fails too: it could not be compared.

**A new row on the Game page fails the check until it is in `FEATURES` or in `NOT_PICTURE` (with the reason it draws nothing
on the rink).** `python3 -I tools/viewcheck.py --rows` checks only that, needs no ROM, and runs in GitHub's `static` job on
every push, so that part does not wait for `VAULT_TOKEN`.

An extension brings its own options with `--features F.json` (`more_features()` in the script: its options, its rows that
draw nothing, and where its rows are listed) and runs the same script on its own build (`NHL94=`, `VIEWCHECK_OUT=`). With
an option that replaces the cartridge's men the script also fails a man drawn twice (`NHL94_TEST_OLDSPR`).

## Each layer at its depth: `viewcheck --layers`

Abdul 2026-12-06: with a new rink "things don't respect proper layers" (the anthem flag painted over by the ice, the net a
black blob). Every layer of ours now says, when it draws, which depth it belongs at (`native/layerorder.h`):

| depth | what is there in the cartridge's picture |
|---|---|
| `LO_ICE` | plane B's low tiles and the backdrop: the ice, the lines, the far boards and the crowd |
| `LO_MEN` | the sprites: the men, the puck, the star, the referee |
| `LO_BOARDS` | plane B's high tiles: the near boards and the glass, the net's front |
| `LO_OVER` | plane A and the window: the score and clock boxes, the banners, the windows |

`layerorder_begin(name, depth, pic, pitch)` before a layer draws and `layerorder_end(pic, pitch, own)` after. With
`NHL94_TEST_LAYERS` set each picture is checked against two rules:

1. no layer changes a pixel that a nearer layer of ours drew before it (the ice drawn after the flag);
2. no layer changes a pixel where the cartridge shows something nearer than its depth (the ice over a man, the rink over the
   score box), unless it is a recolouring (`LO_RECOLOUR`: white ice, full-colour logos, photos change the colour of what is
   there, whatever it is). A men layer (`own`: the pixels of its own men) may put the ice back where it hides a cartridge man.

`viewcheck` prints a table "each layer kept to its depth" for every view and saves a picture of each fault
(`layers-*.png`); `--layers` runs only the all-on runs, for a quick check. An extension wraps its own layers the same way.

## One render a frame: `native/vdpstack.c`

Abdul 2026-12-06: the frame rate dropped with the new rink, "these are simple graphics", and the new graphics should be
"more integrated into the original game rendering". The cost was not the new graphics: it was the layers drawing the whole
VDP again, each in its own copy (a sprite hidden, a colour cleared, plane A gone), 25 to 30 times a picture at about 0.7 ms
each (`NHL94_TEST_LAYERTIME` prints each layer's time a frame at exit).

`vdpstack_use(v)` keeps the VDP's layers apart once a picture (each line's plane B and plane A / window pixels with their
priority, and the line's sprites in link order). `vdpstack_draw(view, ...)` then puts them together as the VDP does
(mdrt's rules: the priorities, the 20 sprites and 320 dots a line, the X 0 mask, the left column) with the view's sprite
table entries hidden, some of an entry's colours cleared, or plane A / plane B / the sprites gone, giving each pixel's colour
entry, which layer it is and its sprite entry: the planes are not drawn again. `vdpstack_hi_line` answers "a high
priority plane pixel here" for the men's masks. `NHL94_TEST_VDPSTACK` checks every view against `mdrt_vdp_render` of a
changed copy each frame (0 pixels differ). **A layer that needs the picture another way asks `vdpstack`, never
`mdrt_vdp_render` of a copy.**

## The second tile bank: `native/xbank.c`

The cartridge's VRAM holds 2048 tiles and a map word names one by 11 bits. On the rink, a whole-circle crest, the PC benches'
men and the NHL 92 score box together take every free tile; a mod that put more there pushed the game's own (the face off's
close-up, 234 tiles from ExtraChars) into plane B's map. So a mod's own tiles go into a second bank of 2048 that only the native
port has, and never into the cartridge's VRAM:

- The mod puts its tiles in the bank (`xbank_tiles`, each mod its own range: `XBANK_SCORE92`) and writes a map cell through
  `xbank_word`: VRAM gets the cell's attributes with tile 0, the bank remembers the address, that word and its tile. The cell shows
  the bank's tile while VRAM still holds that word there; whatever the game writes over it ends it. The game never sees the bank.
- The one renderer draws it: `vdpstack` builds its planes with the bank's tiles, and `xbank_fix`, the first step of
  `compose_layers`, puts those pixels into the game's picture by the VDP's priority rules. Anything else that reads plane tiles
  itself asks `xbank_cell_pixel` / `xbank_cell_drawn` (the 16:9 sides and moved windows in `wide.c`, square pixels); a copy of the VDP
  that moves a cell calls `xbank_copy`. A layer that only reads `vdpstack` needs nothing.
- A state carries the bank (the `NHL ` part, after the HAL's clock; an older state loads with it empty).

Before giving a mod VRAM tiles on the rink, give it bank tiles instead.

## Square pixels (an extension's option: `ext_square`)

With it on, the rink's screens (play, the instant replay and its reverse angle, the pause and penalty screens and their fades)
are drawn 240 lines tall with square pixels: 320 wide for a 4:3 screen, 426 for a 16:9 one (`native/square.c`). The VDP is drawn
again in its 30 row mode from a copy: plane B and the rink's sprites 8 lines lower, or 0 to 16 and sideways where that keeps the
taller and wider frame inside the rink's picture (the camera: `ext_square_bounds`, else the cartridge's 680 line map); each
overlay of plane A and the window (a run of drawn cells) at its gap to its own edge (the top half's stay, the bottom half's 16
lower) with the high sprites over it; the off-screen arrows at the frame's edges. The side-on screens (pause, penalty) are all 8
lower with black bars above and below (Abdul 2026-12-06: nothing made up there), their 16:9 glass and boards repeating the
41 pixel panels between the stanchions (`stands_frame`). Every layer draws on that copy; one that places things by the game's
camera rather than the VDP's scroll adds `square_shift`, one that matches the game's sprite table entries takes
`square_sprite_shift` off. On a picture wider than the VDP's the overlays near a side then go out to it, keeping their 4:3 gap
(`square_compose`): the picture is composed once without them and each is put back at its place, white ice on it. 4:3 uses the
wide view's 320 rink, as 16:9 does. Run `make squareviewcheck` style checks in an extension (`tools/viewcheck.py --square=FLAG`:
every option in every view at that shape; the 16:9 middle there is the 320 a 4:3 square picture shows).

## When you change the picture

* Run `make rendercheck viewcheck` before merging anything that draws (native/wide.c, whiteice.c, stands.c, layers.c, compose.c, the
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
   Begun 2026-12-06: `native/vdpstack.c` (above), with the layer depths (`layerorder.h`); `layers.c`'s fade render and an
   extension's shadows and men's masks use it. Still to do: the sides (`wide.c`) from the same record.
6. `make rendercheck` in CI on every pull request (the `rom` job, with the vault: `VAULT_TOKEN`).
