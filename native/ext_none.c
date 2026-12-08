/* No extension (native/ext.h): this repository's own build. Every extension point answers "nothing added", so the game is
 * what this repository's options make it. `make EXTENSION=dir` leaves this file out and links the extension's in its place. */
#include "ext.h"
#include <stddef.h>

void ext_init(void) {}
void ext_rosters_used(void) {}
void ext_setup_options(const char *file) { (void)file; }
void ext_season_at(uint32_t routine, int at_return) { (void)routine; (void)at_return; }
int ext_season_call(uint32_t *addr) { (void)addr; return 0; }
int ext_season_open(int mode) { return mode; }
int ext_click_areas(int rect[][4], uint32_t press[], int max, int *w, uint32_t *back) { (void)rect; (void)press; (void)max; (void)w; (void)back; return 0; }
void ext_season_over(int phase) { (void)phase; }
uint8_t *ext_net_package(size_t *size) { *size = 0; return NULL; }
void ext_net_use(const uint8_t *b, size_t size) { (void)b; (void)size; }
uint8_t *ext_net_guest_part(size_t *size) { *size = 0; return NULL; }
void ext_net_host_take(int machine, const uint8_t *b, size_t size) { (void)machine; (void)b; (void)size; }
int ext_net_room(int open) { (void)open; return 0; }
int ext_link_line(void) { return 0; }
const char *ext_link_word(void) { return ""; }
void ext_link_change(int d2) { (void)d2; }
int ext_jerseys(int team, int away, const char **names, int max) { (void)team; (void)away; (void)names; (void)max; return 0; }
int ext_jersey(int team, int away, int k, uint16_t c[16]) { (void)team; (void)k; (void)c; return away; }
void ext_jerseys_picked(int side, int team, int k) { (void)side; (void)team; (void)k; }

int ext_rows(ext_row **rows) { *rows = 0; return 0; }
int ext_sections(const ext_section **sections) { *sections = 0; return 0; }
void ext_row_changed(int row, int value, int setting_up) { (void)row; (void)value; (void)setting_up; }
int ext_rules(struct mdrt_sdl_option *slots, int count) { (void)slots; (void)count; return 0; }
void ext_rules_now(uint8_t *now, const uint8_t *next) { (void)now; (void)next; }
int ext_more_rows(ext_more **more) { *more = 0; return 0; }
void ext_more_changed(int k, int value, int setting_up) { (void)k; (void)value; (void)setting_up; }
int ext_row_default(const char *key, int def) { (void)key; return def; }
int ext_intro_on(void) { return 0; }
const char *ext_window_title(void) { return NULL; }
int ext_square(void) { return 0; }
int ext_square_bounds(int rev, int b[4]) { (void)rev; (void)b; return 0; }
int ext_square_hidden(const struct mdrt_vdp *v, int window, int cell) { (void)v; (void)window; (void)cell; return 0; }
const char *ext_row_dimmed(const char *key) { (void)key; return NULL; }
int ext_intro_start(uint32_t dev, unsigned rate) { (void)dev; (void)rate; return 0; }
int ext_intro_tick(void) { return 0; }
void ext_intro_pause(int on) { (void)on; }
int ext_intro_playing(void) { return 0; }
uint32_t ext_intro_end_colour(void) { return 0xFF000000u; }
void ext_start(void) {}
void ext_frame(void) {}
void ext_mix(int32_t *mixed, int n, int rate) { (void)mixed; (void)n; (void)rate; }
void ext_pads(uint16_t *b, int n) { (void)b; (void)n; }
int ext_menu_faces(uint16_t face[3]) { (void)face; return 0; }
int ext_arg(int argc, char **argv, int *i) { (void)argc; (void)argv; (void)i; return 0; }
int ext_setup(void) { return -1; }
void ext_compose(int stage, const struct mdrt_vdp *v, const uint16_t *px, int vstride, uint32_t *pic, int w, int h, int stride)
{
    (void)stage; (void)v; (void)px; (void)vstride; (void)pic; (void)w; (void)h; (void)stride;
}
size_t ext_state_save(uint8_t *out) { (void)out; return 0; }
int ext_state_load(const uint8_t *in, size_t n) { (void)in; return n ? -1 : 0; }
int ext_state_old(int version, const uint8_t *in, size_t n) { (void)version; (void)in; (void)n; return 0; }   /* (the parts skipped) */
int ext_layers_begin(const struct mdrt_vdp **v, const uint16_t **px, int *vstride, uint32_t *pic, int w, int h, int stride)
{
    (void)v; (void)px; (void)vstride; (void)pic; (void)w; (void)h; (void)stride;
    return 0;
}
void ext_layers(int stage, const struct mdrt_vdp *v, const uint16_t *px, int vstride, uint32_t *pic, int w, int h, int stride)
{
    (void)stage; (void)v; (void)px; (void)vstride; (void)pic; (void)w; (void)h; (void)stride;
}
void ext_sides(int replay, const struct mdrt_vdp *v, uint32_t *out, int opitch, int M, int w, int h)
{
    (void)replay; (void)v; (void)out; (void)opitch; (void)M; (void)w; (void)h;
}
int ext_rink_drawn(void) { return 0; }
int ext_skater(int team, int which, int away, uint32_t *out, int ow, int oh) { (void)team; (void)which; (void)away; (void)out; (void)ow; (void)oh; return -1; }
void ext_shot(const struct mdrt_vdp *v, const uint32_t *pic, int w, int h, const char *path, int screen) { (void)v; (void)pic; (void)w; (void)h; (void)path; (void)screen; }
const char *ext_shot_state(void) { return ""; }
int ext_present(const struct mdrt_vdp *v, uint32_t *out, int opitch, int w, int h, int wide) { (void)v; (void)out; (void)opitch; (void)h; (void)wide; return w; }
