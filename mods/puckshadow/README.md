# Puck shadow

- The NHL 94 Genesis ROM's mod: puckshadow.
- Game page row: Puck shadow (cartridge / players' colour; players' colour in Recommended). Headless: `--puck-shadow`.
- Picture only: it lives in `host/` and is built as native/ is. The puck's shadow (frame 394, one 8 x 8 piece in the rink's
  palette line 0, colour 8: pale pink) is drawn in palette line 2 with its colour 8 pixels as colour 15, the mid blue of the
  players' shadows. The piece comes through `spr_art_hook` (in front of NHL 93's fight frames) and its tile through a bus
  window at 0xDC0000; the game's RAM is not touched.

## Files

- `host/puckshadow.c`: the row's value, the recoloured piece and tile, the hook and the bus window.
- `host/puckshadow.h`: its interface and `PUCKSHADOW_BUS`.
