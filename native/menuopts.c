/* The setup screen's options kept between runs (Abdul: "period length, penalties, line changes aren't being
 * remembered"). The cartridge sets them at every power on (DefaultMenus: defmenuoptions) and never saves them;
 * this host keeps them in a small text file beside the program (out/setup.ini, as the save RAM) and puts them
 * back after DefaultMenus. The game's code only calls setup_options_hook (src/game.h), which is NULL unless the
 * host sets it: the window does (menuopts_use), headless runs only with --setup-options FILE, so the tests,
 * golden hashes and lockstep play the cartridge's defaults. A netplay session never reads or writes the file:
 * its options are the session's (the host's setup screen, played by everyone).
 *
 * Kept: the settings, Period Length, Goalies, User Records, Penalties, Line Changes (OptPerlen ... OptLine,
 * $FFD050-$FFD058). Play Mode, Players, Team 1 and Team 2 start as the game has them at every power on (DefaultMenus:
 * the cartridge's, or the roster set's teams), never kept (Abdul 2026-12-05: "only save settings ... mode/teams
 * selected should default to the game default"); a file from before, which holds them too, has them ignored. In a
 * Shootout the cartridge turns User Records, Penalties and Line Changes off and keeps the player's in TmpOptUserRec ...
 * TmpOptLine for when it leaves; those are kept then. (The roster set is the Game page's, kept in overbar.ini.) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "hal.h"
#include "rom.h"
#include "symbols_gen.h"
#include "native.h"

static char path[1100];                                   /* the file; empty: not kept (headless without --setup-options) */
static uint16_t last[9];                                  /* what the file holds (written again only when it changes) */
static int have_last;

#define KEPT 4                                            /* (the first option kept: period_length; those before are the game's at power on) */
static const char *const keys[9] = { "play_mode", "players", "team1", "team2", "period_length", "goalies",
                                     "user_records", "penalties", "line_changes" };

void menuopts_use(const char *file) { snprintf(path, sizeof path, "%s", file ? file : ""); have_last = 0; }

static int menuopts_read(uint16_t v[9])
{
    FILE *f = path[0] ? fopen(path, "r") : NULL;
    char line[200];
    int got = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (line[0] == '#' || !eq) continue;
        *eq = 0;
        for (int i = KEPT; i < 9; i++)
            if (!strcmp(line, keys[i])) {
                char *end;
                long n = strtol(eq + 1, &end, 10);
                if (end != eq + 1 && n >= 0 && n < 0x100) { v[i] = (uint16_t)n; got |= 1 << i; }
            }
    }
    fclose(f);
    return got == (0x1FF & ~((1 << KEPT) - 1));           /* (all five, or the cartridge's defaults) */
}

static void menuopts_write(const uint16_t v[9])
{
    FILE *f = fopen(path, "w");
    if (!f) {
        static int said;
        if (!said++) fprintf(stderr, "setup options: %s cannot be written\n", path);
        return;
    }
    fprintf(f, "# NHL '94: the setup screen's options, put back at the next start (the cartridge's at every power on otherwise)\n");
    for (int i = KEPT; i < 9; i++) fprintf(f, "%s=%u\n", keys[i], v[i]);
    fclose(f);
}

/* the options as the player chose them: in a Shootout, the three it turns off as they were before it */
static void menuopts_now(uint16_t v[9])
{
    memcpy(v, g.options, sizeof g.options);
    if (g.OptPlayMode == 4) { v[6] = g.TmpOptUserRec; v[7] = g.TmpOptPen; v[8] = g.TmpOptLine; }
}

static void power_on(void)
{
    uint16_t v[9];
    if (!menuopts_read(v)) return;
    const uint8_t *lim = rom_ptr(g.FourWayPlay ? SYM_OptionLimits4Way : SYM_OptionLimits);
    for (int i = KEPT; i < 9; i++)                        /* each in its range (the menu keeps them there from then on) */
        if (v[i] >= rd16(lim + 2 * i)) return;
    memcpy(g.options + KEPT, v + KEPT, sizeof g.options - KEPT * sizeof g.options[0]);   /* (Play Mode, Players, the teams: DefaultMenus', never a Shootout) */
    memcpy(last, v, sizeof last);
    have_last = 1;
    fprintf(stderr, "setup options: %s\n", path);
}

static void menu(void)
{
    uint16_t v[9];
    if (native_net_on()) return;                          /* (a session's are the host's: never kept) */
    menuopts_now(v);
    if (have_last && !memcmp(v + KEPT, last + KEPT, sizeof last - KEPT * sizeof last[0])) return;   /* (a change of mode or teams writes nothing) */
    memcpy(last, v, sizeof last);
    have_last = 1;
    menuopts_write(v);
}

static void hook(int when)
{
    if (when == SETUP_OPTS_POWER_ON) power_on();
    else menu();
}

/* at each power on (native_game): the hook for a game that keeps them, none in a session or without a file */
void menuopts_power_on(void)
{
    have_last = 0;
    setup_options_hook = path[0] && !native_net_on() ? hook : NULL;
    if (setup_options_hook) {                             /* (what the file holds: a pass of the menu that changes nothing writes nothing) */
        uint16_t v[9];
        if (menuopts_read(v)) { memcpy(last, v, sizeof last); have_last = 1; }
    }
}

/* ---- the setup menu's Rosters line (src/optsetup.c setup_rosters_*), for the window (frontend.c) ---- */
static const char *(*rl_word)(void);
static void (*rl_change)(int);
static struct Text rl_text(void)
{
    static uint8_t s[2][32];
    static int k;
    const char *w = rl_word ? rl_word() : "";
    size_t n = strlen(w);
    if (n > 24) n = 24;
    k ^= 1;                                               /* (two buffers: the one printing is never the one written) */
    size_t len = (2 + n + 1) & ~(size_t)1;               /* (a String: its length word, itself counted, made even) */
    s[k][0] = 0;
    s[k][1] = (uint8_t)len;
    memcpy(s[k] + 2, w, n);
    s[k][2 + n] = 0;
    return (struct Text){ s[k], 0 };
}
static void rl_hook(int16_t d2) { if (rl_change) rl_change(d2); }

void menuopts_rosters_line(int want, const char *(*word)(void), void (*change)(int))
{
    rl_word = word;
    rl_change = change;
    setup_rosters_text = rl_text;
    setup_rosters_hook = rl_hook;
    setup_rosters_want = (uint8_t)(want != 0);
}
void menuopts_setup_fast(int on) { setup_fast = (uint8_t)(on != 0); }
