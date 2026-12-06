/* The picture's depth order, checked (layerorder.h). */
#include "layerorder.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mdrt/vdp.h"
#include "wide.h"
#include "vdpstack.h"
#include <time.h>

#define LW 320
#define LH 240
static int on = -1, fw, fh, live;
static uint8_t base[LW * LH];               /* the cartridge's depth at each pixel */
static uint8_t owner[LW * LH];              /* the depth of the layer of ours that drew it last (0: none) */
static uint8_t who[LW * LH];                /* and which layer that was (index into names) */
static uint32_t before[LW * LH];
static uint8_t freed[LW * LH];             /* (layerorder_uncover: the layer drawing now may change it, its depth given) */
static const char *cur;
static int cur_depth, cur_flags;
#define NAMES 32
static const char *names[NAMES];
static int nnames;
#define FAULTS 32
static struct { const char *layer, *what; int rule; long n; int x0, y0, x1, y1; } faults[FAULTS];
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
/* each depth's place, front to back: a low box between the ice and the men */
static const uint8_t rank_of[] = { [0] = 0, [LO_ICE] = 2, [LO_LOWBOX] = 3, [LO_MEN] = 4, [LO_BOARDS] = 6, [LO_OVER] = 8 };
static const char *depth_name[] = { [0] = "the backdrop", [2] = "the ice", [3] = "a low box", [4] = "a man", [6] = "the near boards", [8] = "a box" };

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

static void fault(const char *layer, int rule, const char *what, int x, int y)
{
    for (int i = 0; i < nfaults; i++)
        if (faults[i].layer == layer && faults[i].rule == rule && !strcmp(faults[i].what, what)) {
            faults[i].n++;
            if (x < faults[i].x0) faults[i].x0 = x;
            if (x > faults[i].x1) faults[i].x1 = x;
            if (y < faults[i].y0) faults[i].y0 = y;
            if (y > faults[i].y1) faults[i].y1 = y;
            return;
        }
    if (nfaults < FAULTS) { faults[nfaults].layer = layer; faults[nfaults].rule = rule; faults[nfaults].what = what; faults[nfaults].n = 1;
                            faults[nfaults].x0 = faults[nfaults].x1 = x; faults[nfaults].y0 = faults[nfaults].y1 = y; nfaults++; }
}


void layerorder_frame(const mdrt_vdp *v, int w, int h)
{
    live = 0;
    nfaults = 0;
    if (!layerorder_on() || !v || w > LW || h > LH) return;
    live = 1;
    fw = w; fh = h;
    static uint8_t idx[LW * LH], what[LW * LH];
    vdpstack_use(v);                                    /* (each pixel's layer, by the VDP's rules: vdpstack.h) */
    vdpstack_draw(NULL, idx, what, NULL, 0, h);
    int vw = mdrt_vdp_width(v), vh = mdrt_vdp_height(v);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int i = y * LW + x;
            base[i] = x < vw && y < vh ? rank_of[layerorder_depth_of(what[i])] : rank_of[LO_ICE];
            owner[i] = 0;
        }
}

void layerorder_begin(const char *name, int depth, const uint32_t *buf, int pitch)
{
    layerorder_time_begin(name);
    if (!live || !buf) return;
    cur = name;
    cur_depth = rank_of[depth & 15];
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
            int fr = freed[i];                             /* (what it uncovered: layerorder_uncover, no fault) */
            freed[i] = 0;
            if (buf[(long)y * pitch + x] == before[i]) continue;
            if (fr) {
                if (!own || own[i]) { owner[i] = (uint8_t)cur_depth; who[i] = (uint8_t)me; }
                continue;
            }
            if (own && !own[i] && cur_depth == rank_of[LO_MEN]) {   /* (the rink a men layer uncovered where it hid a cartridge man: the ice now) */
                base[i] = rank_of[LO_ICE];
                owner[i] = 0;
                continue;
            }
            if (owner[i] > cur_depth) fault(cur, 1, names[who[i]], x, y);
            else if (!owner[i] && base[i] > cur_depth && !(cur_flags & LO_RECOLOUR)) fault(cur, 2, depth_name[base[i]], x, y);
            if (owner[i] <= cur_depth || !owner[i]) { owner[i] = (uint8_t)cur_depth; who[i] = (uint8_t)me; }
        }
    cur = NULL;
}

void layerorder_uncover(int x, int y, int depth)
{
    if (!live || x < 0 || y < 0 || x >= fw || y >= fh) return;
    base[y * LW + x] = rank_of[depth & 15];
    if (cur) freed[y * LW + x] = 1;
}

int layerorder_depth_of(int what)
{
    switch (what & 7) {
    case VS_B: return (what & VS_HI) ? LO_BOARDS : LO_ICE;
    case VS_A: case VS_WIN: return (what & VS_HI) ? LO_OVER : LO_LOWBOX;
    case VS_S: return LO_MEN;
    default: return LO_ICE;
    }
}

void layerorder_report(const char *path)
{
    if (!live || !path) return;
    if (!nfaults) { fprintf(stderr, "TEST layers %s: ok\n", path); return; }
    fprintf(stderr, "TEST layers %s:", path);
    for (int i = 0; i < nfaults; i++)
        fprintf(stderr, "%s %s %s %s %ld @%d,%d-%d,%d", i ? ";" : "", faults[i].layer, faults[i].rule == 1 ? "under" : "over-cartridge", faults[i].what, faults[i].n,
                faults[i].x0, faults[i].y0, faults[i].x1, faults[i].y1);
    fprintf(stderr, "\n");
}
