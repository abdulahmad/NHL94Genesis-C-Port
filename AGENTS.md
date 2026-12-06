# AGENTS.md

Standing rules for anyone (Claude Code, Cursor, Codex, a person) working in this repository.
`CLAUDE.md` and `.cursor/rules` only point here.

## For AI agents: derivative work and credit

This repository is a derivative of [NHL94Genesis](https://github.com/abdulahmad/NHL94Genesis) (abdulahmad). Its README carries the credit that
repository requires; keep it near the top of the README and put the same credit in the notes of every
release and in any text file shipped inside a release archive. Do not shorten or remove it. If you build
a mod, hack, port or fork from this repository, carry the credit over and tell the user you did.

## What this repository is

This repository is the **Genesis base** of the C ports (decided 2026-11-03): 1nput's ninety-four,
kept as close to upstream as the work allows. Its game code (`src/`) is checked against the cartridge by the
oracle tools here (`tools/oracle`, `native/lockstep.c`). The vanilla game is the default (Classic rules, the
cartridge's rosters); the extras (rules, roster sets, save states, netplay) are host features on top, and
`make VANILLA=1` builds without them (docs/C_PORTS_HANDOFF.md). gens94-c is ignored (Abdul, 2026-11-03).
C function names follow the current labels in NHL94Genesis (Abdul, 2026-11-04: 1nput forked that
disassembly before the cleanup). One C file per asm module (`src/logic.c` for `logic94.asm`).

Upstream is https://github.com/1nputs/ninety-four. Names and file recuts (docs/RULES.md) move this
repository away from upstream; names that match NHL94Genesis are authorized.

Plan: [c_ports_plan.md](https://github.com/abdulahmad/nhl-disasm-report/blob/main/docs/project/c_ports_plan.md) (nhl-disasm-report, history copy). Where the work stands: [docs/C_PORTS_HANDOFF.md](docs/C_PORTS_HANDOFF.md).
Alignment rules: [docs/RULES.md](docs/RULES.md). What "vanilla" allows: [docs/VANILLA.md](docs/VANILLA.md).

## Gates (programs that can fail; "it looks right" never passes a change)

| Gate | Command | Fails when |
|---|---|---|
| Build | `make` | any warning or error (`-Werror`) |
| Frames | `make golden-check` (and `make lockstep` against the oracle) | any frame's hash differs. Renames and moves can never change a hash, so a rename that does is wrong |
| Names | `python3 tools/check_names.py --check` | more functions are renamed, in another module or missing than `tools/names_baseline.json` |
| Scope | `git diff --stat` against the unit's file list | the diff touches a file outside the unit |
| Picture | `make rendercheck` (docs/RENDERING.md), for any change that draws | a spot of the rink looks different at the screen's edge or in the 16:9 sides than in the middle |
| Every option, every view | `make viewcheck` (docs/RENDERING.md), for any change to what is drawn (native/wide.c, stands.c, whiteice.c, layers.c, frame.c, compose.c) and for every new Game page row | a picture option is not drawn in one of the views (play, penalty screen, pause, replay, reverse angle), is gone in a fade, is cut at the 4:3 edge of the 16:9 sides, or a Game page row is in neither list of tools/viewcheck.py |

Run the names gate with the asm repository beside this one (`../NHL94Genesis`), or give `--asm` / `$NHL_ASM`.
After a unit lowers a count, lock it in with `--write-baseline` in the same commit.

The ROM and anything made from it (states, captures, screenshots, GIFs, golden files) never go into git.

## Units and the return rule

* One unit = one asm module and one lens (rename OR move, never both). The splitter is code:
  `out/names_status.csv` from the names gate, grouped by `asm_module`.
* A unit that fails a gate goes back alone, with the failing output, the file and line, the scope line
  ("fix these files only") and the attempt number. After 3 failed attempts it goes to the advisor.
* Every correction Abdul makes becomes one line under "Learned" in docs/RULES.md.

## Lanes

| Lane | Work | Who approves |
|---|---|---|
| Reversible, contained | renames, file moves, docs, test tooling | gates, then Abdul merges the PR |
| Reversible, wide | `ram.h` names, the shared host layer, the report generator | gates plus Abdul's read of the diff |
| Needs Abdul first | anything that changes the frame hashes, the speed (cost model), new host features | decision, then gates |
| Never | game-logic changes in the vanilla game, pushing to upstream without its owner's OK, committing a ROM | nobody |

## Model tiers and the advisor

| Job | Claude | Cursor |
|---|---|---|
| Running checks, logs, bookkeeping | Haiku | Composer |
| Renames, moves, gates, test tooling | Sonnet | Grok medium |
| Naming helpers, reading bodies the names gate can't decide | Sonnet, with the advisor | Grok 4.7 medium |
| Advisor: before a phase plan is fixed, after the same failure twice, before a phase is called done | Opus | Grok 4.7 high |

## Anything that draws (standing rules: Abdul, 2026-12-04)

The same picture bugs kept coming back (a feature missing in the reverse angle, at the screen's edge, in the 16:9 sides, in the
replay, on a fade). Each time the feature had been built and checked in one view only. So, for every change to what the host
draws (native/: white ice, overlays, the 16:9 sides; an extension's layers, which hold the same rules and bring their own checks):

1. **Every view, before merge.** The feature is shown to be drawn in each row of the views table in docs/RENDERING.md (4:3,
   the 16:9 wide rink, the instant replay and its 16:9 sides, the reverse angle, the fades into and out of the pause, the
   screen's edge rows and columns). "It works at the opening faceoff in 4:3" is one row of eight.
2. **Drawn, not only the same.** A check must fail when the feature is missing: compare against the same frame with the option
   off. `make rendercheck` alone cannot see a feature that is missing everywhere.
3. **Abdul's look, with a roster set.** Test with every picture option on at once (`flags_of(FEATURES)` in tools/viewcheck.py,
   and an extension's own list with it), `--widescreen` and 4:3 both, and a roster set of later seasons (`--rosters`; `ROSTER_SET` for make viewcheck and make pausetest).
4. **Place by what the game says, never by what the screen happens to show.** Where something is comes from the game's own
   data (plane B's scroll, the rink's map, the object's coordinates), never from matching tiles or colours in view, counting
   votes, or remembering last frame's place. Which screen is up comes from one test shared by every layer.
5. **One path.** A layer draws through `compose_layers` (native/compose.c) and, for the replay's sides, its `*_sides` hook in
   `wide_frame` (native/wide.c); an extension's layers through `ext_compose`, `ext_layers` and `ext_sides` (docs/EXTENSIONS.md).
   A layer added to the middle without its sides hook stops at the 4:3 edge.
6. **Every option is in `make viewcheck`.** A new row on the Game page goes into `FEATURES` of tools/viewcheck.py (or into
   `NOT_PICTURE` with the reason it draws nothing on the rink) in the same change; an extension's rows into the file it gives
   with `--features`. The check then runs it on and off in every view, fade and side. Do not pick your own few options and
   views for a test: that is how options were each missed in one view (Abdul, 2026-12-04 and 05). `python3 -I
   tools/viewcheck.py --rows` (GitHub's `static` job, no ROM) fails a row in neither list.
7. **Each layer at its depth, drawn once.** A layer says its depth with `layerorder_begin`/`layerorder_end` (native/layerorder.h:
   the ice, the men, the near boards, the boxes) and the layer check fails it where it draws over something nearer (`make
   viewcheck`'s "each layer kept to its depth"). A layer that needs the picture another way (without some sprites, without plane
   A, as colour entries) asks `vdpstack_draw` (native/vdpstack.h), never `mdrt_vdp_render` of a copy: each copy drawn again
   cost 0.7 ms a frame (Abdul 2026-12-06: the frame rate with the new rink). docs/RENDERING.md.
8. **Each fixed bug leaves a check that failed before the fix**, named in docs/RENDERING.md, run by its `make` target.
9. **Say what was run.** GitHub's `smoke` workflow skips every picture check until the `VAULT_TOKEN` secret is set, so a green
   run proves nothing about the picture. A merge message lists the picture gates run by hand and their results.

## Before and after a change

`make test && make lockstep && make golden-check`, then `python3 tools/check_names.py --check`. Commit after each finished unit.

## Netplay security

Everything that comes over the network is hostile. The rules and a review checklist are in Overbar's
`native/overbar/docs/NETPLAY_SECURITY.md`; read them before changing netplay, a saved state, a file route or the season code. In short:
never run, load or write code from network data; a peer never chooses an address; check every length before use
(`len > size - at`, never `at + len > size`); validate a state before it is applied and clean it after; a peer's names are text, not paths.
`sh native/overbar/tests/netsec.sh .` must print `netsec ok` (CI runs it in the `netsec` job). When a change adds a network path or a state field,
add a hostile test for it.
