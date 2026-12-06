/* A roster set as a cartridge's league: its teams' tables and art in the cartridge's own formats, for a ROM built
 * from the 68000 source with more teams than the cartridge's 28 (the disassembly's expansion build):
 *
 *   romleague ROM SET OUT_DIR
 *
 * ROM is the cartridge (as for make nhl94), SET a roster set's folder. The roster set is built as the game builds it
 * (native/rosters.c: its own art past the cartridge's 1 MB, at the addresses the game reads it by), then the tables the
 * cartridge's code reads each team by are written after that art, in the cartridge's formats (src/rosters.c rosters_read
 * reads the same): OUT_DIR/league.bin holds everything from $100000 on, to be placed there, and OUT_DIR/league.inc names
 * each table's address and the counts (Lg...), for the assembler. The cartridge's first 1 MB must be the cartridge's:
 * the tables point into it for every picture the roster set keeps of the cartridge's. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "native.h"
#include "ext.h"
#include "rosters.h"
#include "rom.h"
#include "symbols_gen.h"

uint16_t (*overall_shown_hook)(uint16_t v, int team);          /* (src/scout.c's: none here) */
void ext_rosters_used(void) {}                                  /* (an extension's: none here) */
int (*anthem_skip_hook)(uint16_t home, uint16_t away);         /* (the game's: none here) */
int (*scout_city_skip)(uint16_t team);

static uint8_t *img;
static uint32_t n, cap;

static void need(uint32_t more)
{
    if (n + more <= cap) return;
    while (n + more > cap) cap = cap ? 2 * cap : 0x100000;
    img = realloc(img, cap);
    if (!img) { fprintf(stderr, "out of memory\n"); exit(1); }
}
static uint32_t here(void) { return ROM_SIZE + n; }
static void put8(unsigned v) { need(1); img[n++] = (uint8_t)v; }
static void put16(unsigned v) { put8(v >> 8); put8(v); }
static void put32(uint32_t v) { put16(v >> 16); put16(v & 0xFFFF); }
static void even(void) { if (n & 1) put8(0); }
static void set16(uint32_t a, unsigned v) { img[a - ROM_SIZE] = (uint8_t)(v >> 8); img[a - ROM_SIZE + 1] = (uint8_t)v; }
static void set32(uint32_t a, uint32_t v) { set16(a, v >> 16); set16(a + 2, v & 0xFFFF); }
static void text(const struct RosterText *t)                    /* (a String: its length word, its bytes) */
{
    unsigned k = (unsigned)t->s[0] << 8 | t->s[1];
    if (k < 2) { put16(2); return; }
    if (k > RS_TEXT) k = RS_TEXT;
    for (unsigned i = 0; i < k; i++) put8(t->s[i]);
}

/* a team's record (teamdata94.asm's format): six word offsets from its start, then its players (a String, his number,
 * 7 rating bytes; a word 2 after the last), palettes, names, line sets, scouting bytes and goalie starts */
static void record(const struct RosterTeam *T)
{
    uint32_t b = here();
    for (int k = 0; k < 6; k++) put16(0);
    set16(b, here() - b);
    for (unsigned k = 0; k < T->players && k < RS_ROSTER; k++) {
        const struct RosterPlayer *P = &T->player[k];
        text(&P->name);
        for (int i = 0; i < 8; i++) put8(roster_attr(P, i));
    }
    put16(2);
    set16(b + 2, here() - b);
    for (int j = 0; j < 2; j++) for (int k = 0; k < 16; k++) put16(T->colours[j][k]);
    set16(b + 4, here() - b);
    text(&T->city); text(&T->abbr); text(&T->nickname); text(&T->arena);
    set16(b + 6, here() - b);
    for (int j = 0; j < 8; j++) for (int k = 0; k < 8; k++) put8(T->lines[j][k]);
    set16(b + 8, here() - b);
    put8((unsigned)(T->offense << 4 | (T->defense & 15)));
    put8((unsigned)(T->pk << 4 | (T->pp & 15)));
    put8((unsigned)(T->home << 4 | (T->away & 15)));
    put8((unsigned)(T->forwards << 4 | (T->defensemen & 15)));
    set16(b + 10, here() - b);
    put16(T->starts);
    even();
}

static const char *const asset_name[ART_ASSETS] = {
    "GameSetUpMap", "GameSetUpMap2", "TitleScreenImg", "NHLShieldImg", "PAlogoImg", "TitleImg", "ScoutMap", "FramerMap",
    "FaceOffMap", "Rinktilelist", "Rinktiles", "RefsMap", "RefMap2", "Sprites", "Spritetiles", "CrowdFrameList",
    "FaceOffSprites", "ZamFrameList", "BigFontMap", "SmallFontMap", "EnergyBarMap", "EASNmap", "Arrowsmap", "RonBarrMap",
    "ScoresMap", "EASportsMap", "RevRinkTilelist", "RevRinkTiles", "ReplayMap", "HorRinkMap", "HorRinkTiles",
    "PrintFont2Map", "SetupMenuMap", "SetupFramerMap", "LogoBoxMap", "PicturePalette", "NoPicSkater1", "NoPicSkater2",
    "NoPicGoalie1", "NoPicGoalie2", "PlayerCardsScreenPic", "CornerLogoMap", "ArenaGfxBank", "PlayoffSprite",
    "HiScoreImg", "HotIconMap", "ColdIconMap", "TeamBitmaps" };

int main(int argc, char **argv)
{
    if (argc != 4) { fprintf(stderr, "usage: %s ROM SET OUT_DIR\n", argv[0]); return 2; }
    if (!rom_load(argv[1])) { fprintf(stderr, "cannot load %s\n", argv[1]); return 1; }
    if (rosters_check(argv[2], 0) < 0) { fprintf(stderr, "%s: %s\n", argv[2], rosters_error()); return 1; }
    rosters_next(argv[2]);
    rosters_power_on();
    if (!rosters_hash()) { fprintf(stderr, "%s: not built\n", argv[2]); return 1; }
    int teams = rosters.teams;
    if (rom_limit > ROM_SIZE) { need(rom_limit - ROM_SIZE); memcpy(img, rom_art, rom_limit - ROM_SIZE); n = rom_limit - ROM_SIZE; }
    even();
    uint32_t tl = here(), rec[ROSTERS_MAX];
    for (int t = 0; t < teams; t++) put32(0);
    for (int t = 0; t < teams; t++) { rec[t] = here(); record(&roster_team[t]); set32(tl + 4u * (uint32_t)t, rec[t]); }
    uint32_t pals = here();
    for (int t = 0; t < teams; t++) for (int j = 0; j < 2; j++) for (int k = 0; k < 16; k++) put16(roster_team[t].matchup[j][k]);
    uint32_t logos = here();
    for (int t = 0; t < teams; t++) put32(roster_team[t].logo);
    uint32_t ice = here();
    for (int t = 0; t < teams; t++) put32(roster_team[t].ice);
    uint32_t songs = here();
    for (int t = 0; t < teams; t++) for (int k = 0; k < 6; k++) put8(roster_team[t].songs[k]);
    uint32_t ratings = here();
    for (int t = 0; t < teams; t++) put8(roster_team[t].rating);
    even();
    uint32_t logopals = here();
    for (int t = 0; t < teams; t++) for (int k = 0; k < 16; k++) put16(roster_team[t].logo_colours[k]);
    uint32_t feat = here();
    for (int t = 0; t < teams; t++) put32(0);
    for (int t = 0; t < teams; t++) {
        set32(feat + 4u * (uint32_t)t, here());
        for (int k = 0; k < roster_team[t].pictures; k++) { put32(roster_team[t].picture[k].pic); put16(roster_team[t].picture[k].slot); }
        put32(0);
    }
    uint32_t seats = here();
    for (int r = 0; r < rosters.playoff_rows; r++) for (int k = 0; k < 16; k++) put8(roster_seats[r][k]);
    uint32_t recs = here();
    for (int t = 0; t < teams; t++) put16(roster_team[t].records);
    uint32_t names = here();                                     /* (the setup screen's Team lines: its own, else the city) */
    for (int t = 0; t < teams; t++) put32(0);
    for (int t = 0; t < teams; t++) {
        set32(names + 4u * (uint32_t)t, here());
        const struct RosterText *s = roster_team[t].option_name.s[0] | roster_team[t].option_name.s[1] ? &roster_team[t].option_name : &roster_team[t].city;
        text(s);
    }
    uint32_t blockrow = here();                                  /* (each team's row pair in Teamblocksmap's map) */
    for (int t = 0; t < teams; t++) put8(rosters_block((uint16_t)t));
    even();
    uint32_t artteam = here();                                   /* (the cartridge's team whose art and write-ups each shows) */
    for (int t = 0; t < teams; t++) put8(rosters_art((uint16_t)t));
    even();
    uint32_t blocktiles = here();                                /* (its own 22 tiles of the top bar's banner, 0: its art team's) */
    for (int t = 0; t < teams; t++) put32(rosters.block_tiles[t]);
    uint32_t bannertiles = here();                               /* (its setup screen banner's 22 tiles, 0: the cartridge's set) */
    for (int t = 0; t < teams; t++) put32(rosters.banner_tiles[t]);
    /* read back as the game reads a roster set's tables (rosters_read): the same teams, field for field */
    static struct RosterTeam was[ROSTERS_MAX];
    static uint8_t seats_was[32][16];
    memcpy(was, roster_team, sizeof was);
    memcpy(seats_was, roster_seats, sizeof seats_was);
    rom_art = img;
    rom_limit = here();
    const uint32_t at[RS_TABLES] = { tl, pals, logos, ice, songs, ratings, logopals, feat, seats, recs, rosters.table[RS_Teamblocksmap],
                                     rosters.table[RS_BannerSlotMap], names };
    memcpy(rosters.table, at, sizeof at);
    rosters_read();
    int bad = 0;
    for (int t = 0; t < teams; t++) {
        struct RosterTeam *A = &was[t], *B = &roster_team[t];
        int same = !memcmp(A->colours, B->colours, sizeof A->colours) && !memcmp(A->matchup, B->matchup, sizeof A->matchup) &&
                   A->offense == B->offense && A->defense == B->defense && A->pp == B->pp && A->pk == B->pk && A->home == B->home &&
                   A->away == B->away && A->forwards == B->forwards && A->defensemen == B->defensemen && A->starts == B->starts &&
                   !memcmp(A->lines, B->lines, sizeof A->lines) && A->players == B->players && A->rating == B->rating &&
                   !memcmp(A->songs, B->songs, sizeof A->songs) && A->records == B->records && A->pictures == B->pictures &&
                   A->logo == B->logo && A->ice == B->ice && !memcmp(A->logo_colours, B->logo_colours, sizeof A->logo_colours);
        for (int k = 0; same && k < A->players; k++)
            same = !memcmp(A->player[k].name.s, B->player[k].name.s, RS_TEXT) && A->player[k].number == B->player[k].number &&
                   !memcmp(A->player[k].rating, B->player[k].rating, sizeof A->player[k].rating);
        for (int k = 0; same && k < A->pictures; k++) same = A->picture[k].pic == B->picture[k].pic && A->picture[k].slot == B->picture[k].slot;
        const struct RosterText *x[4] = { &A->city, &A->abbr, &A->nickname, &A->arena }, *y[4] = { &B->city, &B->abbr, &B->nickname, &B->arena };
        for (int k = 0; same && k < 4; k++) same = !memcmp(x[k]->s, y[k]->s, RS_TEXT);
        if (!same) { fprintf(stderr, "team %d does not read back as it was built\n", t); bad = 1; }
    }
    if (memcmp(seats_was, roster_seats, 16u * rosters.playoff_rows)) { fprintf(stderr, "the playoff draws do not read back\n"); bad = 1; }
    if (bad) return 1;
    char path[1024];
    snprintf(path, sizeof path, "%s/league.bin", argv[3]);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(img, 1, n, f) != n || fclose(f)) { fprintf(stderr, "cannot write %s\n", path); return 1; }
    snprintf(path, sizeof path, "%s/league.inc", argv[3]);
    f = fopen(path, "w");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); return 1; }
    fprintf(f, ";\tThe league of the roster set %s (%s), written by the port's tools/romleague.c: league.bin goes at $%06X.\n",
            rosters_name(), argv[2], ROM_SIZE);
    fprintf(f, "LgBytes equ $%X\nLgEnd equ $%06X\nLgTeams equ %d\nLgPlayoffTeams equ %d\nLgPlayoffRows equ %d\n", n, here(), teams,
            rosters.playoff_teams, rosters.playoff_rows);
    fprintf(f, "LgTeamList equ $%06X\nLgTeamPalettes equ $%06X\nLgTeamLogoBitmaps equ $%06X\nLgTeamGfxList equ $%06X\n", tl, pals, logos, ice);
    fprintf(f, "LgTeamSongs equ $%06X\nLgTeamRatings equ $%06X\nLgTeamLogoPalettes equ $%06X\nLgFeaturedPictures equ $%06X\n", songs,
            ratings, logopals, feat);
    fprintf(f, "Lgplayoffseats equ $%06X\nLgPlayerRecordOffsets equ $%06X\nLgOptionTeamNames equ $%06X\n", seats, recs, names);
    fprintf(f, "LgTeamblocksmap equ $%06X\nLgBannerSlotMap equ $%06X\nLgBlockRow equ $%06X\nLgArtTeam equ $%06X\nLgBlockTiles equ $%06X\nLgBannerTiles equ $%06X\n",
            rosters.table[RS_Teamblocksmap], rosters.table[RS_BannerSlotMap], blockrow, artteam, blocktiles, bannertiles);
    fprintf(f, "LgFirstTeam1 equ %d\nLgFirstTeam2 equ %d\n", rosters.first_team[0], rosters.first_team[1]);
    fprintf(f, "LgHiScoreLogoX equ %d\nLgHiScoreLogoY equ %d\nLgHiScoreImgX equ %d\nLgHiScoreImgY equ %d\n", rosters.hiscore_at[0][0],
            rosters.hiscore_at[0][1], rosters.hiscore_at[1][0], rosters.hiscore_at[1][1]);
    for (int k = 0; k < ART_ASSETS; k++)                         /* (the shared art the roster set has of its own: 0 the cartridge's) */
        fprintf(f, "LgArt%s equ $%06X\n", asset_name[k], rosters.asset[k] != rosters_cartridge.asset[k] ? rosters.asset[k] : 0);
    for (int t = 0; t < teams; t++) {
        const struct RosterText *a = &roster_team[t].abbr;
        fprintf(f, ";\tteam %2d %.*s: record $%06X, art team %d, banner row %d%s\n", t, (int)(((unsigned)a->s[0] << 8 | a->s[1]) - 2),
                (const char *)a->s + 2, rec[t], rosters_art((uint16_t)t), rosters_block((uint16_t)t), rosters.block_tiles[t] ? " (its own)" : "");
    }
    if (fclose(f)) { fprintf(stderr, "cannot write %s\n", path); return 1; }
    printf("%s: %d teams (%d playoff), %u KB from $%06X to $%06X -> %s/league.bin, league.inc\n", rosters_name(), teams,
           rosters.playoff_teams, n >> 10, ROM_SIZE, here(), argv[3]);
    return 0;
}
