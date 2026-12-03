/* Hat trick hats beside the cartridge game (the Game page's "Hat trick hats", RULE_HATS).
 *
 * NHL 94 SNES throws hats onto the ice after a home skater's third goal, from both sides until the next face off
 * (StartHatTrick / UpdateHatTrick in NHL94SNES): ten slots, each thrown at random on its own arc (from either edge, a
 * height that falls with gravity, a landing place), spinning through 3 steps of one of 3 kinds of hat, then sliding to
 * a stop, with a shadow under it. The throws, the arcs, the spin and the slide here are UpdateHatTrick's. NHL 95 PC
 * has none (its ChkScorerMilestone queues a hat trick note to MenuCallbackTrue2, which only returns 1; its LED board
 * has no hat trick picture).
 *
 * Changes from the SNES (Abdul 2026-12-02):
 *  - The art is the SNES's own hat sprites in its own colours (OBJ palette 0), read from the player's NHL 94 SNES ROM beside
 *    the program (none found: no hats), with PC sprites on or off.
 *  - The hats lie on the rink, not on the screen: they stay where they landed as the view moves.
 *  - The instant replay shows them: each game frame's hats are kept with the replay frame being recorded (as the PC
 *    referee is, pcspr.c), and the replay draws the frame on show's.
 *  - Their shadows (the SNES's shadow sprite's shape) are the cartridge skaters' shadow colour, or see-through with
 *    Transparent shadows.
 *  - They fade with the game's fades.
 * The game is not touched: the hats have a random generator of their own, and the SNES's 10 frame wait before the next
 * face off is not added. (RULE_HATS's one change to play, the fade to the face off after the announcer with the PC's
 * between-play, is the game's own: mods/hold.c.) */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#include "game.h"
#include "view.h"
#include "rules.h"
#include "hats.h"
#include "pcspr.h"
#include "shadows.h"

#define NHATS 10

static struct {
    int active;
    unsigned seed;
    struct { int step; int16_t x, y, z, vx, vy, vz; int kind, timer; } h[NHATS];
} H;

static int rule_on(void) { return rules[RULE_HATS] != 0; }

/* ---- UpdateHatTrick ---- */
static unsigned rnd(void)
{
    H.seed ^= H.seed << 13; H.seed ^= H.seed >> 17; H.seed ^= H.seed << 5;
    return H.seed >> 8;
}
static const int frame_time[NHATS] = { 4, 8, 9, 15, 12, 13, 10, 7, 11, 14 };

/* The SNES's throw is in screen pixels (12.4): x from -16 or 272 to a landing 80 to 175, y from 0 to 255 to a landing 96 to
 * 159. Here the same, put on the rink by the view at the throw (x the rink's = the screen's - 128 + the camera, y = Vpos + 112
 * - the screen's; the 16:9 picture's start a side's VIEW_SHIFT further out, so that a hat never pops in at its edge). */
static void throw_hat(int i)
{
    int d0 = (int)(rnd() & 0x3F);
    d0 = ((d0 + (d0 >> 1) + (d0 & 1)) + 0x50) * 16;                  /* the landing x */
    int d1 = (int)((rnd() & 0x3F) + 0x60) * 16;                      /* the landing y */
    int y0 = (int)((rnd() & 0xFF) * 16);
    int d2 = (int)(rnd() & 0x3F) + 0x78;                            /* the flight, in frames */
    int shift = view_shift() * 16;
    int x0 = (d0 & 0x100) ? 0x1100 + shift : -0x100 - shift;
    int cam = view_cam() * 16, vpos = (int16_t)g.Vpos * 16;
    H.h[i].vy = (int16_t)(-((d1 - y0) / d2));                       /* (the rink's y is up the screen) */
    H.h[i].vx = (int16_t)((d0 - x0) / d2);
    H.h[i].x = (int16_t)(x0 - 128 * 16 + cam);
    H.h[i].y = (int16_t)(vpos + 112 * 16 - y0);
    int q = d2 >> 2;
    H.h[i].z = (int16_t)(q * q * 3);
    int k = (int)((rnd() >> 2) & 3);
    if (k) k--;
    H.h[i].kind = k;                                                /* (0 a cap: half of them; 1 a toque; 2 a cowboy hat) */
    H.h[i].vz = 0;
    H.h[i].step = 1;
    H.h[i].timer = frame_time[i];
}

static void move(int i)
{
    if (!(H.h[i].vx | H.h[i].vy)) return;
    H.h[i].x = (int16_t)(H.h[i].x + H.h[i].vx);
    H.h[i].y = (int16_t)(H.h[i].y + H.h[i].vy);
    if (H.h[i].z == 0) {                                             /* on the ice: slides, slowing */
        H.h[i].vz = 0;
        H.h[i].timer = 1000;
        if (H.h[i].vx < 0x10 && H.h[i].vx >= -0x10) { H.h[i].vx = H.h[i].vy = 0; return; }
        H.h[i].vx = (int16_t)(H.h[i].vx - (H.h[i].vx >> 4));
        H.h[i].vy = (int16_t)(H.h[i].vy - (H.h[i].vy >> 4));
        return;
    }
    int z = H.h[i].z - (H.h[i].vz >> 2);
    if (z < 0) { H.h[i].z = 0; return; }
    H.h[i].z = (int16_t)z;
    H.h[i].vz = (int16_t)(H.h[i].vz + 6);
}

static void frame(int steps)
{
    if (!H.active || (g.sflags & HI(sfhor)) || (g.sflags2 & HI(sf2replay))) return;
    for (int i = 0; i < NHATS; i++) {
        if (!H.h[i].step) {
            if (rnd() & 0x7C0) continue;                             /* 1 in 32 a frame */
            throw_hat(i);
            continue;
        }
        H.h[i].timer -= steps;
        if (H.h[i].timer < 0) {
            H.h[i].timer += frame_time[i];
            if (++H.h[i].step == 4) H.h[i].step = 1;
        }
        for (int s = 0; s < steps; s++) move(i);
    }
}

/* ---- the instant replay: the hats of each recorded frame ---- */
#define REP_FRAME 0x62
#define REP_END 0xFFFFAF54u
#define REP_N ((REP_END - RAM_BASE) / REP_FRAME)
typedef struct { uint8_t step, kind; int16_t x, y, z; } rhat;
static struct { uint8_t active; rhat h[NHATS]; } REP[REP_N];
static int rep_last = -1;

static int rep_slot(uint32_t a) { return a >= RAM_BASE && a < REP_END && (a - RAM_BASE) % REP_FRAME == 0 ? (int)((a - RAM_BASE) / REP_FRAME) : -1; }
static int rep_matches(int slot, int rev)
{
    const struct ReplayFrame *f = RAM_AT(struct ReplayFrame, ram_at(RAM_BASE + (uint32_t)slot * REP_FRAME));
    for (int i = 0; i < 12; i++) {
        uint32_t l = f->obj[i];
        int x = (int)(l & 0x3FF), y = (int)((l >> 10) & 0x3FF);
        if (x & 0x200) x -= 0x400;
        if (y & 0x200) y -= 0x400;
        if (rev) { x = -x; y = -y; }
        if (sortobj(i)->Xpos != x || sortobj(i)->Ypos != y) return 0;
    }
    return 1;
}
static void record(void)
{
    int k = rep_slot(g.recbpr);
    if (k < 0) return;
    REP[k].active = (uint8_t)H.active;
    for (int i = 0; i < NHATS; i++)
        REP[k].h[i] = (rhat){ (uint8_t)H.h[i].step, (uint8_t)H.h[i].kind, H.h[i].x, H.h[i].y, H.h[i].z };
}
/* the replay frame on show (its skaters as RestoreReplayFrame put them), -1 none */
static int replay_slot(void)
{
    int rev = (g.sflags4 & HI(4)) != 0, k = -1;
    if (rep_last >= 0) for (int d = 0; d <= 8 && k < 0; d++)          /* (near the last one first: the replay steps a frame or a few) */
        for (int sg = -1; sg <= 1 && k < 0; sg += 2) { int j = ((rep_last + sg * d) % (int)REP_N + (int)REP_N) % (int)REP_N; if (rep_matches(j, rev)) k = j; }
    for (int j = 0; j < (int)REP_N && k < 0; j++) if (rep_matches(j, rev)) k = j;
    rep_last = k;
    return k;
}

static void hook(int ev, int arg)
{
    if (ev == HAT_START) {
        if (!rule_on()) return;
        memset(H.h, 0, sizeof H.h);
        if (!H.seed) H.seed = 2463534242u;
        H.active = 1;
    } else if (ev == HAT_END) H.active = 0;
    else if (ev == HAT_FRAME) {
        static int demo = -1;
        if (demo < 0) demo = SDL_getenv("HATS_DEMO") != NULL;   /* (testing: the hats from the first frame, as after a home hat trick) */
        if (!rule_on()) H.active = 0;
        else if (demo && !H.active && g.demoflag) hook(HAT_START, 0);
        frame(arg > 0 ? arg : 1);
        if (rule_on() && !(g.sflags2 & HI(sf2replay))) { record(); rep_last = -1; }
    }
}

/* ---- the art: NHL 94 SNES's own hat sprites, from the player's ROM ---- */
/* The hats are 8 x 8 tiles, the last of SpriteFrames' bank $8E: 61 bytes a frame (29 of header and piece, 32 of tile) from the
 * first hat's tile at $8E8000 + 22098, the 3 spin steps of the cap, the toque and the cowboy hat, then the shadow.
 * UpdateHatTrick draws them with OBJ palette 0 ($2000: priority 2, palette 0), which holds the rink's BG palette 0 (setupice copies
 * RinkPalette to palbuffer and palbuffer + $100; SetTeamColors never touches row 8): a pink cap, a grey toque, a gold and blue
 * cowboy hat. RinkPalette is at $9AD0B6 (LoROM, 1 MB). The ROM is the player's own, found beside the program, never shipped. */
#define HAT_TILE  (0x70000 + 22098)         /* hat 0's tile (file offset, no header) */
#define HAT_STRIDE 61
#define HAT_FRAMES 10                       /* nine hats, then the shadow */
#define PAL_AT    0xD50B6                   /* RinkPalette: BG palette 0 = OBJ palette 0 on the rink */
#define PATHMAX 1024
#define LISTMAX 2048
#define WALK_DEPTH 3

static struct {
    SDL_atomic_t found, searched;
    uint8_t tile[HAT_FRAMES][64];           /* 8 x 8 colour indices */
    uint32_t rgb[16];
} R;

static int parse(const uint8_t *r, long size)
{
    long off = size == 0x100200 ? 0x200 : size == 0x100000 ? 0 : -1;       /* (a copier's 512 byte header) */
    if (off < 0) return 0;
    r += off;
    static const uint8_t head[16] = { 0x01, 0x00, 0xFE, 0xFF, 0x03, 0x00, 0xFC, 0xFF, 0xFF, 0xFF, 0x20, 0x00, 0x00, 0x00, 0x1D, 0x00 };
    if (memcmp(r + HAT_TILE - 29 + 2, head, 16)) return 0;                  /* NHL 94 SNES's first hat frame */
    for (int k = 0; k < HAT_FRAMES; k++) {
        const uint8_t *t = r + HAT_TILE + HAT_STRIDE * k;
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                int b = 7 - x;
                R.tile[k][y * 8 + x] = (uint8_t)(((t[2 * y] >> b) & 1) | (((t[2 * y + 1] >> b) & 1) << 1) |
                                                 (((t[16 + 2 * y] >> b) & 1) << 2) | (((t[16 + 2 * y + 1] >> b) & 1) << 3));
            }
    }
    for (int c = 0; c < 16; c++) {
        unsigned v = (unsigned)(r[PAL_AT + c * 2] | r[PAL_AT + c * 2 + 1] << 8), cr = v & 31, cg = (v >> 5) & 31, cb = (v >> 10) & 31;
        R.rgb[c] = 0xFF000000u | (cr << 3 | cr >> 2) << 16 | (cg << 3 | cg >> 2) << 8 | (cb << 3 | cb >> 2);
    }
    return 1;
}

static int ieq(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return !*a && !*b;
}
static int ends(const char *s, const char *e) { size_t a = strlen(s), b = strlen(e); return a >= b && ieq(s + a - b, e); }
static int is_dir(const char *p) { struct stat st; return stat(p, &st) == 0 && S_ISDIR(st.st_mode); }
static long file_len(const char *p) { struct stat st; return stat(p, &st) == 0 ? (long)st.st_size : -1; }

static int walk(const char *dir, int depth, char (*list)[PATHMAX], int n)
{
    /* a folder's own files first, then its folders (never the build's obj) */
    for (int pass = 0; pass < 2; pass++) {
        DIR *d = opendir(dir);
        struct dirent *e;
        if (!d) return n;
        while ((e = readdir(d)) && n < LISTMAX) {
            char p[PATHMAX];
            if (e->d_name[0] == '.') continue;
            snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
            if (is_dir(p)) {
                if (pass == 1 && depth > 0 && strcmp(e->d_name, "obj")) n = walk(p, depth - 1, list, n);
            } else if (pass == 0) snprintf(list[n++], PATHMAX, "%s", p);
        }
        closedir(d);
    }
    return n;
}

static int read_rom(const char *path)
{
    long n = file_len(path);
    if (n != 0x100000 && n != 0x100200) return 0;
    FILE *f = fopen(path, "rb");
    uint8_t *b = f ? malloc((size_t)n) : NULL;
    int ok = b && fread(b, 1, (size_t)n, f) == (size_t)n && parse(b, n);
    if (f) fclose(f);
    free(b);
    return ok;
}

static int find_in(const char *dir)
{
    static char list[LISTMAX][PATHMAX];
    int n = walk(dir, WALK_DEPTH, list, 0);
    for (int i = 0; i < n; i++)
        if ((ends(list[i], ".sfc") || ends(list[i], ".smc") || ends(list[i], ".bin") || ends(list[i], ".rom")) && read_rom(list[i])) {
            fprintf(stderr, "Hat trick hats: %s\n", list[i]);
            return 1;
        }
    return 0;
}

static int finder(void *dir)
{
    if (SDL_AtomicGet(&R.searched)) { SDL_free(dir); return 0; }
    int ok = find_in((const char *)dir) || find_in(".");
    if (!ok) fprintf(stderr, "Hat trick hats: no NHL 94 SNES ROM found beside the program\n");
    SDL_MemoryBarrierRelease();
    SDL_AtomicSet(&R.found, ok);
    SDL_AtomicSet(&R.searched, 1);
    SDL_free(dir);
    return 0;
}

void hats_start(void)
{
    static int started;
    if (started) return;
    started = 1;
    hat_hook = hook;
    char *base = SDL_GetBasePath();
    SDL_Thread *t = SDL_CreateThread(finder, "hats", base ? SDL_strdup(base) : SDL_strdup("."));
    if (base) SDL_free(base);
    if (t) SDL_DetachThread(t);
}
int hats_load_file(const char *path)
{
    int ok = read_rom(path);
    SDL_AtomicSet(&R.found, ok);
    SDL_AtomicSet(&R.searched, 1);
    return ok;
}
void hats_wait(void) { while (!SDL_AtomicGet(&R.searched)) SDL_Delay(5); }
int hats_searched(void) { return SDL_AtomicGet(&R.searched); }
int hats_found(void) { return SDL_AtomicGet(&R.searched) && SDL_AtomicGet(&R.found); }
int hats_active(void) { return H.active; }


/* ---- drawing ---- */
static uint32_t over(uint32_t dst, uint32_t src)                   /* src premultiplied over dst */
{
    unsigned a = src >> 24, o = 0xFF000000u;
    for (int k = 0; k < 3; k++) {
        int sh = 16 - 8 * k;
        unsigned d = dst >> sh & 255, s = src >> sh & 255, v = s + d * (255 - a) / 255;
        o |= (v > 255 ? 255 : v) << sh;
    }
    return o;
}
/* the shadow: the SNES's shadow sprite's shape, in the cartridge's skaters' shadow colour (team palette colour 15: the SNES's own
 * colours for it are its ice's), or with Transparent shadows (shadows.c) black at its 30% */
#define SHADOW_A 30
static uint32_t shadow_solid(const struct mdrt_vdp *vdp) { return pclayers_unfaded(vdp, 47); }

typedef struct { int sx, sy, sz, frame; } shown;

/* where the hats show: as the cartridge's sprites would, the last low sprite (under the skaters, the windows, the boxes and the near
 * boards: pcspr.c's layer masks), and not over the PC's pictures (pclayers_drawn) */
static uint8_t vis[320 * 240];
static int vis_ok;
static const uint8_t *drawn;
static void visible(const shown *s, int w, int h)
{
    int x0 = s->sx - 3, y0 = s->sy - s->sz - 5;
    vis_ok = w <= 320 && h <= 240 && pclayers_mask_low(x0, y0, 10, s->sz + 14, w, h, vis);
}
static int shows(int x, int y) { return (!vis_ok || vis[y * 320 + x]) && !(drawn && drawn[y * 320 + x]); }

/* one SNES tile at x0, y0 (UpdateHatTrick's: the hat at x - 2, y - z - 4, its shadow at x - 2, y) */
static void tile(uint32_t *pic, int w, int h, int pitch, int k, int x0, int y0, int shadow, uint32_t solid, int see)
{
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            int c = R.tile[k][y * 8 + x], px = x0 + x, py = y0 + y;
            if (!c || px < 0 || px >= w || py < 0 || py >= h || !shows(px, py)) continue;
            uint32_t *p = &pic[(long)py * pitch + px];
            if (!shadow) *p = pclayers_faded(R.rgb[c]);
            else if (see) *p = over(*p, (uint32_t)(SHADOW_A * 255 / 100) << 24);   /* (black, see-through) */
            else *p = solid;
        }
}

void hats_present(const struct mdrt_vdp *vdp, uint32_t *pic, int w, int h, int pitch)
{
    if (!rule_on() || !hats_found() || !g.demoflag || !pclayers_rink()) return;
    int replay = (g.sflags2 & HI(sf2replay)) != 0, rev = (g.sflags4 & HI(4)) != 0;
    int active = H.active, k = -1;
    if (replay) { k = replay_slot(); active = k >= 0 && REP[k].active; }
    if (!active) return;
    shown list[NHATS];
    int n = 0;
    int cam = view_cam(), shift = view_shift(), vpos = (int16_t)g.Vpos;
    for (int i = 0; i < NHATS; i++) {
        int step, kind, x, y, z;
        if (replay) { const rhat *r = &REP[k].h[i]; step = r->step; kind = r->kind; x = r->x; y = r->y; z = r->z; if (rev) { x = -x; y = -y; } }
        else { step = H.h[i].step; kind = H.h[i].kind; x = H.h[i].x; y = H.h[i].y; z = H.h[i].z; }
        if (!step) continue;
        shown s = { (x >> 4) - cam + 128 + shift, 112 - ((y >> 4) - vpos), z >> 4, kind * 3 + step - 1 };
        int j = n++;
        while (j > 0 && list[j - 1].sy > s.sy) { list[j] = list[j - 1]; j--; }   /* (the far ones first) */
        list[j] = s;
    }
    int see = shadows_on();
    uint32_t solid = pclayers_faded(shadow_solid(vdp));
    const struct mdrt_vdp *shown_vdp = pclayers_vdp();
    pclayers_mask_begin(shown_vdp ? shown_vdp : vdp);
    drawn = pclayers_drawn();
    for (int i = 0; i < n; i++) { visible(&list[i], w, h); tile(pic, w, h, pitch, 9, list[i].sx - 2, list[i].sy, 1, solid, see); }
    for (int i = 0; i < n; i++) { visible(&list[i], w, h); tile(pic, w, h, pitch, list[i].frame, list[i].sx - 2, list[i].sy - list[i].sz - 4, 0, 0, 0); }
}

/* testing: the ten SNES frames (the 3 kinds' 3 steps, then the shadow) in the ROM's colours, 10 pixels apart on a grey sheet */
void hats_sheet(uint32_t *out, int w, int h)
{
    for (int i = 0; i < w * h; i++) out[i] = 0xFF000000u | 0xD8E0E8;
    for (int k = 0; k < HAT_FRAMES; k++)
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                int c = R.tile[k][y * 8 + x], px = k * 10 + 1 + x, py = 1 + y;
                if (c && px < w && py < h) out[py * w + px] = R.rgb[c];
            }
}
