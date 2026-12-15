# Fighting

NHL Hockey 93's fights (and NHL 92's, hybrid) in the 94 game.

- The NHL 94 Genesis ROM's mod: fight.
- Game page row: Fighting (RULE_FIGHT). Off is the cartridge's game: `make VANILLA=1` leaves this folder out (`native/vanilla/mods.c` stands in).

## Files

- `fight.c`: Fighting, from NHL Hockey 93 (NHLPA93Genesis logic93.asm / hockey93.asm: checkfight, SetInst, fightinput,
- `host/fight93.c`: NHL 93's fight frames from the player's own NHLPA Hockey 93 cartridge (fight93.h).
- `host/fight93.h`: NHL 93's fight frames from the player's own NHLPA Hockey 93 cartridge (mods/fight/host/fight93.c)
- `host/fightrate.c`: Fighting ratings for every skater (RULE_FIGHT_RATINGS: mods/fight/fight.c's fight_rating, docs/FIGHT_RATINGS.md).
- `host/fightrate.h`: Fighting ratings from NHLPA Hockey 93 and NHL 96 PC (RULE_FIGHT_RATINGS, mods/fight/host/fightrate.c, docs/FIGHT_RATINGS.md)

## When no fight starts

- Not with a player out of play (pflags2 pf2unav: an injured player, or the skaters kept off a penalty shot), not from a
  penalty shot's call to its end (BA_PS_flags bits 3 and 2), and not in a shootout (gmode2 bit 0), in every style. A fight
  there took the puck off its penalty shot job, so play never came back and the penalty shot's mark that keeps the clock
  running (gmode2 bit 2) stayed on, so the clock then ran through face-offs; and an injured player got up to fight.
  `make rulestest` checks each (test/rules_test.c fight_stops). The harness forces both cases: HOLDTEST=ps:300,fight:300,fightps
  (a fight in the penalty shot's attempt) and HOLDTEST=fight:300,fightinj (a fight with a player just injured).

## Who plays a fighter (2 to 4 players)

A pad that already plays a fighter keeps him: pads 3 and 4 too, so in EA's 4 Way Play the player who started the fight
fights it. A fighter no pad plays (the computer's man started it, or was hit) goes to a pad on his team: every pad on that
team (1 to 4) is a candidate, pads not playing their goalie first, and the game's random number picks one when there are
several (Abdul 2026-12-15: "if the computer starts a fight on your team and you have multiple players, it should probably
randomize between who gets to actually fight"). NHLPA 93's setd0player gave him only to pad 1 or 2, so a team played only
from pad 3 or 4 fought as the computer's; NHL 96 Genesis gives fighters to all four pads. With one candidate (every
2-player game with one pad a team) no number is drawn, so those games go as before. `fight_give_pad` in `fight.c`; the
ROM's `FightSetPlayer` does the same. Headless: `--four-way` with `HOLDTEST=fight:350,fightpad=3` (pad 3's skater fights)
or `HOLDTEST=fight:300,fightcpu` (two skaters no pad plays); the log shows each fighter's pad and animation every 20 frames.

## After the final horn

NHL 92's start (the NHL 92, On and Arcade choices) lets two players fight after the game is over (`gmeog`), when the Stars of
the Game box is up. The fight stays (Abdul 2026-12-15: "you can get into a fight after the game, its actually fun and i want
to leave it in, but the 3 stars banner has to disappear or be out of the way, and there should be no penalty called"):

- no fighting major and no instigator minor called, so no referee, box or penalty screen; no injury, the loser falls. In a season
  game or a playoff game (Play Mode 1-3) the penalties are still tracked (Abdul 2026-12-15: "in season/playoff mode for end of
  game fights the penalties should be tracked, but again shouldn't have the penalty scene play out"): `fight_pen` logs them as
  `InProgress` would (penalty summary, team penalties and minutes, player PIM). In any other game nothing is recorded;
- the game waits for the fight (`PenCntDwn` held while there is no loser), then ends as before;
- `stars_box` (from `assfight`): the Stars of the Game box comes off while the two fight and goes back up after, with the same
  three stars and without the home win song. The word at `PALflag+$684` (the ROM's `FightHorn`) keeps bit 0 while the box is
  off and bit 1 while a fight that started after the horn has no loser.

The ROM's fight mod does the same (`fight94.asm` `FightStarsBox`). Headless test: `HOLDTEST=end:300,fight:300,fightend`
(the fight once the box is up; `fightendearly`: right at the horn) with `--rule rules.fighting=3`.
