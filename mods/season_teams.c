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
#include "rules.h"

#define SEASON_TEAMS_AT 0xB80000u                         /* (a team's record: SEASON_TEAMS_AT + team * REC) */
#define REC 0x800u
#define TEAMS 34

static uint8_t recs[TEAMS][REC];
static uint8_t list[TEAMS * 4];                          /* (TeamList: each team's record's address) */
static int made;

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
    if (getenv("NHL94_TEST_SEASONTEAMS"))           /* (test aid: what the season is given) */
        for (unsigned t = 0; t < TEAMS && t < rosters.teams; t++)
            fprintf(stderr, "season team %u: %.*s %u players, starts %04X, lines %02X\n", t, (int)roster_team[t].abbr.s[1] - 2, roster_team[t].abbr.s + 2,
                    roster_team[t].players, roster_team[t].starts, roster_team[t].lines[0][0]);
}

/* with a roster set in use: the season's TeamList and its records (NULL: the cartridge's own) */
const uint8_t *season_teams_far(uint32_t a)
{
    if (!RULE(RULE_SEASON) || (season_league != 32 && roster_team[0].data < RS_DATA(0))) return NULL;   /* (the cartridge's teams: its own) */
    if (a >= SYM_TeamList && a < SYM_TeamList + sizeof list) {
        if (!made) make();
        return list + (a - SYM_TeamList);
    }
    if (a >= SEASON_TEAMS_AT && a < SEASON_TEAMS_AT + REC * TEAMS) {
        if (!made) make();
        return recs[(a - SEASON_TEAMS_AT) / REC] + (a - SEASON_TEAMS_AT) % REC;
    }
    return NULL;
}
void season_teams_power_on(void) { made = 0; }
