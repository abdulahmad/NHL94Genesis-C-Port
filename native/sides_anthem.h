/* NHL 95 PC's anthem skater (its frame 369, a skater standing on his line facing the camera, his crest showing) backported to
 * NHL 94 Genesis colours: EA-NHL-Tools NHL-exclusive-sprites-PC-colors/pc_to_genesis_backport/idx/pc_369_g94idx.png (abdulahmad,
 * StaticEck, chaos, McMarkis (Mhopkinsinc), Drezz; thanks to smozoma and kingraph). Each character is the pixel's colour in the
 * team's sprite palette (1-15, the cartridge's jersey numbers), 0 clear. Generated from the backport's latest idx (94G-style shading, top waist stripe in one shade, black eyes 2026-12-21); the select-sides screen draws it (frontend.c). */
#define SIDES_ANTHEM_W 20
#define SIDES_ANTHEM_H 36
static const char sides_anthem[SIDES_ANTHEM_H][SIDES_ANTHEM_W + 1] = {
    "000000000bcb00000000",
    "00000000bcccd0000000",
    "00000000dbcbd0000000",
    "00000000d677d0000000",
    "00000000726270000000",
    "0000e000776770000000",
    "0000e00aa777aaa00000",
    "0000e08aa777aaa80000",
    "0000ec9999799998c000",
    "0000ebbcccccccbdb000",
    "0000cbbcccccccbbbc00",
    "0000cbbbccccccbbbc00",
    "0000988bccccccb88900",
    "0000aaabcbbbbbbaaa00",
    "0000988bbbbbbb888900",
    "0000cbb89999984bbc00",
    "0000cb945555549bbc00",
    "0000cb445545554bbc00",
    "00002224544455422200",
    "00002225440444422200",
    "000022e4440444422200",
    "000008e4440344480000",
    "000008e4430344480000",
    "00000c4e4d0d444c0000",
    "000009ced808bcc90000",
    "0000009e8a0a88900000",
    "000000aea000aaa00000",
    "000000ce20002bc00000",
    "0000002e200022200000",
    "00000222e00022220000",
    "000ff222ef0f1222ff00",
    "00f0ff11e0fff11f0f00",
    "000000ffeef0fffff0f0",
    "00000000feeff0ff0000",
    "000000000eee00000000",
    "0000000000ee00000000"
};
