/* The game's own answers where an extension may give others (src/rules.h lines_ext; native.h's jersey questions): the
 * cartridge's. An extension that changes them lists this file in its EXT_OUT (native/ext.h, docs/EXTENSIONS.md) and defines
 * them all itself; one that does not keeps it. */
#include "rules.h"
#include "native.h"

const struct lines_ext *const lines_ext = 0;              /* (the cartridge's lines) */
/* the jersey a team wears: its usual one; no edits to its PC sprite colours */
int native_jersey_alt(int team, int side) { (void)team; (void)side; return 0; }
int native_jersey_worn(int team, int side) { (void)team; return side & 1; }
int classicjersey_pc_has(int tm, int which) { (void)tm; (void)which; return 0; }
int classicjersey_pc(int tm, int which, uint8_t rgb[112][3]) { (void)tm; (void)which; (void)rgb; return 0; }
