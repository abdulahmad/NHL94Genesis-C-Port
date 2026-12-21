/* Team logos and centre ice in full colour (logocolor.h). Abdul 2026-11-28: the logos at the game's own resolution, in as many
 * colours as they need, blended into whatever they are on (the setup screen's white, the ice).
 *
 * The game draws the roster set's 16-colour logo and centre ice as it always has (the vanilla game is untouched).
 *
 * The logos (the menus', the scoreboard's): each frame, the characters in video RAM are matched against the tiles of every
 * team's logo the roster set has in full colour (each of the 4 ways a tile can be flipped). A logo counts as on a plane only
 * where the plane's map lays out the game's own 16-colour picture whole (placed()): three quarters of its cells, and of those
 * no other team's picture has, each at its place and the way it is flipped. Where a plane shows a logo so placed, the pixel
 * the full-colour picture has at that place goes on the screen instead of the game's, blended over what is behind it and
 * darkened as the game's own logo is (the menus' fades).
 *
 * The centre ice and the Realistic red line are not matched or looked for: they are at one place of the rink, which plane B's
 * scroll gives for every pixel of the screen (see "the centre ice" below; tools/centreicecheck.py holds it). */
#include "frame.h"
#include <stdlib.h>
#include <string.h>
#include "layers.h"
#include "native.h"
#include "logocolor.h"
#include "wide.h"
#include "game.h"
#include "symbols_gen.h"

enum { KIND_LOGO };
struct tile { uint8_t kind, flip, cx, cy; uint16_t team; uint64_t key; };   /* one of a picture's tiles, flipped flip (1 h, 2 v) */

static struct tile *tiles;           /* every full-colour picture's tiles, each of its 4 flips, sorted by key */
static int ntiles;
static uint64_t known_gen = ~0ull;
static int known_any;
static int on;                       /* (the options: 1 the logos, logocolor_set; 2 the centre ice, logocolor_ice; 4 its arena text; 8 its red line;
                                      * 16 | 32 the Colours row, logocolor_colours: 32 the logos, 16 the game's own crest in full colour) */
/* each picture's cells (kind, team): its size in cells, those not of one colour (which the game's own picture shows), and of
 * those the ones no other team's picture of its kind has (the cells that tell one team's picture from another's) */
#define CELLS 256                            /* (ROSTERS_FULL_ICE: 16 x 16 cells) */
static struct shape { uint8_t cols, rows; uint16_t used, own; uint8_t cell[CELLS]; } shape[1][ROSTERS_MAX];   /* (cell: 1 used, 3 own) */

static void set_bit(int bit, int v) { if (v) __atomic_or_fetch(&on, bit, __ATOMIC_RELAXED); else __atomic_and_fetch(&on, ~bit, __ATOMIC_RELAXED); }
void logocolor_set(int v) { set_bit(1, v); }
void logocolor_ice(int v) { set_bit(2, v); }
void logocolor_ice_text(int v) { set_bit(4, v); }
void logocolor_ice_line(int v) { set_bit(8, v); }
/* the Colours row: and the PC sprites' jerseys in their NHL 95 PC colours (mods/pcsprites/host), here so that an extension with
 * its own logocolor.c, whose men and benches are its own pictures, leaves them out */
void logocolor_colours(int v) { set_bit(16 | 32, v); pcs_full_set(v); }
int logocolor_colours_on(void) { return (__atomic_load_n(&on, __ATOMIC_RELAXED) & 32) != 0; }

static uint64_t key_of(const uint8_t b[32])
{
    uint64_t h = 1469598103934665603ull;
    for (int i = 0; i < 32; i++) h = (h ^ b[i]) * 1099511628211ull;
    return h;
}

/* the 4bpp tile (VRAM order) of cell cx, cy of px (w wide), flipped flip */
static void tile_of(const uint8_t *px, int w, int cx, int cy, int flip, uint8_t out[32])
{
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x += 2) {
            int sx0 = flip & 1 ? 7 - x : x, sx1 = flip & 1 ? 6 - x : x + 1, sy = flip & 2 ? 7 - y : y;
            int a = px[(cy * 8 + sy) * w + cx * 8 + sx0] & 15, b = px[(cy * 8 + sy) * w + cx * 8 + sx1] & 15;
            out[y * 4 + x / 2] = (uint8_t)(a << 4 | b);
        }
}

static int by_key(const void *a, const void *b)
{
    uint64_t x = ((const struct tile *)a)->key, y = ((const struct tile *)b)->key;
    return x < y ? -1 : x > y;
}

static void add(int kind, int team, const uint8_t *px, int w, int h)
{
    for (int cy = 0; cy < h / 8; cy++)
        for (int cx = 0; cx < w / 8; cx++)
            for (int f = 0; f < 4; f++) {
                uint8_t b[32];
                tile_of(px, w, cx, cy, f, b);
                int uniform = 1;                             /* (a tile of one colour is everywhere: plain ice, plain white; never matched) */
                for (int i = 1; i < 32 && uniform; i++) uniform = b[i] == b[0];
                if (uniform && (b[0] >> 4) == (b[0] & 15)) continue;
                if (!f && cy * (w / 8) + cx < CELLS) shape[kind][team].cell[cy * (w / 8) + cx] = 1;
                struct tile *t = &tiles[ntiles++];
                t->kind = (uint8_t)kind; t->flip = (uint8_t)f; t->cx = (uint8_t)cx; t->cy = (uint8_t)cy; t->team = (uint16_t)team;
                t->key = key_of(b);
            }
}

/* the roster set's pictures' tiles, again when the roster set changed */
static void learn(void)
{
    uint64_t gen;
    rosters_full_colour(0, &gen);
    if (gen == known_gen) return;
    known_gen = gen;
    free(tiles);
    tiles = NULL;
    ntiles = 0;
    known_any = 0;
    int n = 0;
    for (int t = 0; t < ROSTERS_MAX; t++) {
        const struct rosters_full *F = rosters_full_colour(t, NULL);
        if (!F) return;
        n += F->has_logo ? 36 : 0;
    }
    if (!n || !(tiles = malloc(sizeof *tiles * (size_t)n * 4))) return;
    memset(shape, 0, sizeof shape);
    for (int t = 0; t < ROSTERS_MAX; t++) {
        const struct rosters_full *F = rosters_full_colour(t, NULL);
        if (F->has_logo) { shape[KIND_LOGO][t].cols = shape[KIND_LOGO][t].rows = ART_LOGO / 8; add(KIND_LOGO, t, F->logo_px, ART_LOGO, ART_LOGO); }
    }
    qsort(tiles, (size_t)ntiles, sizeof *tiles, by_key);
    for (int i = 0; i < ntiles; ) {                      /* (a cell is its team's own when no other team's picture of its kind has its tile) */
        int j = i, shared = 0;
        while (j < ntiles && tiles[j].key == tiles[i].key) j++;
        for (int k = i + 1; k < j && !shared; k++) shared = tiles[k].team != tiles[i].team || tiles[k].kind != tiles[i].kind;
        for (int k = i; k < j; k++) {
            struct shape *S = &shape[tiles[k].kind][tiles[k].team];
            int c = tiles[k].cy * S->cols + tiles[k].cx;
            if (!tiles[k].flip && c < CELLS && S->cell[c]) S->cell[c] = shared ? 1 : 3;
        }
        i = j;
    }
    for (int k = 0; k < 1; k++)
        for (int t = 0; t < ROSTERS_MAX; t++)
            for (int c = 0; c < CELLS; c++) { shape[k][t].used += shape[k][t].cell[c] != 0; shape[k][t].own += shape[k][t].cell[c] == 3; }
    known_any = 1;
}

static const struct tile *find(uint64_t key)
{
    int lo = 0, hi = ntiles - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (tiles[m].key == key) { while (m > 0 && tiles[m - 1].key == key) m--; return &tiles[m]; }
        if (tiles[m].key < key) lo = m + 1; else hi = m - 1;
    }
    return NULL;
}

static uint16_t vword(const mdrt_vdp *v, uint32_t a)
{
    a &= 0xFFFE;
    return (uint16_t)(v->s.vram[a] << 8 | v->s.vram[a + 1]);
}

/* the background each picture's clear pixels show this frame and the last time they showed, without the game's fade */
static struct { uint32_t now, best; int seen; } bg[ROSTERS_MAX];

/* c (ARGB) over under (both without the game's fade: pclayers_faded fades the result as the game's colours are) */
/* c (ARGB) over under, its cover by fade / 256 (FADE: the centre ice painted a little into the ice, not on it); both without the
 * game's fade (pclayers_faded fades the result) */
#define FADE 218                        /* (of 256: Abdul 2026-11-29, the centre ice faded a little into the ice) */
static uint32_t over(uint32_t c, uint32_t under, int fade)
{
    int a = (int)(c >> 24) * fade / 256;
    uint32_t out = 0xFF000000u;
    for (int s = 0; s < 24; s += 8) {
        int fg = (int)(c >> s & 0xFF), bk = (int)(under >> s & 0xFF);
        out |= (uint32_t)((fg * a + bk * (255 - a)) / 255) << s;
    }
    return out;
}

/* (a red or pink, not the yellow of the boards' bottom (CC AA 22): its green and blue alike. The red line went over the kickplate, Abdul
 * 2026-11-30) */
static int reddish(uint32_t c) { int r = c >> 16 & 0xFF, gr = c >> 8 & 0xFF, b = c & 0xFF; return r > gr + 24 && r > b + 24 && abs(gr - b) < 64; }

/* the season's red line's period: the fewest pixels its pattern repeats in (its centre dot left out), so that past the picture's
 * ends (the rink is wider than its 256) the pattern goes on: held at its end pixel, a hole or a solid stretch ran to the boards
 * (Abdul 2026-11-30, Columbus: a hole on the left, solid on the right) */
static int line_period(const struct rosters_full *F)
{
    static const struct rosters_full *last;
    static uint32_t sum;
    static int per;
    int w = F->line_w, c = w / 2;
    uint32_t s = 0;
    for (int i = 0; i < w * ROSTERS_LINE_H; i++) s = s * 31 + F->line[i];
    if (F == last && s == sum) return per;
    last = F; sum = s; per = w;
    for (int p = 1; p < w / 2 && per == w; p++) {
        int ok = 1;
        for (int y = 0; y < ROSTERS_LINE_H && ok; y++)
            for (int i = 0; i + p < w && ok; i++) {
                if (abs(i - c) <= 4 || abs(i + p - c) <= 4) continue;
                if (F->line[y * w + i] != F->line[y * w + i + p]) ok = 0;
            }
        if (ok) per = p;
    }
    return per;
}

/* a logo's fade this frame, per component (0 .. 256): its colours on the screen (the palette line the game drew it in) against the
 * roster set's own for it (logo_colours: what the game loads there). The menus' fades and their palette loads are the game's own
 * (cramfade, TeamIcons' palcount), not the rink's that pclayers follows: by that the logos went black for 2 to 4 frames as the
 * setup screen and the matchups came up (#290, found frame by frame) */
static void logo_fade(const mdrt_vdp *v, int team, int line, int k[3])
{
    const uint16_t *L = rosters_team((uint16_t)team)->logo_colours;
    long cur[3] = { 0, 0, 0 }, unf[3] = { 0, 0, 0 };
    for (int i = 1; i < 16; i++) {
        uint32_t a = mdrt_vdp_rgb(v->s.cram[(line * 16 + i) & 63], MDRT_RGB_GPGX), b = mdrt_vdp_rgb(L[i], MDRT_RGB_GPGX);
        for (int s = 0; s < 3; s++) { cur[s] += a >> (16 - 8 * s) & 255; unf[s] += b >> (16 - 8 * s) & 255; }
    }
    long ct = cur[0] + cur[1] + cur[2], ut = unf[0] + unf[1] + unf[2];
    for (int s = 0; s < 3; s++) {
        long r = unf[s] ? cur[s] * 256 / unf[s] : ut ? ct * 256 / ut : 256;   /* (a component the logo has none of: as the others) */
        k[s] = r > 256 ? 256 : (int)r;
    }
}

static uint32_t dim(uint32_t c, const int k[3])
{
    uint32_t o = c & 0xFF000000u;
    for (int s = 0; s < 3; s++) o |= (uint32_t)((int)(c >> (16 - 8 * s) & 255) * k[s] / 256) << (16 - 8 * s);
    return o;
}

static uint32_t blend(uint32_t c, uint32_t under)
{
    uint32_t a = c >> 24, out = 0xFF000000u;
    for (int s = 0; s < 24; s += 8) {
        int fg = (int)(c >> s & 0xFF), bk = (int)(under >> s & 0xFF);
        out |= (uint32_t)((fg * (int)a + bk * (255 - (int)a)) / 255) << s;
    }
    return out;
}


/* the planes' maps: where each is in video RAM and its size in cells */
struct planes { uint32_t ta, tb, tw; int pw, ph, ww; };
static void planes_of(const mdrt_vdp *v, struct planes *P)
{
    static const int cells[4] = { 32, 64, 32, 128 };
    P->pw = cells[v->s.reg[16] & 3]; P->ph = cells[(v->s.reg[16] >> 4) & 3];
    P->ta = (uint32_t)(v->s.reg[2] & 0x38) << 10; P->tb = (uint32_t)(v->s.reg[4] & 7) << 13;
    int width = mdrt_vdp_width(v);
    P->tw = width == 320 ? (uint32_t)(v->s.reg[3] & 0x3C) << 10 : (uint32_t)(v->s.reg[3] & 0x3E) << 10;
    P->ww = width == 320 ? 64 : 32;
}

/* the map entry of plane's cell (cx, cy), the plane's size wrapped round as the VDP does */
static uint16_t entry_at(const mdrt_vdp *v, const struct planes *P, int plane, int cx, int cy)
{
    int w = plane == WIDE_FROM_WINDOW ? P->ww : P->pw, h = plane == WIDE_FROM_WINDOW ? 32 : P->ph;
    uint32_t base = plane == WIDE_FROM_A ? P->ta : plane == WIDE_FROM_B ? P->tb : P->tw;
    cx = (cx % w + w) % w;
    cy = (cy % h + h) % h;
    return vword(v, base + (uint32_t)(cy * w + cx) * 2);
}

/* the colour index plane's pixel (px, py) has (0: clear), its map entry's tile, flips and palette line */
static int plane_index(const mdrt_vdp *v, const struct planes *P, int plane, int px, int py)
{
    uint16_t e = entry_at(v, P, plane, px >> 3, py >> 3);
    int u = px & 7, r = py & 7;
    if (e & 0x800) u = 7 - u;
    if (e & 0x1000) r = 7 - r;
    uint8_t b = v->s.vram[((e & 0x7FF) * 32 + r * 4 + u / 2) & 0xFFFF];
    int c = u & 1 ? b & 15 : b >> 4;
    return c ? (e >> 13 & 3) * 16 + c : 0;
}

/* the character the map shows at a cell is cell (cx, cy) of kind's picture of team's, flipped as the map flips it (the game's
 * own picture at its place): the 4 ways a tile flips, 1 h, 2 v, are the map entry's bits 11 and 12 */
static int shows(const struct tile *const *chr, uint16_t e, int kind, int team, int cx, int cy)
{
    const struct tile *T = chr[e & 0x7FF];
    if (!T) return 0;
    int f = e >> 11 & 3;
    for (uint64_t key = T->key; T < tiles + ntiles && T->key == key; T++)
        if (T->kind == kind && T->team == team && T->cx == cx && T->cy == cy && T->flip == f) return 1;
    return 0;
}

/* kind's picture of team's is on plane with its first cell at (ox, oy): the map shows three quarters of its cells there, and of
 * the cells no other team's picture has, each where the picture has it -> the cells shown, else 0. A few tiles alike (a menu's)
 * are never enough */
static int placed(const mdrt_vdp *v, const struct planes *P, const struct tile *const *chr, int kind, int team, int plane, int ox, int oy)
{
    const struct shape *S = &shape[kind][team];
    int used = 0, own = 0;
    if (!S->used || !S->own) return 0;                   /* (a picture all of whose cells other teams' have: never told apart) */
    for (int cy = 0; cy < S->rows; cy++)
        for (int cx = 0; cx < S->cols; cx++) {
            int c = S->cell[cy * S->cols + cx];
            if (!c || !shows(chr, entry_at(v, P, plane, ox + cx, oy + cy), kind, team, cx, cy)) continue;
            used++;
            own += c == 3;
        }
    return used * 4 >= S->used * 3 && own * 4 >= S->own * 3 ? used : 0;
}

/* the pictures on the planes this frame: each cell of a map that shows a tile only one team's picture has proposes that picture
 * there, and placed() decides */
#define PLACES 64
static struct place { int kind, team, plane, ox, oy, n; } places[PLACES];
static int nplaces;

static int norm(int a, int m) { return (a % m + m) % m; }

static void find_places(const mdrt_vdp *v, const struct planes *P, const struct tile *const *chr)
{
    static struct { int kind, team, plane, ox, oy; } tried[1024];
    int ntried = 0;
    nplaces = 0;
    int window = (v->s.reg[17] & 0x9F) || (v->s.reg[18] & 0x9F);   /* (the window plane, when the screen has one) */
    for (int plane = WIDE_FROM_A; plane <= WIDE_FROM_WINDOW; plane++) {
        if (plane == WIDE_FROM_WINDOW && !window) continue;
        int w = plane == WIDE_FROM_WINDOW ? P->ww : P->pw, h = plane == WIDE_FROM_WINDOW ? 32 : P->ph;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                uint16_t e = entry_at(v, P, plane, x, y);
                const struct tile *T = chr[e & 0x7FF];
                if (!T) continue;
                int f = e >> 11 & 3;
                for (uint64_t key = T->key; T < tiles + ntiles && T->key == key; T++) {
                    if (T->flip != f) continue;
                    const struct shape *S = &shape[T->kind][T->team];
                    if (S->cell[T->cy * S->cols + T->cx] != 3) continue;   /* (a tile other teams' pictures have too proposes nothing) */
                    int ox = norm(x - T->cx, w), oy = norm(y - T->cy, h), k = 0;
                    while (k < ntried && !(tried[k].kind == T->kind && tried[k].team == T->team && tried[k].plane == plane && tried[k].ox == ox && tried[k].oy == oy)) k++;
                    if (k < ntried) continue;
                    if (ntried < (int)(sizeof tried / sizeof tried[0])) { tried[ntried].kind = T->kind; tried[ntried].team = T->team; tried[ntried].plane = plane; tried[ntried].ox = ox; tried[ntried].oy = oy; ntried++; }
                    int n = placed(v, P, chr, T->kind, T->team, plane, ox, oy);
                    if (n && nplaces < PLACES) places[nplaces++] = (struct place){ T->kind, T->team, plane, ox, oy, n };
                }
            }
    }
}

/* the picture placed whose cell the map entry e at plane cell (x, y) is -> its tile, else NULL */
static const struct tile *placed_tile(const struct tile *const *chr, uint16_t e, int plane, int x, int y, const struct planes *P)
{
    const struct tile *T = chr[e & 0x7FF];
    if (!T) return NULL;
    int f = e >> 11 & 3, w = plane == WIDE_FROM_WINDOW ? P->ww : P->pw, h = plane == WIDE_FROM_WINDOW ? 32 : P->ph;
    for (uint64_t key = T->key; T < tiles + ntiles && T->key == key; T++) {
        if (T->flip != f) continue;
        for (int i = 0; i < nplaces; i++)
            if (places[i].kind == T->kind && places[i].team == T->team && places[i].plane == plane &&
                places[i].ox == norm(x - T->cx, w) && places[i].oy == norm(y - T->cy, h)) return T;
    }
    return NULL;
}

/* a cell of a placed logo whose tile is all one colour (the buffalo's white, #339: never learnt, as plain white is everywhere,
 * so the game's own white showed there, a square of another white): the map's character there all that colour too -> its tile */
static const struct tile *solid_tile(const mdrt_vdp *v, const struct planes *P, uint16_t e, int plane, int x, int y)
{
    static struct tile one;
    const uint8_t *b = v->s.vram + 32 * (e & 0x7FF);
    for (int i = 1; i < 32; i++) if (b[i] != b[0]) return NULL;
    if ((b[0] >> 4) != (b[0] & 15) || !(b[0] & 15)) return NULL;
    int w = plane == WIDE_FROM_WINDOW ? P->ww : P->pw, h = plane == WIDE_FROM_WINDOW ? 32 : P->ph;
    for (int i = 0; i < nplaces; i++) {
        if (places[i].kind != KIND_LOGO || places[i].plane != plane) continue;
        const struct shape *S = &shape[KIND_LOGO][places[i].team];
        int cx = norm(x - places[i].ox, w), cy = norm(y - places[i].oy, h);
        if (cx >= S->cols || cy >= S->rows) continue;
        const struct rosters_full *F = rosters_full_colour(places[i].team, NULL);
        if (!F || !F->has_logo) continue;
        int same = 1;
        for (int j = 0; j < 64 && same; j++) same = (F->logo_px[(cy * 8 + j / 8) * ART_LOGO + cx * 8 + j % 8] & 15) == (b[0] & 15);
        if (!same) continue;
        one = (struct tile){ KIND_LOGO, 0, (uint8_t)cx, (uint8_t)cy, (uint16_t)places[i].team, 0 };
        return &one;
    }
    return NULL;
}

/* the logos (the setup screen's, the matchups', the scoreboard's): wherever a plane lays one out whole (placed), a pixel at a time */
static void logos_present(const mdrt_vdp *v, const mdrt_vdp *v0, const uint8_t *drawn, uint32_t *pic, int w, int h, int pitch)
{
    learn();
    if (!known_any) return;
    static const struct tile *chr[2048];
    int any = 0;
    for (int c = 0; c < 2048; c++) {                    /* (each character in video RAM: one of the pictures' tiles, or none) */
        chr[c] = find(key_of(v->s.vram + 32 * c));
        any |= chr[c] != NULL;
    }
    if (!any) return;
    struct planes P;
    planes_of(v, &P);
    find_places(v, &P, chr);
    if (!nplaces) return;
    for (int t = 0; t < ROSTERS_MAX; t++) bg[t].seen = 0;
    static uint8_t idx[WIDE_MAX_W];
    static uint32_t at[WIDE_MAX_W];
    int fade_team[4] = { -1, -1, -1, -1 }, fade_k[4][3];   /* (each palette line's logo fade this frame: logo_fade) */
    for (int y = 0; y < h; y++) {
        wide_line_at(v, y, idx, at);
        for (int x = 0; x < w; x++) {
            int p = WIDE_AT_PLANE(at[x]);
            if (!p || (drawn && drawn[y * 320 + x])) continue;
            int px = WIDE_AT_X(at[x]), py = WIDE_AT_Y(at[x]);
            uint16_t e = entry_at(v, &P, p, px >> 3, py >> 3);
            const struct tile *T = placed_tile(chr, e, p, px >> 3, py >> 3, &P);
            if (!T) T = solid_tile(v, &P, e, p, px >> 3, py >> 3);
            if (!T) continue;
            int u = px & 7, vv = py & 7;                     /* (the character's own pixel: the map's flips undone) */
            if (e & 0x800) u = 7 - u;
            if (e & 0x1000) vv = 7 - vv;
            const struct rosters_full *F = rosters_full_colour(T->team, NULL);
            int sx = T->flip & 1 ? 7 - u : u, sy = T->flip & 2 ? 7 - vv : vv;
            int at_px = (T->cy * 8 + sy) * ART_LOGO + T->cx * 8 + sx;
            uint32_t *o = &pic[y * pitch + x];
            int clear = (F->logo_px[at_px] & 15) == 0;      /* (the tile's own clear pixel: what is behind shows there) */
            if (!clear && ((F->logo_px[at_px] & 15) != (idx[x] & 15) || (idx[x] >> 4) != (e >> 13 & 3))) continue;
            uint32_t c = F->logo[at_px], a = c >> 24;
            typeof(bg[0]) *B = &bg[T->team];
            if (a == 0 || clear) {                           /* (clear: the background, as this frame shows it, its fade too) */
                B->now = B->best = *o; B->seen = 1;
                if (a == 0) continue;                        /* (an edge of the picture over a clear pixel: blended over it, below) */
            }
            int line = e >> 13 & 3, team = T->team;
            if (fade_team[line] != team) { fade_team[line] = team; logo_fade(v0, team, line, fade_k[line]); }
            /* (the picture faded as the game's own logo is, over the background as this frame shows it: never brighter than the
             * picture round it while it fades, never black when the game's isn't, #290) */
            *o = blend(dim(c, fade_k[line]), B->seen ? B->now : B->best ? B->best : *o);
        }
    }
}

/* ---- the centre ice ---------------------------------------------------------------------------------------------------------
 * Not looked for: known. The rink is plane B, and the game scrolls it by the camera, so a pixel of the screen is a place of the
 * rink by plane B's scroll alone (x - its horizontal scroll, y + its vertical scroll: the same in the 4:3 view, the wide one,
 * the instant replay and its 16:9 sides). The centre ice is at one place of the rink, so the picture is drawn wherever that
 * place is on the screen, however little of it: at the screen's edge, in the 16:9 sides, in the replay, through the fades, and
 * turned round in the reverse angle, whose rink the game lays out turned half a turn about the same middle.
 *
 * That plane B holds the rink this frame is not guessed either: the game copies the rink's map (Rinktilelist, or RevRinkTilelist
 * in a reverse angle) into plane B a row at a time as the camera moves (updatescroll), each row of the map at its own row of the
 * plane, so the rows of plane B the screen shows are compared with the rows of the map the scroll says they are. They are the
 * same on the rink and on no other screen (the pause screen and the penalty screen are another map, the menus others). Which
 * map they match also says whether the angle is the reverse one.
 *
 * (Before: the centre ice was looked for by its tiles in video RAM, three quarters of them in view, with last frame's place
 * kept while it went off the screen. It was not found when only the ring of the picture round the game's own crest was on the
 * screen, in the reverse angle (its tiles are turned), or in the replay's 16:9 sides: Abdul 2026-12-04.) */
#define ICE_CX 192                      /* the picture's middle in plane B's coordinates: its box is ice_rw x ice_rh round it, the */
#define ICE_CY 112                      /* game's own crest's 48 x 32 cells (168..215, 96..127) at the box's middle */
#define LINE_L 56                       /* the centre red line from the boards to the boards (off their yellow kickplate) */
#define LINE_R 327
#define MAP_ROW0 32                     /* the map's row at plane B's y 0 (updatescroll: row $1E - Vpos / 8 two rows above the screen) */
#define LINE_COL 112                    /* a column of the rink where the game's red line is its plain 8-pixel pattern */

static int hscroll_b(const mdrt_vdp *v, int line)
{
    uint32_t ht = (uint32_t)(v->s.reg[13] & 0x3F) << 10;
    int mode = v->s.reg[11] & 3, l = mode == 3 ? line : mode == 2 ? (line & ~7) : 0;
    uint32_t o = (ht + (uint32_t)l * 4 + 2) & 0xFFFF;
    int hs = (v->s.vram[o] << 8 | v->s.vram[(o + 1) & 0xFFFF]) & 0x3FF;
    return hs >= 512 ? hs - 1024 : hs;
}

/* plane B's rows on the screen are list's rows at this scroll (three of them: the top, the middle, the bottom) */
static int rink_rows(const mdrt_vdp *v, const struct planes *P, int vs, int h, uint32_t list, int rev)
{
    if (!list || list + 8 > rom_limit) return 0;
    uint32_t map = list + rd32(rom_ptr(list) + 4);
    if (map < list || map + 4 > rom_limit) return 0;
    int perrow = rd16(rom_ptr(map)), n = perrow < P->pw ? perrow : P->pw;
    if (perrow < 32 || perrow > 128) return 0;
    for (int k = 0; k < 3; k++) {
        int y = k == 0 ? 8 : k == 1 ? h / 2 : h - 9;
        int row = ((y + vs + 1024) >> 3) - 128 + MAP_ROW0;
        if (row < 0) return 0;
        uint32_t a = map + 4 + (uint32_t)row * (uint32_t)perrow * 2;
        if ((a < ROM_SIZE && a + (uint32_t)perrow * 2 > ROM_SIZE) || a + (uint32_t)perrow * 2 > rom_limit) return 0;
        const uint8_t *r = rom_ptr(a);
        for (int c = 0; c < n; c++) {
            uint16_t got = entry_at(v, P, WIDE_FROM_B, c, row), want = rd16(r + c * 2);
            if (got != want && !ice_full_cell(want, got, c, row, rev) && !pcs_bench_cell(want, got, row))
                return 0;                                /* (a whole-circle crest's cells, the PC benches' cells: still the rink) */
        }
    }
    return 1;
}

/* this frame's centre ice: the VDP its rink is drawn from, the roster set's pictures, the scroll, the angle */
struct ice {
    const mdrt_vdp *v;
    struct planes P;
    const struct rosters_full *F;
    int vs, rev, text, lined, lp, bd;
    uint32_t ice_u;                     /* the ice's colour without the game's fade (white ice too) */
    uint8_t isice[64];                  /* the colour indices that are the bare ice */
    int y0, y1;                         /* the screen's lines the picture or the line can be on */
    const uint32_t *pic;                /* the picture (NULL: only the red line): rw x rh round the middle */
    int rw, rh, ring, whole;            /* (ring: it has the faceoff circle, the Realistic centre ice; whole: the game draws the
                                         * whole circle, the set's art/ice/full, all of it ours) */
};

/* -> 1 with I set when the rink is on the screen this frame and the home team has a picture for it */
static int ice_now(const mdrt_vdp *v, int want, int h, struct ice *I)
{
    if (!(want & (2 | 8 | 16)) || !(v->s.reg[1] & 0x40) || (v->s.reg[11] & 4)) return 0;
    int home = (int)team_struct(0)->tmteam;             /* (the home team's: #291) */
    if (home < 0 || home >= ROSTERS_MAX) return 0;
    const struct rosters_full *F = rosters_full_colour(home, NULL);
    if (!F) return 0;
    /* the picture: the Realistic centre ice (2: the extension's row), else the game's own crest in full colour (16: the Colours
     * row, Abdul 2026-12-21): the set's whole circle (art/ice/rgba) when the game's crest is the whole circle, else its upright or
     * turned crest (art/logos/crest, art/logos/turned), the game's own size and place */
    I->pic = NULL; I->rw = I->rh = I->ring = I->whole = 0;
    if ((want & 2) && F->has_ice && F->ice_rw) { I->pic = F->ice; I->rw = F->ice_rw; I->rh = F->ice_rh; I->ring = 1; }
    else if ((want & 16) && F->ice_whole && F->has_ice && F->ice_rw) { I->pic = F->ice; I->rw = F->ice_rw; I->rh = F->ice_rh; I->ring = I->whole = 1; }
    else if ((want & 16) && F->has_crest) { I->pic = F->crest; I->rw = F->ice_w; I->rh = F->ice_h; }
    if (!I->pic && !((want & 8) && F->line_w)) return 0;
    I->v = v; I->F = F;
    planes_of(v, &I->P);
    int vs = v->s.vsram[1] & 0x7FF;
    if (vs >= 1024) vs -= 2048;
    I->vs = vs;
    int flag = frame_reverse();                 /* (the angle the game says: its map tried first) */
    if (rink_rows(v, &I->P, vs, h, flag ? ART(RevRinkTilelist) : ART(Rinktilelist), flag)) I->rev = flag;
    else if (rink_rows(v, &I->P, vs, h, flag ? ART(Rinktilelist) : ART(RevRinkTilelist), !flag)) I->rev = !flag;
    else return 0;
    I->text = I->ring && ((want & 4) || I->whole) && F->has_text;   /* (the whole circle has the arena's name in it) */
    I->lined = (want & 8) && F->line_w;
    I->lp = I->lined ? line_period(F) : 0;               /* (the line's period: its pattern past the picture's ends) */
    I->bd = v->s.reg[7] & 0x3F;                          /* (the bare ice is the backdrop) */
    I->ice_u = pclayers_unfaded(v, I->bd);
    for (int i = 0; i < 64; i++) I->isice[i] = i == I->bd || pclayers_unfaded(v, i) == I->ice_u;
    int rh = I->pic ? I->rh : ROSTERS_LINE_H;
    I->y0 = ICE_CY - rh / 2 - 1 - vs;
    I->y1 = ICE_CY + rh / 2 + 1 - vs;
    if (I->y0 < 0) I->y0 = 0;
    if (I->y1 > h) I->y1 = h;
    return I->y0 < I->y1 && (I->pic || I->lined);
}

/* the pixel of the rink at plane B's (rx, ry), which shows colour index ci of the rink (its plane's or the backdrop's, nothing in
 * front) -> 1 with the picture's colour for it in *out, 0 when the game's own pixel stays.
 * The picture is as big as the roster set made it (the faceoff circle and round it), over the game's own centre ice and the bare
 * ice: under the players and under the lines painted over it (any other colour index: told by its index, which a fade leaves
 * alone, #290). It has the faceoff circle's ring in the season's colour: the game's own ring is painted over with it. With the
 * arena text, its lettering over it; with the Realistic red line, the season's line over all of it, from the boards to the
 * boards, in place of the game's */
static int ice_pixel(const struct ice *I, int want, int rx, int ry, int ci, uint32_t *out)
{
    const struct rosters_full *F = I->F;
    int ax = rx, ay = ry;                                /* (the plane's own place: the reverse angle's rink is turned, the plane is not) */
    if (I->rev) rx = 2 * ICE_CX - 1 - rx, ry = 2 * ICE_CY - 1 - ry;
    int dx = rx - (ICE_CX - I->rw / 2), dy = ry - (ICE_CY - I->rh / 2);
    int inside = I->pic && dx >= 0 && dx < I->rw && dy >= 0 && dy < I->rh;
    int lrow = I->lined && ry >= ICE_CY - ROSTERS_LINE_H / 2 && ry < ICE_CY + ROSTERS_LINE_H / 2 && rx >= LINE_L && rx <= LINE_R;
    int ox = I->rw / 2 - F->ice_w / 2, oy = I->rh / 2 - F->ice_h / 2;   /* (the game's own centre ice in the picture) */
    int own = inside && (I->whole || (dx >= ox && dx < ox + F->ice_w && dy >= oy && dy < oy + F->ice_h));   /* (all ours) */
    int ice = I->isice[ci & 63];
    if (inside && I->ring && !I->lined && (own || ice)) {   /* (the Realistic centre ice only: the game's upright crest covers its line) */           /* (the game's red line on, through the picture: the game's own centre
                                                         * ice covers it, so the rink's line from beside the circle, its
                                                         * 8-pixel pattern, Abdul: 'the centre of the centre ice looks broken') */
        int lc = plane_index(I->v, &I->P, WIDE_FROM_B, LINE_COL + (ax & 7), ay);
        if (lc && reddish(pclayers_unfaded(I->v, lc))) { *out = pclayers_faded(pclayers_unfaded(I->v, lc)); return 1; }
    }
    if (!inside && !lrow) return 0;
    float ex = (dx + 0.5f - I->rw / 2.0f) / 42, ey = (dy + 0.5f - I->rh / 2.0f) / 34, e = ex * ex + ey * ey;
    int ring = I->ring && inside && e > 0.80f && e < 1.13f && !ice;   /* (the game's faceoff circle: ours over it) */
    if (!own && !ring && !lrow && !ice) return 0;        /* (a line: over the picture) */
    uint32_t c = inside ? I->pic[dy * I->rw + dx] : 0, t = inside && I->text ? F->text[dy * I->rw + dx] : 0;
    if (!(c >> 24) && !(t >> 24) && !own && !ring && !lrow) return 0;   /* (the picture's clear: the ice as it is) */
    uint32_t o = over(c, I->ice_u, I->ring && !I->whole ? FADE : 256);   /* (the game's own crest or whole circle in full colour: as solid as the game's) */
    if (t >> 24) o = over(t, o, 256);                    /* (the lettering solid, not faded: Abdul 2026-11-29) */
    if (lrow) {
        int lx = rx - ICE_CX + F->line_w / 2, lp = I->lp;
        if (lx < 0) lx = lp < F->line_w ? (lx % lp + lp) % lp : 0;
        else if (lx >= F->line_w) lx = lp < F->line_w ? F->line_w - lp + (lx - (F->line_w - lp)) % lp : F->line_w - 1;
        o = over(F->line[(ry - (ICE_CY - ROSTERS_LINE_H / 2)) * F->line_w + lx], o, 256);   /* (the line as the game's: not faded) */
    }
    *out = pclayers_faded(o);
    return 1;
}

/* the VDP the rink is drawn from: without the cartridge's sprites an extension's pictures replaced (pclayers_vdp) */
static const mdrt_vdp *rink_vdp(const mdrt_vdp *v)
{
    const mdrt_vdp *shown = pclayers_vdp();
    return shown ? shown : v;
}

void logocolor_present(const mdrt_vdp *v, uint32_t *pic, int w, int h, int pitch)
{
    int want = __atomic_load_n(&on, __ATOMIC_RELAXED);
    if (!want || !(v->s.reg[1] & 0x40)) return;
    const uint8_t *drawn = pclayers_sprites();           /* (the pixels an extension's men drew: theirs, never the picture's) */
    const mdrt_vdp *v0 = v;                              /* (its colours as shown: the copy pclayers gives has them without a fade) */
    v = rink_vdp(v);
    if (w > 320) w = 320;
    if (h > 240) h = 240;
    if (want & (1 | 32)) logos_present(v, v0, drawn, pic, w, h, pitch);
    struct ice I;
    if (!ice_now(v, want, h, &I)) return;
    static uint8_t idx[WIDE_MAX_W];
    static uint32_t at[WIDE_MAX_W];
    for (int y = I.y0; y < I.y1; y++) {
        wide_line_at(v, y, idx, at);
        int hs = hscroll_b(v, y);
        for (int x = 0; x < w; x++) {
            if (drawn && drawn[y * 320 + x]) continue;   /* (the PC's skaters, referee, bench: in front of the ice) */
            int p = WIDE_AT_PLANE(at[x]), ci;
            if (p == WIDE_FROM_B) ci = idx[x] & 0x3F;
            else if (!p && !idx[x]) ci = I.bd;           /* (the backdrop, the bare ice: colour index 0, never a sprite's) */
            else continue;                               /* (a sprite, plane A's overlays: in front of the ice) */
            ice_pixel(&I, want, x - hs, y + I.vs, ci, &pic[y * pitch + x]);
        }
    }
}

/* the instant replay's 16:9 sides (wide_frame: out is M + w + M wide, the screen's picture in its middle), drawn from the VDP past
 * the screen's edges: the centre ice and its line there as in the middle */
void logocolor_sides(const mdrt_vdp *v, uint32_t *out, int opitch, int M, int w, int h)
{
    int want = __atomic_load_n(&on, __ATOMIC_RELAXED);
    if (!want || M <= 0 || w + 2 * M > WIDE_MAX_W) return;
    v = pclayers_vdp() ? pclayers_vdp() : v;             /* (as wide_frame draws them: without the cartridge's sprites the PC's replace) */
    struct ice I;
    if (h > 240) h = 240;
    if (!ice_now(v, want, h, &I)) return;
    static uint8_t spr[WIDE_MAX_W], pb[WIDE_MAX_W];
    for (int y = I.y0; y < I.y1; y++) {
        wide_line(v, y, M, WIDE_S, spr);
        wide_line(v, y, M, WIDE_B, pb);
        int hs = hscroll_b(v, y);
        for (int i = 0; i < w + 2 * M; i++) {
            if (i == M) i = w + M;                       /* (the middle is logocolor_present's) */
            if (spr[i]) continue;                        /* (a sprite: in front of the ice) */
            ice_pixel(&I, want, i - M - hs, y + I.vs, pb[i] ? pb[i] & 0x3F : I.bd, &out[(long)y * opitch + i]);
        }
    }
}
