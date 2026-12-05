# Rendering: one rule, one check

The same kinds of bug kept coming back in the host's pictures: the centre ice not drawn at the screen's edge, junk in the
16:9 sides, sprites cut at the edges, the reverse angle's junk rows, layers in the wrong order in some places only. They are
one kind of bug: **a spot of the rink looked different depending on where on the screen it was.** This page is the rule,
the check that holds it, and the plan that makes it hard to break (Abdul, 2026-12-03; plan: project files `render-safety/`).

## The rule

A spot of the rink looks the same wherever it is on the screen: in the middle, at the 4:3 edge, in the 16:9 sides, at the
top and bottom rows. Whatever the host draws (white ice, the realistic centre ice and red line, shadows, the PC's sprites,
the benches, hats) is drawn by what the spot *is*, never by where on the screen it happens to be, and is drawn in the
sides as in the middle.

Things that really are pinned to the screen are the exceptions: plane A and the window (score boxes, the replay's icons
and banner), the off-screen arrows.

## The check: `make rendercheck`

`tools/rendercheck.py` plays `tools/oracle/scripts/full_game_30s.txt` to the opening face-off, opens the pause menu's
Instant Replay (it opens stopped) and moves its camera over every place it can go (`NHL94_TEST_REPLAYCAM`, 510 places,
8 frames at each, a row at a time back and forth). Nothing moves, so each spot of the rink must look the same in every
frame it is in. The reference for a spot is the frame where it is nearest the screen's middle; every pixel that differs
from it fails.

| Variant | Flags (each with `--white-ice --real-ice --full-logos --shadows`, Abdul's look) |
|---|---|
| `43-genesis` | |
| `43-pc` | `--pc-sprites` (skipped without NHL 95 PC's disc or files beside `build/nhl94`) |
| `169-genesis` | `--widescreen` |
| `169-pc` | `--widescreen --pc-sprites` |
| `*-rev` | the same four in the reverse angle (the replay's banner, then C: still stopped, its own map of the rink) |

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
`whiteice_present`, `whiteice_sides`), so the box floor's white edge went missing in the sides; the PC benches went on
moving while the replay was stopped (a spot of the bench changed each time the camera came back). With the reverse
angle: a starburst's centre left grey where its sheen was under the replay's icon (white ice told it by the picture's
pixels beside it; now by the rink's own, `rink_b`).

## The views: every feature in every one

A feature the host draws is done when it is drawn in every view below, and a check that would fail without it says so.
The standing rules are in AGENTS.md ("Anything that draws"). The table is what holds each cell today; fill a cell in when
you add its check, and treat "sameness only" and "none" as work owed, not as passing.

| View | How to get it headless | Realistic centre ice and red line | Every picture option of the Game page |
|---|---|---|---|
| 4:3 live play | `full_game_30s.txt` | drawn: `logocolortest`, `viewcheck` | drawn: `viewcheck` |
| 16:9 wide rink, live play | `--widescreen` | drawn: `viewcheck` | drawn, and as much as 4:3: `viewcheck` |
| Screen's edge rows and columns | the replay's camera sweep | drawn and the same: `centreicecheck` | sameness: `rendercheck` |
| Instant replay, 4:3 | pause, Instant Replay, `NHL94_TEST_REPLAYCAM` | drawn and the same: `centreicecheck` | drawn: `viewcheck`; sameness: `rendercheck` |
| Instant replay, 16:9 sides | the same with `--widescreen` | drawn and the same: `centreicecheck` | goes on past the 4:3 edge: `viewcheck`; sameness: `rendercheck` |
| Reverse angle | the replay's banner, then C | drawn, the same, turned round: `centreicecheck` | drawn, as much as the normal angle, its sides too: `viewcheck` |
| Fades (into the game, the pause, the penalty screen, the replay, out of each) | each frame kept | `fadetest`, `logocolortest` (4:3), `viewcheck` | still drawn and still seen part way: `viewcheck`; `pausetest`, `icefadetest` (4:3) |
| Pause and penalty side views | START in play; `HOLDTEST=pen:300 HOLDPEN=30` | not drawn there (another map of the rink) | drawn, its 16:9 sides too: `viewcheck` |

"Sameness" means `rendercheck`: a spot looks the same wherever it is on the screen. It does not show the feature is there.

## Every option in every view: `make viewcheck`

The bugs Abdul kept finding by eye on 2026-12-04 (the referee not drawn past the 4:3 area in the 16:9 instant replay, the
bench floors' colour not applied in the reverse angle, the see-through shadows gone through a fade) were one kind: an option
drawn in the view its author looked at and not in another. No test saw them because each test picked its own few options
and its own few views; `rendercheck`'s look had neither the referee nor the bench floors on.

`tools/viewcheck.py` takes the options from one table (`FEATURES`: the name, the headless flags, the Game page rows it
stands for) and the views from the game itself (each shot's `f*.txt` says replay, reverse angle, side view, paused, and
whether a fade is part way). One scripted game with the current roster set, Toronto at home: play, a forced penalty (the
penalty screen and its fades), the pause, the instant replay played to its end (so the men and the referee are spread over
the rink, not at the face off) with the camera then moved over it, the reverse angle the same, and out again. It runs in
4:3 and 16:9 with every option on, then once more for each option with that option alone off. Where the two pictures
differ is where the option draws. For each option and each view:

* **seen**: it draws there, or `FEATURES` says why it has nothing to draw there (`"not": {view: reason}`, printed);
* **fades**: part way through a fade it still draws, and on a fade to black what of it stood out from the picture beside
  it still does (a see-through shadow simply not drawn still "differs" from the cartridge's solid one, so differing alone
  is not enough);
* **reverse**: the reverse angle shows as much of it as the normal angle;
* **16:9**: the 16:9 picture's middle shows what the 4:3 picture does;
* **sides**: in the replay two camera places 32 apart show the same strip of the rink, one inside the 4:3 edge and one in
  the side: what the option draws on it inside it draws outside too. On the side-on rink, what crosses the edge as it plays.

An option whose run changes the game itself (the scroll or state of any frame) fails too: it could not be compared.

With the PC sprites on it also checks **no man is drawn twice**: in every frame of every view the game counts the pixels of
the men the PC's pictures replace that still show the cartridge's colours (`NHL94_TEST_OLDSPR`), the sides too. The
penalty screen's 16:9 side showed the man in the box a second time (Abdul 2026-12-05).

**A new row on the Game page fails the check until it is in `FEATURES` or in `NOT_PICTURE` (with the reason it draws nothing
on the rink).** `python3 -I tools/viewcheck.py --rows` checks only that, needs no ROM, and runs in GitHub's `static` job on
every push, so that part does not wait for `VAULT_TOKEN`. An option that lives outside this repository gives its own table
with `--features F.json`.

What it found the first time it ran (34 cells), all fixed with it: the referee and the see-through shadows cut at the 4:3
edge of the replay's sides, and the shadows of the penalty screen's sides; the bench floors left out of the reverse angle;
the ice under a see-through shadow turning the cartridge's cyan through a fade with white ice (a teal spot for the puck's
shadow, no shadow to see); and the referee missing from the replay wherever the game's own camera had not had him in the
picture when the frame was recorded (4:3 above all), though the replay's camera can be moved to him.

What it does not judge, and says so in its table as n/a: a fade up from black before its last frames (every colour is held
under a rising cap, so white ice and the cartridge's ice are one colour until it has risen); the ice reflections in the
replay's sides (they slide over the rink with the camera, so two camera places do not show the same of them: `rendercheck`
and `icefadetest` hold those); and the scoreboard's rows (`make ledtest`), the hats (`make hatstest`).

Writes `out/viewcheck/report.txt` and a picture of each failing cell (all on, the option off, the difference). About 6
minutes on 4 cores.

## The centre ice: `make centreicecheck`

The Realistic centre ice and red line (native/logocolor.c) are not looked for on the screen. Plane B is the rink, so plane
B's scroll says which place of the rink every pixel is; the picture's box is at one place of it (its middle at x 192, y 112
of plane B's coordinates, the line on rows 109 to 114 from x 56 to 327), turned half a turn about the same middle in the
reverse angle. That plane B holds the rink at all is told by its rows against the rink's map in the ROM (Rinktilelist, or
RevRinkTilelist) at that scroll, which also says which angle it is. Nothing depends on how much of the picture is in view.

`tools/centreicecheck.py` runs the replay sweep with the current roster set (the Rangers at home), in 4:3 and 16:9, with the
cartridge's sprites and the PC's, in both angles, and fails when: the picture or the line each side of it is not drawn
(against the same frame without `--real-ice --ice-line`); any pixel of them differs from the frame with the centre ice in
the screen's middle, wherever the camera puts it (the top and bottom edges, the 16:9 sides); the reverse angle's picture is
not the normal one turned round; or the sweep never reached an edge (the check would be testing nothing).

Found and fixed when it was written (2026-12-04, Abdul: "centre ice is not rendering when it should"): the picture was found
by matching its tiles, three quarters of them in view, so it went when only its outer ring was on the screen; it was never
drawn in the reverse angle (the tiles are turned) or in the replay's 16:9 sides, where the game's own dotted line showed.

## The benches: `make benchcheck`

With PC sprites on, the benches' men are NHL 95 PC's (`bench_draw` in native/pcspr.c): the cartridge's painted men on plane B
go to the floor and the PC's are drawn over it. `tools/benchcheck.py` forces each of their pictures (`PCBENCH_FRAME`: seated,
the two cheers, a head turned back, a head down, the bottle, the drink), in 4:3 and 16:9 with Abdul's look, runs the game and
the instant replay with its camera down the benches, and the program counts in the finished picture (`NHL94_TEST_BENCH`,
`pclayers_bench_audit`): a painted man's pixel still shown where no PC man is, and the PC's ice colours on a bench. Any fails.

Found and fixed when it was written (2026-12-04, Abdul: "the underneath background layer shows" on bench animations): the
standing men are the PC's skaters' celebrations, drawn on the ice, and brought its ice with them (the light blue shadow and
the dark blue by the blade) as specks round the skates and between the men. `bn_rgb` now leaves those out.

## Options present: `make presencecheck`

`make rendercheck` proves a spot looks the same wherever the camera puts it; an option missing everywhere alike passes it
(the reverse angle without the PC's sprites printed 0 pixels). `tools/presencecheck.py` runs each mode with the option on and
asks the game what of the cartridge's picture the option replaces still shows, and prints a table: modes down (play, the
pause menu paused at moments 16 frames apart, the instant replay stopped, its reverse angle stopped and playing), 4:3 and
16:9 across. Every cell must be `ok`.

PC sprites (`NHL94_TEST_OLDSPR`): the pixels of the sprite table entries pcspr hides, the 16:9 sides too, and how many of
them still show the cartridge's colour. A PC man drawn over his leaves about a tenth by chance; the cartridge's man left
leaves nearly all. A frame whose men are in no sprite table at all fails too (`pcspr_unmatched`). Fade frames are skipped.

Found and fixed when it was written (2026-12-04, Abdul: "on the pause screen I saw out of the 4:3 bounds the old player
sprite"; "reverse angle: old sprites when PC is enabled"): the pause menu's 16:9 sides (`stands_frame`) drew the
cartridge's sprites past the edges, never the PC's; the reverse angle playing re-links the last sprite table entry after
the hook saw it, so no list matched (`sig_same` now ignores the link).

To come: a column per option (realistic centre ice and red line, white ice, shadows, bench floor, ice effects) and rows for
the penalty side view and the replay's sides playing. Until `VAULT_TOKEN` is set the CI `rom` job skips every picture check,
and CI never has the PC disc: run these by hand before merging.

## When you change the picture

* Run `make viewcheck`, `make rendercheck` and `make presencecheck` (and `make benchcheck` for the benches, `make centreicecheck` for the centre ice and the sides) before merging anything that draws (native/wide.c, pcspr.c, logocolor.c, shadows.c, whiteice.c,
  hats.c, stands.c, benchfloor.c, the present path). It must print `ok` for every variant it can run.
* Draw by what a pixel is (its plane, its cell, its sprite's object), not by where it is on the screen. When a rule needs a
  pixel's neighbours, ask the VDP for the ones past the picture's edge (`wide_line` with a margin), as `whiteice_present`
  does, and use the same layers the sides use (`WIDE_BS` in the replay: plane A past the screen is not the window's).
* Whatever you draw in the 256 or 320 middle, draw in the 16:9 sides too (`wide_frame`), or it stops at the 4:3 edge.

## The plan (in order)

1. The check, and the fixes for what it finds (done: the replay sweep in 4:3 and 16:9 with both sprite sets).
2. More scenarios, each with its rule (done: the reverse angle; the 16:9 middle the same as 4:3 in the replay; the benches,
   `make benchcheck`). Still to do: the replay playing; no pixel from the
   plane's columns past the rink (the camera past the rink); the 16:9 middle of a 256 screen the same as the 4:3 picture
   (pause, intermission, three stars, menus, the penalty side view); overlay windows the same content as 4:3 at their 4:3
   gap; every fade frame the same picture darker; leaving the replay puts the game back as it was (no skip on Resume).
3. One function puts the picture together for the window, the headless pictures and the tests (done 2026-12-04:
   `native/compose.c`, `compose_windows` and `compose_layers`; the two copies had drifted: the window never drew the
   Olympic page's flags and medal). A new layer goes in `compose_layers`, nowhere else.
4. One record per frame of what is on the screen (the screen's kind and width, the sides, the camera, replay / reverse
   angle / side view, the fade), worked out once; no layer asks the game's flags on its own.
   Begun 2026-12-04: `native/frame.c` answers the replay, the reverse angle, the side view, the pause and "is the rink up"
   (`frame_rink`: its three kinds, which had been four copies differing in which fades and views counted) in one place;
   wide.c, stands.c, whiteice.c, shadows.c, icefx.c, benchfloor.c, hats.c, pcspr.c, pcled.c and logocolor.c ask it, never
   `g.sflags` and the like (byte-identical pictures over 3,000 frames in three setups). Still to do: the camera and the
   screen's width and sides in the same record. The mixed online 4:3 crop (`wide_crop`) now takes the rink from the
   composed 16:9 picture, with every layer on it, where no 16:9 overlay covers it (it drew the bare cartridge rink: no
   full-colour centre ice, ice effects or shadows).
5. One layer renderer for the whole width, the sides included, that keeps for each pixel its layer and what it belongs
   to (a plane cell, a sprite and its player); the extras plug into fixed places in it (ice art on the rink's cells,
   shadows over the ice and under the players, the PC's pictures in place of their player's sprite, hats on top) in
   place of the six copies of the VDP's drawing there are today (pulseman's, `wide.c`'s `compose` and `wide_hi_line`,
   `pcspr.c`'s layer masks and fade render, `logocolor.c`'s plane reads, `shadows.c`'s render without the shadows).
   The centre ice placed where the game wrote it in the rink's map, not found by how much of it is on the screen.
6. `make rendercheck` in CI on every pull request (the `rom` job, with the vault: `VAULT_TOKEN`).
