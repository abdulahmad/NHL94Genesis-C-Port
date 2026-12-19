/* RULE_SCORE92: NHL 92's score box, as the NHL 94 Genesis ROM's scorebox92 mod has it. The cartridge's squared frame stays (8 x 5
 * at x $17, y $17); inside it the two teams' logos take the place of their names, the visitors' at columns $18-$19, the home
 * team's at $1C-$1D, rows $18-$19, each team's score under its logo on row $1A.
 *
 * Each logo is 4 tiles (16 x 16) in the cartridge's colours: the team's full-colour logo made 16 x 16 (mods/scorebox92/host/scorebox92.c
 * score92_logo), then each 8 x 8 tile takes the palette line that draws it best: the team's own (line 2 for the home team's home
 * colours, line 3 for the visitors' away colours; greys never take the skin colours 6, 7 and 14), the crowd's line 1 or the
 * rink's line 0 (not its glimmer colour 2, which white ice changes). Each pixel the nearest colour of that line (CIE Lab distance,
 * 2026-12-14: was "redmean"), the tile's line the one with the least summed distance: the ROM's scoreBox92.js snapTiles. The
 * logo snapped is first made firm (score92_box: scoreBox92.js boxLogo), so a thin line keeps its colour, not grey. No palette changes, nothing per frame.
 *
 * setupice: the two logos' 8 tiles go into the native port's second tile bank (native/xbank.h), not VRAM. In VRAM, after the team
 * blocks, they pushed ExtraChars (the screen's free tiles from there: referees, the face off's close-up, the replay) 8 tiles on,
 * and the close-up's 179 tiles then ran past $5FF into plane B's map at $600: a garbled tile beside a player's leg. (The ROM moved
 * them to $6D8 for the same reason, NHL94Genesis #376; here a whole-circle crest and the PC benches' men can take every free tile.)
 * printscores1: after the score box's frame, sb92_draw writes the logos' map cells (through xbank_word) and the scores. */
#include <math.h>
#include <string.h>
#include "game.h"
#include "hal.h"
#include "rom.h"
#include "rules.h"
#include "rosters.h"
#include "symbols_gen.h"

static const int level[8] = { 0, 52, 87, 116, 144, 172, 206, 255 };
static void rgb_of(uint16_t w, int o[3]) { o[0] = level[w >> 1 & 7]; o[1] = level[w >> 5 & 7]; o[2] = level[w >> 9 & 7]; }
/* (no maths library in the game-side builds: sRGB to linear light as a table, the cube root by Newton's method) */
static const double lin_tab[256] = {
    0, 0.00030352698354883752, 0.00060705396709767503, 0.00091058095064651249, 0.0012141079341953501, 0.0015176349177441874,
    0.001821161901293025, 0.0021246888848418626, 0.0024282158683907001, 0.0027317428519395373, 0.0030352698354883748, 0.0033465357638991608,
    0.0036765073240474359, 0.0040247170184963066, 0.0043914420374102934, 0.0047769534806937292, 0.005181516702338386, 0.0056053916242027229,
    0.0060488330228570539, 0.0065120907925944752, 0.0069954101872653869, 0.0074990320432261753, 0.0080231929853849943, 0.0085681256180693069,
    0.0091340587022207872, 0.0097212173202378491, 0.010329823029626936, 0.010960094006488246, 0.011612245179743885, 0.012286488356915872,
    0.012983032342173012, 0.013702083047289686, 0.014443843596092545, 0.015208514422912709, 0.015996293365509631, 0.016807375752887384,
    0.017641954488384078, 0.018500220128379697, 0.019382360956935723, 0.020288563056652401, 0.021219010376003555, 0.022173884793387381,
    0.02315336617811041, 0.024157632448504756, 0.02518685962736163, 0.026241221894849898, 0.027320891639074894, 0.028426039504420793,
    0.0295568344378088, 0.030713443732993635, 0.031896033073011532, 0.033104766570885055, 0.03433980680868217, 0.035601314875020343,
    0.036889450401100039, 0.038204371595346502, 0.039546235276732837, 0.040915196906853191, 0.042311410620809675, 0.043735029256973465,
    0.045186204385675541, 0.046665086336880095, 0.048171824226889419, 0.049706565984127232, 0.051269458374043238, 0.052860647023180246,
    0.054480276442442369, 0.056128490049600091, 0.057805430191067229, 0.059511238162981199, 0.061246054231617608, 0.063010017653167674,
    0.064803266692905773, 0.066625938643772892, 0.068478169844400166, 0.070360095696595876, 0.072271850682317479, 0.074213568380149628,
    0.076185381481307851, 0.078187421805186327, 0.080219820314468324, 0.082282707129814794, 0.084376211544148816, 0.086500462036549763,
    0.088655586285772942, 0.090841711183407683, 0.093058962846687451, 0.095307466630964705, 0.097587347141862457, 0.099898728247113891,
    0.10224173308810132, 0.10461648409110419, 0.10702310297826761, 0.10946171077829933, 0.1119324278369056, 0.11443537382697373,
    0.11697066775851084, 0.11953842798834562, 0.12213877222960187, 0.12477181756095049, 0.12743768043564743, 0.13013647669036429,
    0.13286832155381798, 0.13563332965520566, 0.13843161503245183, 0.14126329114027164, 0.14412847085805777, 0.14702726649759498,
    0.14995978981060856, 0.15292615199615017, 0.1559264637078274, 0.15896083506088041, 0.16202937563911099, 0.16513219450166761,
    0.16826940018969075, 0.17144110073282259, 0.17464740365558504, 0.17788841598362912, 0.18116424424986022, 0.184474994500441,
    0.18782077230067787, 0.19120168274079138, 0.1946178304415758, 0.19806931955994886, 0.20155625379439707, 0.20507873639031693,
    0.20863687014525575, 0.21223075741405523, 0.21586050011389926, 0.21952619972926921, 0.2232279573168085, 0.22696587351009836,
    0.23074004852434915, 0.23455058216100522, 0.238397573812271, 0.24228112246555486, 0.24620132670783548, 0.25015828472995344,
    0.25415209433082675, 0.25818285292159582, 0.26225065752969623, 0.26635560480286247, 0.27049779101306581, 0.27467731206038465,
    0.2788942634768104, 0.28314874042999211, 0.28744083772691748, 0.29177064981753587, 0.29613827079832111, 0.3005437944157765,
    0.30498731406988627, 0.30946892281750854, 0.31398871337571754, 0.31854677812509186, 0.32314320911295075, 0.32777809805654218,
    0.33245153634617935, 0.33716361504833037, 0.34191442490866092, 0.3467040563550296, 0.35153259950043936, 0.35640014414594351,
    0.3613067797835095, 0.36625259559883949, 0.37123768047414912, 0.3762621229909065, 0.38132601143253014, 0.38642943378704903,
    0.39157247774972326, 0.39675523072562685, 0.40197777983219579, 0.4072402119017367, 0.41254261348390375, 0.41788507084813747,
    0.42326766998607168, 0.42869049661390662, 0.43415363617474895, 0.43965717384091879, 0.44520119451622786, 0.45078578283822346,
    0.45641102318040466, 0.46207699965440707, 0.46778379611215898, 0.47353149614800955, 0.4793201831008268, 0.48514994005607037,
    0.49102084984783562, 0.49693299506087041, 0.50288645803256871, 0.50888132085493376, 0.51491766537652139, 0.5209955732043543,
    0.52711512570581309, 0.53327640401050524, 0.53947948901210718, 0.5457244613701866, 0.55201140151200012, 0.55834038963426791,
    0.56471150570492923, 0.57112482946487308, 0.57758044042965062, 0.5840784178911641, 0.59061884091933692, 0.59720178836376336,
    0.60382733885533779, 0.61049557080786476, 0.61720656241965111, 0.62396039167507611, 0.63075713634614683, 0.63759687399403264,
    0.64447968197058214, 0.65140563741982416, 0.65837481727944847, 0.66538729828227205, 0.67244315695768753, 0.67954246963309384,
    0.6866853124353135, 0.69387176129198991, 0.70110189193297312, 0.70837577989168676, 0.71569350050648073, 0.72305512892196933,
    0.73046074009035367, 0.73791040877273084, 0.74540420954038744, 0.75294221677607787, 0.76052450467529242, 0.76815114724750699,
    0.7758222183174236, 0.78353779152619352, 0.79129794033263023, 0.79910273801440901, 0.8069522576692516, 0.81484657221610124,
    0.82278575439628354, 0.83076987677465464, 0.83879901174074001, 0.84687323150985805, 0.85499260812423383, 0.86315721345410235,
    0.87136711919879717, 0.87962239688783173, 0.88792311788196632, 0.89626935337426639, 0.90466117439114957, 0.9130986517934192,
    0.92158185627729461, 0.93011085837542373, 0.938685728457888, 0.94730653673319987, 0.95597335324928612, 0.96468624789446511,
    0.97344529039841254, 0.98225055033311715, 0.99110209711382979, 1
};
static double lin(int c) { return lin_tab[c & 255]; }
static double labf(double t)
{
    if (t <= 0.008856) return 7.787 * t + 16.0 / 116;
    double x = 1;
    for (int i = 0; i < 40; i++) x = (2 * x + t / (x * x)) / 3;
    return x;
}
static void lab_of(const int p[3], double o[3])   /* (CIE Lab, scoreBox92.js labOf) */
{
    double R = lin(p[0]), G = lin(p[1]), B = lin(p[2]);
    double X = (0.4124 * R + 0.3576 * G + 0.1805 * B) / 0.9505, Y = 0.2126 * R + 0.7152 * G + 0.0722 * B, Z = (0.0193 * R + 0.1192 * G + 0.9505 * B) / 1.089;
    o[0] = 116 * labf(Y) - 16; o[1] = 500 * (labf(X) - labf(Y)); o[2] = 200 * (labf(Y) - labf(Z));
}

/* the logo (16 x 16 RGB) as 4 tiles (128 bytes) and their 4 map attribute words: team colours team[16] in line team_line */
static void snap(const uint8_t *rgb, const uint16_t team[16], const uint16_t *rink, const uint16_t *crowd, int team_line,
                 uint8_t tiles[128], uint16_t attrs[4], uint8_t shown[16 * 16 * 3])
{
    static const uint8_t use_team[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14 };
    static const uint8_t use_crowd[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    static const uint8_t use_rink[] = { 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    const struct { int line; const uint16_t *pal; const uint8_t *use; int n, team; } L[3] = {
        { team_line, team, use_team, sizeof use_team, 1 }, { 1, crowd, use_crowd, sizeof use_crowd, 0 }, { 0, rink, use_rink, sizeof use_rink, 0 },
    };
    memset(tiles, 0, 128);
    for (int t = 0; t < 4; t++) {
        int tx = (t & 1) * 8, ty = (t >> 1) * 8, best = -1;
        double best_err = 0;
        uint8_t best_idx[64], best_rgb[64 * 3];
        for (int l = 0; l < 3; l++) {
            double err = 0;
            uint8_t idx[64], got[64 * 3];
            for (int i = 0; i < 64; i++) {
                const uint8_t *q = rgb + ((ty + (i >> 3)) * 16 + tx + (i & 7)) * 3;
                int p[3] = { q[0], q[1], q[2] };
                int hi = p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : (p[1] > p[2] ? p[1] : p[2]);
                int lo = p[0] < p[1] ? (p[0] < p[2] ? p[0] : p[2]) : (p[1] < p[2] ? p[1] : p[2]);
                int grey = hi - lo < 40, k = -1, c[3], kc[3] = { 0, 0, 0 };
                double d = 1e300, pl[3], cl[3];
                lab_of(p, pl);
                for (int u = 0; u < L[l].n; u++) {
                    int v = L[l].use[u];
                    if (L[l].team && grey && (v == 6 || v == 7 || v == 14)) continue;
                    rgb_of(L[l].pal[v], c);
                    lab_of(c, cl);
                    /* (the box is black: a dark colour of the logo, Seattle's navy, does not become black and vanish) */
                    double e = sqrt((pl[0] - cl[0]) * (pl[0] - cl[0]) + (pl[1] - cl[1]) * (pl[1] - cl[1]) + (pl[2] - cl[2]) * (pl[2] - cl[2]))
                             + (pl[0] > 6 && cl[0] < 4 ? 12 : 0);
                    if (e < d) { d = e; k = v; kc[0] = c[0]; kc[1] = c[1]; kc[2] = c[2]; }
                }
                idx[i] = (uint8_t)k;
                got[i * 3] = (uint8_t)kc[0]; got[i * 3 + 1] = (uint8_t)kc[1]; got[i * 3 + 2] = (uint8_t)kc[2];
                err += d;
            }
            if (best < 0 || err < best_err) { best = l; best_err = err; memcpy(best_idx, idx, sizeof idx); memcpy(best_rgb, got, sizeof got); }
        }
        attrs[t] = (uint16_t)(0x8000 | L[best].line << 13);
        for (int i = 0; i < 64; i++) tiles[t * 32 + (i >> 1)] |= (uint8_t)(best_idx[i] << (i & 1 ? 0 : 4));
        for (int i = 0; i < 64; i++) memcpy(shown + ((ty + (i >> 3)) * 16 + tx + (i & 7)) * 3, best_rgb + i * 3, 3);
    }
}

/* team t's jersey colours on side away, as setplayercolors loads them */
static void team_colours(uint16_t team, int away, uint16_t c[16])
{
    memcpy(c, rosters_team(team)->colours[away], 16 * sizeof *c);
    if (RULE(RULE_CD_COLOURS)) cd_colours(rosters_art(team), away, c);
    if (jersey_colours_hook) jersey_colours_hook(team, away, c);
}

static uint16_t attr_home[4], attr_away[4];             /* (the map words sb92_draw writes: kept in no state, so made again whenever the
                                                         *  teams or their colours are not those they were made for, as after a state is loaded) */
static uint32_t made_key;
static uint32_t key_now(void)
{
    uint32_t h = 2166136261u;
    uint16_t c[16];
    for (int away = 0; away < 2; away++) {
        uint16_t team = away ? g.VisTeam : g.HomeTeam;
        team_colours(team, away, c);
        h = (h ^ team) * 16777619u;
        for (int i = 0; i < 16; i++) h = (h ^ c[i]) * 16777619u;
    }
    return h | 1;
}

/* the two logos' tiles and attributes, at the second bank's tile first (home) and first + 4 (visitors) */
static void make(uint16_t first)
{
    uint32_t pal = ART(Rinktilelist) + rd32(rom_ptr(ART(Rinktilelist)));
    uint16_t rink[16], crowd[16], c[16];
    for (int i = 0; i < 16; i++) { rink[i] = rd16(rom_ptr(pal) + 2 * i); crowd[i] = rd16(rom_ptr(pal) + 32 + 2 * i); }
    for (int away = 0; away < 2; away++) {
        uint16_t team = away ? g.VisTeam : g.HomeTeam;
        uint8_t rgb[16 * 16 * 3], box[16 * 16 * 3], tiles[128], shown[16 * 16 * 3];
        score92_logo(team, rgb);
        score92_box(team, box);
        team_colours(team, away, c);
        snap(box, c, rink, crowd, 2 + away, tiles, away ? attr_away : attr_home, shown);
        score92_made(away, first + 4 * away, rgb, tiles, away ? attr_away : attr_home, shown);   /* (the host's full-colour logo over it: score92color.h) */
        xbank_tiles(first + 4 * away, tiles, 4);
    }
    made_key = key_now();
}

uint16_t sb92_load(uint16_t c)
{
    make(XBANK_SCORE92);
    return c;
}

static void logo(uint16_t col, uint16_t tile, const uint16_t a[4])
{
    for (int row = 0; row < 2; row++) {
        g.printx = col;
        g.printy = (uint16_t)(0x18 + row);
        xyVmMap();
        for (int k = 0; k < 2; k++) vdp_data(xbank_word((uint16_t)(a[row * 2 + k] | (tile + row * 2 + k))));
    }
}

void sb92_draw(void)
{
    if (made_key != key_now()) make(XBANK_SCORE92);      /* (the teams or their colours changed: a highlight, a state loaded) */
    uint16_t saved = g.disflags, first = XBANK_SCORE92;
    g.disflags |= HI(dfng);
    g.printm = 0;
    logo(0x18, (uint16_t)(first + 4), attr_away);        /* (visitors on the left: their away logo) */
    logo(0x1C, first, attr_home);
    g.disflags = saved;
    g.printa = 0x8000;                                    /* (as String CC_Font1Pri: palette 0, priority) */
    g.printy = 0x1A; g.printx = 0x18;
    print(PushNumberWidth(team_struct(1)->tmscore, 2));
    g.printy = 0x1A; g.printx = 0x1C;
    print(PushNumberWidth(team_struct(0)->tmscore, 2));
}
