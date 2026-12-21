# Black eyes

- The NHL 94 Genesis ROM's mod: eyefix (Black eyes and mouths).
- Game page row: Black eyes (Players), on in the Recommended preset (Abdul 2026-12-21), off in Cartridge and Sega CD. Command line: `--black-eyes`. Host side only, as Glove fixes: it
  writes the pixels into the port's copy of the ROM in memory after the cartridge's check at power on (and puts the stock bytes
  back before each power on, so the check sees them), so it lives in `host/` and is built as native/ is.

Abdul 2026-12-21: the stock sprites' eyes should be black. The cartridge draws its rink sprites' eyes and mouths with whatever
index sits there in the team's palette line (mostly 13, the darkest helmet / jersey shade): light grey or white on a white team,
dark red on Chicago's away. The ROM mod's `mods/eyefix/pixels.txt` lists them (`tile tx ty from to`: 355 pixels in 242 sprite
tiles on 234 frames, each to black, index 2; no tile pixel another frame shows as anything else). Only those pixels change, and
only when every one of them holds its `from` index in the Spritetiles in use. Picture only: with the PC sprites on (drawn from
their own templates) it has no effect.

## Files

- `host/eyefix.c`: the list and the row's switch. The writing is the Glove fixes' writer (`mods/glovefix/host/glovefix.c`), which
  takes both lists: each is checked on its own, and the bytes written are the stock bytes with every list that is on applied in
  turn, so the two never undo each other (both blacken two of frame 747's eye pixels).
- `host/eyefix.h`: its Game page switch.
- `host/eyefix_pixels.inc`: the ROM mod's list as C, made by `gen_pixels.py`.
- `gen_pixels.py`: `python3 -I mods/eyefix/gen_pixels.py ../NHL94Genesis/mods/eyefix/pixels.txt` remakes the .inc from the ROM's list.
