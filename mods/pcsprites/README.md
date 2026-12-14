# PC player sprites

The players in NHL 95 PC's pictures, from the same data the ROM's pcsprites mod builds.

- The NHL 94 Genesis ROM's mod: pcsprites.
- Game page row: PC player sprites (RULE_PCSPRITES, RULE_FACEOFF_PC). Off is the cartridge's game: `make VANILLA=1` leaves this folder out (`native/vanilla/mods.c` stands in).
- Hook in src/period.c AddArenaAnimSprite: with the PC's bench men (pcs_bench_men), the cartridge's bench men's animations (arena animations 6, a face-off by the benches, and 7, a check into the bench) are not drawn over them, as the ROM's PcsArenaChk.

## Files

- `pcsprites.c`: RULE_PCSPRITES: the players in NHL 95 PC's pictures, as the NHL 94 Genesis ROM's pcsprites mod draws them (NHL94Genesis
- `host/pcsprites.c`: RULE_PCSPRITES's host side (mods/pcsprites/pcsprites.c draws): where its data is, and the bus window it serves to the VDP's DMA.
