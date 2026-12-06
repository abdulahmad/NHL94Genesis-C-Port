/* The season's teams from the roster set (src/rules.h RULE_SEASON). The season's code (mods/season_gen.c, season32_gen.c)
 * reads each team's record by TeamList, as the cartridge keeps them: its players (name, number, ratings), palettes, names,
 * lines, scouting bytes and goalie starts. With a roster set in use the port's teams are its tables (roster_team), not
 * the cartridge's, so the season would play the cartridge's players: here TeamList and the records it points to are made
 * from roster_team, in the cartridge's format (src/rosters.c rosters_read reads the same), at SEASON_TEAMS_AT past the
 * season's own addresses. A roster set of 32 teams plays the LEAGUE=32 season (34 teams: the all-star teams after). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rosters.h"
#include "symbols_gen.h"
#include "season.h"
#include "season32_gen.h"
#include "rules.h"

#define SEASON_TEAMS_AT 0xB80000u                         /* (a team's record: SEASON_TEAMS_AT + team * REC) */
#define REC 0x800u
#define TEAMS 34

static uint8_t recs[TEAMS][REC];
static uint8_t list[TEAMS * 4];                          /* (TeamList: each team's record's address) */
static int made;

static void make_schedule(void);
static void make_divisions(void);
static int team_of(const char *ab);
static void w16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static unsigned text(uint8_t *p, const struct RosterText *t)   /* (a String: its length word, its bytes; the size) */
{
    unsigned n = (unsigned)t->s[0] << 8 | t->s[1];
    if (n < 2) { w16(p, 2); return 2; }
    if (n > RS_TEXT) n = RS_TEXT;
    memcpy(p, t->s, n);
    return n;
}
static void make(void)
{
    memset(recs, 0, sizeof recs);
    for (unsigned t = 0; t < TEAMS; t++) {
        uint32_t at = SEASON_TEAMS_AT + REC * t;
        list[4 * t] = (uint8_t)(at >> 24); list[4 * t + 1] = (uint8_t)(at >> 16); list[4 * t + 2] = (uint8_t)(at >> 8); list[4 * t + 3] = (uint8_t)at;
        if (t >= rosters.teams || t >= ROSTERS_MAX) continue;
        const struct RosterTeam *T = &roster_team[t];
        uint8_t *r = recs[t];
        unsigned o = 12;
        w16(r, o);                                       /* +0 the players: name, number, 7 rating bytes; a word 2 after */
        for (unsigned k = 0; k < T->players && k < RS_ROSTER; k++) {
            const struct RosterPlayer *P = &T->player[k];
            o += text(r + o, &P->name);
            r[o++] = P->number;
            for (int i = 0; i < 7; i++) r[o++] = (uint8_t)(P->rating[2 * i] << 4 | (P->rating[2 * i + 1] & 15));
        }
        w16(r + o, 2); o += 2;
        w16(r + 2, o);                                   /* +2 the home and away palettes */
        for (int j = 0; j < 2; j++) for (int k = 0; k < 16; k++) { w16(r + o, T->colours[j][k]); o += 2; }
        w16(r + 4, o);                                   /* +4 city, abbreviation, nickname, arena */
        o += text(r + o, &T->city); o += text(r + o, &T->abbr); o += text(r + o, &T->nickname); o += text(r + o, &T->arena);
        w16(r + 6, o);                                   /* +6 the line sets */
        memcpy(r + o, T->lines, sizeof T->lines); o += sizeof T->lines;
        w16(r + 8, o);                                   /* +8 the scouting bytes (.sr) */
        r[o++] = (uint8_t)(T->offense << 4 | (T->defense & 15));
        r[o++] = (uint8_t)(T->pk << 4 | (T->pp & 15));
        r[o++] = (uint8_t)(T->home << 4 | (T->away & 15));
        r[o++] = (uint8_t)(T->forwards << 4 | (T->defensemen & 15));
        w16(r + 10, o);                                  /* +10 the goalies' starts (.sodds) */
        w16(r + o, T->starts); o += 2;
    }
    made = 1;
    make_schedule();
    make_divisions();
    if (getenv("NHL94_TEST_SEASONTEAMS"))           /* (test aid: what the season is given) */
        for (unsigned t = 0; t < TEAMS && t < rosters.teams; t++)
            fprintf(stderr, "season team %u: %.*s %u players, starts %04X, lines %02X\n", t, (int)roster_team[t].abbr.s[1] - 2, roster_team[t].abbr.s + 2,
                    roster_team[t].players, roster_team[t].starts, roster_team[t].lines[0][0]);
}

/* The roster set's schedule (its folder's schedule.csv: date,away,home, every regular-season game in date order) as
 * the season keeps it (src/season/schedule94.asm): a day count, then each calendar day from the first game's to the
 * last's: its game count and each game's home and away team. The LEAGUE=32 season has room for it at SeasonSchedule
 * and wraps its scans at SeasonScheduleEndAt. */
extern const char *rosters_dir(void) __attribute__((weak));   /* (native/rosters.c, where the host has roster sets) */
static uint8_t sched[0x1000], sched_end[4];
static int sched_ok;
static int team_of(const char *ab)
{
    for (unsigned t = 0; t < rosters.teams && t < ROSTERS_MAX; t++) {
        const struct RosterText *a = &roster_team[t].abbr;
        unsigned n = ((unsigned)a->s[0] << 8 | a->s[1]) - 2;
        if (strlen(ab) == n && !memcmp(ab, a->s + 2, n)) return (int)t;
        if (n && a->s[2 + n - 1] == 0 && strlen(ab) == n - 1 && !memcmp(ab, a->s + 2, n - 1)) return (int)t;   /* (made even with a 0) */
    }
    return -1;
}
static long day_no(int y, int m, int d)                  /* (days since a fixed day: a calendar day's number) */
{
    if (m < 3) { y--; m += 12; }
    return 365L * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + d;
}
static void make_schedule(void)
{
    sched_ok = 0;
    if (!rosters_dir || !rosters_dir() || !rosters_dir()[0]) return;
    char path[1200];
    snprintf(path, sizeof path, "%s/schedule.csv", rosters_dir());
    FILE *f = fopen(path, "r");
    if (!f) return;
    static struct { long day; uint8_t h, a; } gm[2048];
    int n = 0;
    char line[200];
    while (fgets(line, sizeof line, f) && n < 2048) {
        int y, mo, d;
        char a[16], h[16];
        if (sscanf(line, "%d-%d-%d,%15[^,],%15[^,\r\n]", &y, &mo, &d, a, h) != 5) continue;
        int ta = team_of(a), th = team_of(h);
        if (ta < 0 || th < 0) { fprintf(stderr, "%s: no team %s or %s in the roster set\n", path, a, h); fclose(f); return; }
        gm[n].day = day_no(y, mo, d); gm[n].h = (uint8_t)th; gm[n].a = (uint8_t)ta; n++;
    }
    fclose(f);
    if (!n) return;
    long first = gm[0].day, last = gm[n - 1].day;
    if (last - first + 1 > 255) { fprintf(stderr, "%s: more than 255 days\n", path); return; }
    memset(sched, 0, sizeof sched);
    unsigned o = 0;
    sched[o++] = (uint8_t)(last - first + 1);
    int k = 0;
    for (long day = first; day <= last; day++) {
        unsigned at = o++;
        uint8_t c = 0;
        for (; k < n && gm[k].day == day; k++, c++) {
            if (o + 2 > sizeof sched) { fprintf(stderr, "%s: too many games\n", path); return; }
            sched[o++] = gm[k].h; sched[o++] = gm[k].a;
        }
        sched[at] = c;
    }
    uint32_t end = SD32_SeasonSchedule + o;
    sched_end[0] = (uint8_t)(end >> 24); sched_end[1] = (uint8_t)(end >> 16); sched_end[2] = (uint8_t)(end >> 8); sched_end[3] = (uint8_t)end;
    sched_ok = 1;
}

/* The roster set's divisions (its folder's divisions.csv: team,division,conference) as the LEAGUE=32 season's standings
 * groups (src/season/season_divisions.inc: a count, then the teams): 0 Pacific, 1 Central, 2 Atlantic, 3 Metropolitan,
 * 8 teams each. Without the file, or another split: the build's own groups. */
static uint8_t groups[4][9];
static int groups_ok;
static void make_divisions(void)
{
    static const char *const name[4] = { "Pacific", "Central", "Atlantic", "Metropolitan" };
    groups_ok = 0;
    if (!rosters_dir || !rosters_dir() || !rosters_dir()[0]) return;
    char path[1200];
    snprintf(path, sizeof path, "%s/divisions.csv", rosters_dir());
    FILE *f = fopen(path, "r");
    if (!f) return;
    memset(groups, 0, sizeof groups);
    char line[200];
    while (fgets(line, sizeof line, f)) {
        char ab[16], dv[32];
        if (sscanf(line, "%15[^,],%31[^,\r\n]", ab, dv) != 2) continue;
        int t = team_of(ab);
        for (int k = 0; k < 4 && t >= 0; k++)
            if (!strcmp(dv, name[k])) { if (groups[k][0] == 8) { fclose(f); return; } groups[k][1 + groups[k][0]++] = (uint8_t)t; }
    }
    fclose(f);
    for (int k = 0; k < 4; k++) if (groups[k][0] != 8) return;
    groups_ok = 1;
}

/* with a roster set in use: the season's TeamList and its records (NULL: the cartridge's own) */
const uint8_t *season_teams_far(uint32_t a)
{
    if (!RULE(RULE_SEASON) || (season_league != 32 && roster_team[0].data < RS_DATA(0))) return NULL;   /* (the cartridge's teams: its own) */
    if (a >= SYM_TeamList && a < SYM_TeamList + sizeof list) {
        if (!made) make();
        return list + (a - SYM_TeamList);
    }
    if (season_league == 32 && a >= SD32_SeasonSchedule && a < SD32_SeasonSchedule + sizeof sched + 4) {
        if (!made) make();
        if (!sched_ok) return NULL;
        if (a >= SD32_SeasonScheduleEndAt && a < SD32_SeasonScheduleEndAt + 4) return sched_end + (a - SD32_SeasonScheduleEndAt);
        if (a < SD32_SeasonSchedule + sizeof sched) return sched + (a - SD32_SeasonSchedule);
    }
    if (season_league == 32) {
        static const uint32_t at[4] = { SD32_StandingsGroup0, SD32_StandingsGroup1, SD32_StandingsGroup2, SD32_StandingsGroup3 };
        for (int k = 0; k < 4; k++)
            if (a >= at[k] && a < at[k] + 9) { if (!made) make(); return groups_ok ? groups[k] + (a - at[k]) : NULL; }
    }
    if (a >= SEASON_TEAMS_AT && a < SEASON_TEAMS_AT + REC * TEAMS) {
        if (!made) make();
        return recs[(a - SEASON_TEAMS_AT) / REC] + (a - SEASON_TEAMS_AT) % REC;
    }
    return NULL;
}
void season_teams_power_on(void) { made = 0; }
