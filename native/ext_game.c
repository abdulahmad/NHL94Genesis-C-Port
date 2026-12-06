/* The window's own answers where an extension may give others (native.h's jersey and sound questions, layers.h's): each team's
 * usual jersey, no pictures of an extension's in the layers, no sound of its own.
 * mods/cartridge.c has the game side's. An extension that changes them lists this file in its EXT_OUT (native/ext.h,
 * docs/EXTENSIONS.md) and defines them all itself; one that does not keeps it. */
#include "native.h"
#include "layers.h"

/* the jersey a team wears: its usual one; no edits to its PC sprite colours */
int native_jersey_alt(int team, int side) { (void)team; (void)side; return 0; }
int native_jersey_worn(int team, int side) { (void)team; return side & 1; }
int classicjersey_pc_has(int tm, int which) { (void)tm; (void)which; return 0; }
int classicjersey_pc(int tm, int which, uint8_t rgb[112][3]) { (void)tm; (void)which; (void)rgb; return 0; }

/* no cartridge sprites taken out, no pictures standing on the rink of an extension's (layers.h) */
const struct mdrt_vdp *pclayers_vdp(void) { return 0; }
const struct mdrt_vdp *pclayers_sides_vdp(void) { return 0; }
const uint8_t *pclayers_sprites(void) { return 0; }
/* a cartridge frame's picture in an extension's sprite set: none */
int pcspr_pc_frame(int fr) { (void)fr; return -1; }

/* no sound of an extension's: no voice, no cartridge sound played by another */
int announcer_speaking(void) { return 0; }
int pcsfx_mutes(uint32_t stream) { (void)stream; return 0; }
int pcsfx_takes(int id) { (void)id; return 0; }
/* the Sega CD's scouting report as the disc has it: no clips of an extension's */
int voiceclips_on(void) { return 0; }
void voiceclips_log(const char *fmt, ...) { (void)fmt; }
void voiceclips_scout_begin(int disc) { (void)disc; }
int voiceclips_scout_paragraph(int n) { (void)n; return -1; }
int16_t *voiceclips_scout_copy(int idx, long *len) { (void)idx; *len = 0; return 0; }
int voiceclips_scout_frames(int idx) { return idx == VC_SILENT ? VC_SILENT_FRAMES : 0; }
const uint8_t *voiceclips_scout_text(int idx) { return idx == VC_SILENT ? (const uint8_t *)"\r\n" : 0; }
