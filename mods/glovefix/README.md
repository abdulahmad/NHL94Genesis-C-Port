# Glove and jersey pixel fixes

- The NHL 94 Genesis ROM's mod: glovefix.
- Game page row: Glove fixes (Players), off in every preset. Command line: `--glove-fix`. Host side only: it writes the fixed pixels into the port's copy of the ROM in memory, after the cartridge's check at power on
  (and puts the stock bytes back before each power on, so the check sees them), so it lives in `host/` and is built as native/ is (no game routine of its own).

Abdul's hand-painted fixes to the skater sprites (2026-12-16): 520 pixels in 113 sprite tiles on 71 skater frames, the ROM
mod's `mods/glovefix/pixels.txt` (`tile tx ty from to`). Only those pixels change, and only when every one of them holds its
`from` index in the Spritetiles in use. Picture only: the game's RAM is not touched, nothing more goes to VRAM, and with the PC
sprites on (the Recommended preset, drawn from their own templates) it has no effect: it only shows with the Genesis sprites.

## Files

- `host/glovefix.c`: the fixed pixels, written into the ROM in memory once the cartridge's check has passed (`glovefix_frame`, from native/hal_native.c's vblank), and the stock bytes put back before each power on (`glovefix_before_start`, from native/main.c).
- `host/glovefix.h`: its Game page switch and those two calls.
- `host/glovefix_pixels.inc`: the ROM mod's list as C, made by `gen_pixels.py`.
- `gen_pixels.py`: `python3 -I mods/glovefix/gen_pixels.py ../NHL94Genesis/mods/glovefix/pixels.txt` remakes the .inc from the ROM's list.

The writer in `host/glovefix.c` also carries the Black eyes row's list (mods/eyefix/): each list its own switch, the stock bytes
with every list that is on applied in turn.
