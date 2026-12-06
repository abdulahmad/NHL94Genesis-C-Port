/* The picture's depth order, checked (layerorder.h). */
#include "layerorder.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mdrt/vdp.h"
#include "wide.h"
#include <time.h>

#define LW 320
#define LH 240
static int on = -1, fw, fh, live;
static uint8_t base[LW * LH];               /* the cartridge's depth at each pixel */
static uint8_t owner[LW * LH];              /* the depth of the layer of ours that drew it last (0: none) */
static uint8_t who[LW * LH];                /* and which layer that was (index into names) */
static uint32_t before[LW * LH];
static const char *cur;
static int cur_depth, cur_flags;
#define NAMES 32
static const char *names[NAMES];
static int nnames;
#define FAULTS 32
static struct { const char *layer, *what; int rule; long n; } faults[FAULTS];
static int nfaults;
/* (a test's: each layer's time, NHL94_TEST_LAYERTIME: printed at exit, layerorder_times) */
static int timing = -1;
static double spent[NAMES];
static long calls[NAMES];
static double now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e6 + t.tv_nsec / 1e3; }
static void times_out(void)
{
    for (int i = 0; i < NAMES; i++) if (calls[i]) fprintf(stderr, "TEST layertime %-20s %8.1f us a frame (%ld frames)\n", names[i], spent[i] / calls[i], calls[i]);
}
static int timing_on(void)
{
    if (timing < 0) { timing = getenv("NHL94_TEST_LAYERTIME") != NULL; if (timing) atexit(times_out); }
    return timing;
}
static const char *tname[4];
static double ts[4];
static int tdepth;
static const char *depth_name[] = { "the backdrop", "the ice", "a man", "the near boards", "a box" };

int layerorder_on(void)
{
    if (on < 0) on = getenv("NHL94_TEST_LAYERS") != NULL;
    return on;
}

static int name_of(const char *n);
void layerorder_time_begin(const char *name) { if (timing_on() && tdepth < 4) { tname[tdepth] = name; ts[tdepth++] = now_us(); } }
void layerorder_time_end(void) { if (timing_on() && tdepth > 0) { tdepth--; int i = name_of(tname[tdepth]); spent[i] += now_us() - ts[tdepth]; calls[i]++; } }
static int name_of(const char *n)
{
    for (int i = 0; i < nnames; i++) if (names[i] == n || !strcmp(names[i], n)) return i;
    if (nnames < NAMES) names[nnames] = n;
    return nnames < NAMES ? nnames++ : NAMES - 1;
}

static void fault(const char *layer, int rule, const char *what)
{
    for (int i = 0; i < nfaults; i++)
        if (faults[i].layer == layer && faults[i].rule == rule && !strcmp(faults[i].what, what)) { faults[i].n++; return; }
    if (nfaults < FAULTS) { faults[nfaults].layer = layer; faults[nfaults].rule = rule; faults[nfaults].what = what; faults[nfaults].n = 1; nfaults++; }
}

static uint16_t vword(const mdrt_vdp *v, uint32_t a) { return (uint16_t)(v->s.vram[a & 0xFFFF] << 8 | v->s.vram[(a + 1) & 0xFFFF]); }

void layerorder_frame(const mdrt_vdp *v, int w, int h)
{
    live = 0;
    nfaults = 0;
    if (!layerorder_on() || !v || w > LW || h > LH) return;
    live = 1;
    fw = w; fh = h;
    static const int cells[4] = { 32, 64, 32, 128 };
    int pw = cells[v->s.reg[16] & 3], ph = cells[(v->s.reg[16] >> 4) & 3];
    uint32_t tb = (uint32_t)(v->s.reg[4] & 7) << 13;
    static uint8_t idx[WIDE_MAX_W];
    static uint32_t at[WIDE_MAX_W];
    for (int y = 0; y < h; y++) {
        wide_line_at(v, y, idx, at);
        for (int x = 0; x < w; x++) {
            int p = WIDE_AT_PLANE(at[x]), d;
            if (p == WIDE_FROM_B) {
                int cx = (WIDE_AT_X(at[x]) >> 3) % pw, cy = (WIDE_AT_Y(at[x]) >> 3) % ph;
                d = (vword(v, tb + (uint32_t)(cy * pw + cx) * 2) & 0x8000) ? LO_BOARDS : LO_ICE;
            } else if (p) d = LO_OVER;
            else d = (idx[x] & 15) ? LO_MEN : LO_ICE;
            base[y * LW + x] = (uint8_t)d;
            owner[y * LW + x] = 0;
        }
    }
}

void layerorder_begin(const char *name, int depth, const uint32_t *buf, int pitch)
{
    layerorder_time_begin(name);
    if (!live || !buf) return;
    cur = name;
    cur_depth = depth & 15;
    cur_flags = depth & ~15;
    for (int y = 0; y < fh; y++) memcpy(before + y * LW, buf + (long)y * pitch, (size_t)fw * 4);
}

void layerorder_end(const uint32_t *buf, int pitch, const uint8_t *own)
{
    layerorder_time_end();
    if (!live || !buf || !cur) return;
    int me = name_of(cur);
    for (int y = 0; y < fh; y++)
        for (int x = 0; x < fw; x++) {
            int i = y * LW + x;
            if (buf[(long)y * pitch + x] == before[i]) continue;
            if (own && !own[i] && cur_depth == LO_MEN) {     /* (the rink a men layer uncovered where it hid a cartridge man: the ice now) */
                base[i] = LO_ICE;
                owner[i] = 0;
                continue;
            }
            if (owner[i] > cur_depth) fault(cur, 1, names[who[i]]);
            else if (!owner[i] && base[i] > cur_depth && !(cur_flags & LO_RECOLOUR)) fault(cur, 2, depth_name[base[i]]);
            if (owner[i] <= cur_depth || !owner[i]) { owner[i] = (uint8_t)cur_depth; who[i] = (uint8_t)me; }
        }
    cur = NULL;
}

void layerorder_report(const char *path)
{
    if (!live || !path) return;
    if (!nfaults) { fprintf(stderr, "TEST layers %s: ok\n", path); return; }
    fprintf(stderr, "TEST layers %s:", path);
    for (int i = 0; i < nfaults; i++)
        fprintf(stderr, "%s %s %s %s %ld", i ? ";" : "", faults[i].layer, faults[i].rule == 1 ? "under" : "over-cartridge", faults[i].what, faults[i].n);
    fprintf(stderr, "\n");
}
