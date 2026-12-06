/* NHL 95 Genesis's moves in the 94 game: the fake shot and the drop pass, each an option (src/rules.h RULE_FAKESHOT, RULE_DROPPASS:
 * 1 NHL 95 Genesis's; 0 the cartridge's, which has neither: native/vanilla/mods.c has its answers). An extension may add other
 * ways of them (choices 2 on: moves_fake_pc, moves_scatter, and the shot blocks, mods/cartridge.c the cartridge's).
 *
 * NHL 95 Genesis (NHL95Genesis src/engine): input95.asm doinput's A button and SetShotMode / doshot, dopass and passtoa0 (GameFlags
 * bits 0 and 1, cleared by middle95.asm CheckNewCarrier whenever someone else has the puck), and the shot timer doshot starts (a
 * block's, moves_shared).
 *
 * The animations are mods/anims.c's. 95G's flags and shot timer are this file's own state, kept in every state (MOVES_STATE_SIZE,
 * native/rules.c). */
#include "game.h"
#include "rom.h"
#include "rules.h"
#include "symbols_gen.h"
#include "anim_gen.h"
#include "anims.h"

#define PFLAG(o, b) ((o)->pflags & (1 << (b)))

static struct moves_shared M = { 0, -1, -1, 0 };
struct moves_shared *moves_shared(void) { return &M; }

static int16_t pucky(void) { return (int16_t)g.pucky; }
static int16_t puckc(void) { return (int16_t)puck_carrier(); }

void moves_frame(void)
{
    if (M.shottimer >= 0) M.shottimer = (int16_t)(M.shottimer - elapsed);
    if (M.lastpuckc != puckc()) M.flags &= (uint8_t)~3;   /* (CheckNewCarrier) */
    M.lastpuckc = puckc();
}

/* ---- the fake shot ---- */

/* NHL 95 Genesis (doinput): A let go with the puck in the attacking zone (y $56 on) is a fake shot, the wind up of a shot that does
 * not go; once started, A again does nothing until it is over */
int moves_fake_g(struct SortObj *o)
{
    if (RULE(RULE_FAKESHOT) != 1) return 0;
    int16_t y = pucky();
    if (y < 0x56 && y > -0x56) return 0;
    if (!PFLAG(o, pfgoal)) y = (int16_t)-y;
    if (y < 0) return 0;
    if (M.flags & 1) return 1;
    M.flags |= 1;
    SetShotMode(o);
    return 1;
}

int moves_fake_pending(void) { return RULE(RULE_FAKESHOT) == 1 && (M.flags & 1); }

uint16_t moves_shot_spa(uint16_t spa)
{
    if (!moves_fake_pending()) return spa;
    return MA_SPA(spa == SPAshotf ? MA_FAKEF_G : MA_FAKEB_G);
}

/* doshot: 95G's fake ends gliding with the puck, no shot; a shot starts 95G's shot timer (the blocker's chkblock) */
int moves_fake_end(struct SortObj *o)
{
    if (M.flags & 1) {
        M.flags &= (uint8_t)~1;
        if (RULE(RULE_FAKESHOT) == 1) {
            g.sflags &= (uint16_t)~HI(sfssdir);
            SetSPA(o, SPAglide);
            return 1;
        }
    }
    M.shottimer = 0x1E;
    M.shotpflags = o->pflags;
    return 0;
}

/* ---- the drop pass ---- */

/* NHL 95 Genesis (doinput): A pressed with the pad pulled back (away from the goal he attacks) starts a drop pass */
int moves_drop_g(uint16_t d3, struct SortObj *o)
{
    if (RULE(RULE_DROPPASS) != 1) return 0;
    if (!(d3 & (PFLAG(o, pfgoal) ? 2 : 1))) return 0;
    M.flags |= 2;
    setpassmode(o);
    return 1;
}

int moves_dropping(void) { return RULE(RULE_DROPPASS) == 1 && (M.flags & 2); }

uint16_t moves_pass_spa(uint16_t spa)
{
    if (!moves_dropping()) return spa;
    if (spa == SPApassf) return MA_SPA(MA_DROP_G);
    if (spa == SPApassb) return MA_SPA(MA_DROPB_G);
    return spa;
}

/* passtoa0: a drop pass takes 4 times as long to the meeting, on the ice */
int moves_drop_time(int16_t *t)
{
    if (!moves_dropping()) return 0;
    *t = (int16_t)(*t << 2);
    return 1;
}

/* dopass with nobody that way: a quarter of the speed, on the ice */
void moves_drop_loose(void)
{
    if (!moves_dropping()) return;
    g.puckvz[0] = 0;
    g.puckvx = (uint16_t)((int16_t)g.puckvx >> 2);
    g.puckvy = (uint16_t)((int16_t)g.puckvy >> 2);
}

/* ---- the state ---- */

size_t moves_state_save(uint8_t *out)
{
    out[0] = M.flags;
    out[1] = (uint8_t)((uint16_t)M.lastpuckc >> 8); out[2] = (uint8_t)M.lastpuckc;
    out[3] = (uint8_t)((uint16_t)M.shottimer >> 8); out[4] = (uint8_t)M.shottimer;
    out[5] = M.shotpflags;
    return MOVES_STATE_SIZE;
}

int moves_state_load(const uint8_t *in)
{
    if (!in) { M.flags = 0; M.lastpuckc = -1; M.shottimer = -1; M.shotpflags = 0; return 0; }
    if (in[0] & 0xF8) return -1;
    M.flags = in[0];
    M.lastpuckc = (int16_t)(in[1] << 8 | in[2]);
    M.shottimer = (int16_t)(in[3] << 8 | in[4]);
    M.shotpflags = in[5];
    return 0;
}
