/* The Game page's "Sound limit" row: the cartridge's sound driver with no limit on its sounds.
 *
 * The cartridge's own driver (src/sound.c, sound94.asm; the Z80 relay src/z80.c) has 8 track slots, 5 FM channels
 * (struct 0-4: output channels 0, 1, 2, 4, 5) and one PCM channel (struct 5, the DAC on output channel 6). So sounds
 * are lost (counted in real games: about a third of the sound effects lose a note or their sample):
 *   - play_sfx_or_music_track: no free track slot, no sound;
 *   - handle_command_10, a PCM patch ($60 up): the PCM channel is taken only from a lower patch; an equal or higher
 *     one playing refuses it (SFXpuckget's $60, the lowest, the most often), and a higher one cuts what plays;
 *   - handle_command_10, an FM patch: with no free channel the oldest is given the patch, and the key on goes to it
 *     or, when it had that patch already, to struct 0 (the 68k's: the last struct its dbeq tested): a note cut;
 *   - and the song shares the same 5 + 1 channels, so a song note cuts a sound effect's and the other way round
 *     (with the Sega CD's music on, the song's notes are kept from the chip but still take the channels).
 * That is the original game's (Cartridge: limited, the default). All sounds runs a copy of the driver here: the
 * same event streams, patches, volumes, pitches and samples, run as sound94.asm runs them every vblank, with
 * 32 track slots, 30 FM channels and 6 PCM channels on six YM2612s of the host's own (the core and model of the
 * game's chip). Each chip has the relay's command (key offs, patches, frequencies, carrier volumes, key ons) at the
 * relay's pace (each data write waits out the chip's busy flag), and a PCM channel streams its sample to its chip's
 * DAC as the relay's loop does, a byte every 120 Z80 cycles through the volume page. Where the cartridge has no
 * choice left (every channel busy) the copy cuts the oldest FM note or the lowest PCM patch, as the cartridge does;
 * a free channel is one keyed off, or a PCM channel whose sample has run out.
 * The game's own chip then plays no notes or samples (its key ons and DAC bytes are kept off: sfxall_ym); its
 * PSG (the crowd) stays.
 *
 * The game is not touched: its driver runs as always, so work RAM, Z80 RAM, states, replays and online play are
 * the same with the row on or off (the FM chips are not in the simulation's hash). The copy follows the game's
 * sound events (cd_event_hook: a sound or song started, the song stopped, all silenced, and each vblank's tick) in
 * the order the game makes them, and plays them when the frame is heard: the frames a rollback plays again
 * (quiet) are not played twice, and after a state is loaded the copy takes the game's slots and voices as they are.
 * SFXALL_CHECK=1 (testing) runs the copy with the cartridge's limits and checks it against the game's driver
 * every frame (its slots, channels and voices); SFXALL_LOG=1 says at the end what was cut or refused.
 *
 * The Rink organ row's "Genesis, Hammond" plays through the copy too (with the cartridge's limits, unless All sounds is
 * on): the NHL 94 Genesis ROM's organ mod (mods/organ/organEcho.js there). FM patch 11, the arena organ every in-game tune
 * $30-$77 plays, is a Hammond-style patch, and each of those tunes gets an echo: every organ note again 18 frames later at
 * 45% velocity on midi channel 6, only where one of the 5 FM voices is free, cut when a real note needs its voice, and
 * kept only where a copy of the driver's voice choice (ham_sim) shows the tune's own notes holding their voices exactly as
 * on the cartridge (v2, 2026-12-14: the first fit lost notes in 32 of the 72 tunes). Organ notes key on louder by their pitch
 * (ham_louder: the Hammond is quieter to the ear than the bright cartridge patch, more on low notes). The tunes' new streams are made here from the ROM's at the first song, at addresses of their own (HAM_BASE: sm8 reads
 * them). The game's own driver plays the cartridge's tunes as always, so the game is the same with it on or off. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "rom.h"
#include "symbols_gen.h"
#include "native.h"
#include "segacd.h"
#include "sfxall.h"
#include "mdrt/mdrt.h"
#include "mdrt/fm.h"
#include "mdrt/mix.h"

#define CHIPS 6
#define FM_PER_CHIP 5
#define NFM (CHIPS * FM_PER_CHIP)
#define NPCM CHIPS
#define NSLOT 32
#define NCH (NFM + NPCM)
#define LOOP_MCLKS (120 * 15)                   /* the relay's PCM loop: 120 Z80 cycles a byte to the DAC */
#define QMAX 4096
#define FIFO 8192
#define WQ 4096                                 /* a chip's writes waiting for it */
#define ADDR_MCLKS (19 * 15)                    /* the relay: a register's address, then its data 19 Z80 cycles on */
#define BUSY_MCLKS (32 * 42)                    /* the chip's busy flag after a data write (32 of its cycles), which the relay waits out */

enum { Q_SFX, Q_SONG, Q_STOP, Q_OFF, Q_TICK };

struct slot { uint32_t stream; uint16_t delay; };
struct chan {
    uint16_t key;                               /* midi channel << tb | track; nokey none */
    uint8_t note, volume, patch, age, flags;    /* flags bit 0: key on */
    uint8_t chip, out;                          /* the chip and its output channel (0-2, 4-6) */
};
struct voice { int16_t bend; uint8_t patch; uint16_t volume; };
struct pcm {                                    /* a chip's DAC stream (the relay's PCM loop) */
    uint32_t hl, start, end;                    /* the byte read next; the sample's start and end pointers */
    uint8_t rate, page, frac, on, done;         /* done: the end pointer's byte is the end too (it holds) */
    uint32_t phase;                             /* master clocks to the next loop */
    uint32_t busy;                              /* master clocks until the chip takes the next write */
    struct { uint8_t port, val; } w[WQ];        /* the writes waiting, in order (the relay's command, the loop's DAC bytes) */
    int w_at, w_n;
    int16_t idle[2];                            /* the chip's last sample: its level while it is not run (the mixer sees no step) */
};

static struct {
    /* the copy of the driver: cartridge limits (check) or all */
    int all, nslot, nfm, npcm, tb;
    uint16_t nokey;
    struct slot slot[NSLOT];
    struct chan ch[NCH];                        /* nfm FM channels, then npcm PCM ones */
    struct voice voice[8 << 5];
    uint8_t att[NCH], patch_tab[NCH];           /* the per-channel tables the relay reads */
    uint16_t freq[NCH];
    uint8_t bits[NCH];                          /* the command buffer: 1 key off, 2 key on, 4 volume, 8 frequency, 16 patch */
    int needs;
    int ham;                                    /* the Rink organ's Genesis, Hammond: the organ tunes' new streams, patch 11 the Hammond */
    int mute;                                   /* the game's chip plays no notes or samples (the copy's are heard) */
    uint16_t divider;
    struct pcm pcm[NPCM];
    /* the chips */
    mdrt_fm *fm[CHIPS];
    mdrt_mix mix[CHIPS];
    unsigned rate;
    uint32_t mclk_acc;
    long active[CHIPS];                         /* the frame each was last playing */
    long frame;
    int32_t fifo[2 * FIFO];                             /* (wide: the chips summed, limited only at the end, native/mixbus.c) */
    int fifo_n;
    /* the game's events, waiting for their frame to be heard */
    struct { long tag; uint8_t kind; uint16_t n; } q[QMAX];
    int nq, overflow;
    long heard;                                 /* the last frame whose events played */
    int synced;
    /* the game's chip: the part's address register */
    uint8_t ym_addr[2];
    /* what was lost (SFXALL_LOG) */
    long n_sfx, n_noslot, n_pcm_refused, n_pcm_cut, n_fm_cut;
    long check_frames, check_bad;
} X;

static SDL_atomic_t want, check, hammond;

/* ---- the Hammond organ's tunes (the ROM's organ mod) ---- */
#define HAM_BASE 0x00E00000u                    /* (the copy's addresses of the new streams: past the cartridge, after its songs) */
#define ORGAN_PATCH 11
#define ECHO_DELAY 18
#define ECHO_CH 6
#define FM_VOICES 5
/* each organ note keys on louder by its pitch (organEcho.js LOUDER_STEPS, steps of 0.75 dB, MIDI note 24-96): the Hammond is
 * quieter to the ear than the bright cartridge patch, more on low notes; all the way (the lowest loud notes clip a little) */
static const uint8_t ham_louder[73] = { 21,20,20,19,18,18,17,17,16,15,15,14,14,13,13,12,12,11,11,10,10,9,9,9,8,8,7,7,7,6,6,6,5,5,5,4,4,4,4,3,3,3,3,3,3,3,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,1 };
static const uint8_t ham_veltab[16] = { 0x1A, 0x18, 0x16, 0x14, 0x12, 0x10, 0x0E, 0x0C, 0x0A, 0x08, 0x06, 0x04, 0x03, 0x02, 0x01, 0x00 };
#define HAM_LOUDEST_ATT 0x00                    /* (full bass, Abdul 2026-12-14) */
static const uint8_t hammond_patch[30] = { 0x06, 0x11, 0x02, 0x53, 0x00, 0x00, 0x00, 0x00, 0x5F, 0x1F, 0x1F, 0x1F, 0x11, 0x1F, 0x80, 0x9F,
                                           0x00, 0x00, 0x00, 0x00, 0xF8, 0x18, 0x08, 0x18, 0x00, 0x00, 0x00, 0x00, 0x2F, 0xD3 };
static struct {
    int built;
    uint8_t *buf;
    uint32_t len, cap;
    uint32_t from[0x48], from_end[0x48], at[0x48];   /* tune $30 + k: its ROM stream (start, end), its new one's offset */
    uint32_t *map[0x48];                            /* the new record each of the ROM stream's records goes to */
    int nmap[0x48];
} H;

static uint8_t sm8(uint32_t a) { return a >= HAM_BASE && a - HAM_BASE < H.len ? H.buf[a - HAM_BASE] : m8(a); }
static uint16_t sm16(uint32_t a) { return (uint16_t)(sm8(a) << 8 | sm8(a + 1)); }
static uint32_t sm32(uint32_t a) { return (uint32_t)sm16(a) << 16 | sm16(a + 2); }

struct hev { int32_t t; uint8_t st, a, b; int8_t pri; int i; int rec; };   /* (rec: the ROM stream's record it was, -1 an echo's) */
struct hnote { int32_t s, e; uint8_t p, v; };

static uint8_t rb(uint32_t a) { return rom_ptr(a & 0xFFFFF)[0]; }
static void put8(uint8_t v)
{
    if (H.len == H.cap) { H.cap = H.cap ? H.cap * 2 : 0x10000; H.buf = realloc(H.buf, H.cap); }
    H.buf[H.len++] = v;
}
static int hev_order(const void *x, const void *y)
{
    const struct hev *a = x, *b = y;
    return a->t != b->t ? (a->t < b->t ? -1 : 1) : a->pri != b->pri ? a->pri - b->pri : a->i - b->i;
}
static int is_on(const struct hev *e) { return (e->st & 0xF0) == 0x90 && e->b > 0; }
static int is_off(const struct hev *e) { return (e->st & 0xF0) == 0x80 || ((e->st & 0xF0) == 0x90 && e->b == 0); }

/* the tune's events plus the kept echo notes, in the order the stream plays them (organEcho.js merge): at the same frame
 * echo key-offs first, the tune's own events in their order, echo key-ons last. out holds n + 1 + 2 * nk; returns its count */
static int ham_merge(const struct hev *ev, int n, const struct hnote *kept, int nk, struct hev *out)
{
    int no = 0;
    for (int i = 0; i < n; i++) out[no++] = ev[i];
    out[no++] = (struct hev){ n ? ev[0].t : 0, 0xC0 | ECHO_CH, ORGAN_PATCH, 0, -1, 0, -1 };
    for (int i = 0; i < nk; i++) {
        if (kept[i].e <= kept[i].s) continue;
        out[no++] = (struct hev){ kept[i].s, 0x90 | ECHO_CH, kept[i].p, kept[i].v, 2, 0, -1 };
        out[no++] = (struct hev){ kept[i].e, 0x80 | ECHO_CH, kept[i].p, 0x40, 0, 0, -1 };
    }
    for (int i = 0; i < no; i++) out[i].i = i;
    qsort(out, (size_t)no, sizeof *out, hev_order);
    return no;
}

/* the driver's FM voice choice (organEcho.js voiceSim; sound94.asm handle_command_00 / handle_command_10 and the ageing):
 * at each frame with events, the tune's own notes (not the echo channel) that hold a voice, sorted. snaps holds no */
struct hsnap { int32_t t; uint8_t n, note[FM_VOICES]; };
static int ham_sim(const struct hev *evs, int no, struct hsnap *snaps)
{
    struct { int on, ch, note, patch, age; } V[FM_VOICES];
    for (int v = 0; v < FM_VOICES; v++) { V[v].on = 0; V[v].ch = -1; V[v].note = -1; V[v].patch = -1; V[v].age = 0; }
    int prog[16];
    for (int c = 0; c < 16; c++) prog[c] = -1;
    int ns = 0;
    int32_t last = no ? evs[0].t : 0;
#define HSNAP(T) do { struct hsnap *q = &snaps[ns++]; q->t = (T); q->n = 0; \
        for (int v = 0; v < FM_VOICES; v++) if (V[v].on && V[v].ch != ECHO_CH) { int x = q->n++; q->note[x] = (uint8_t)V[v].note; \
            while (x && q->note[x - 1] > q->note[x]) { uint8_t y = q->note[x]; q->note[x] = q->note[x - 1]; q->note[x - 1] = y; x--; } } } while (0)
    for (int i = 0; i < no; i++) {
        const struct hev *e = &evs[i];
        if (e->t != last) {
            HSNAP(last);
            int32_t gap = e->t - last;
            for (int v = 0; v < FM_VOICES; v++) V[v].age = V[v].age + gap > 255 ? 255 : V[v].age + gap;
            last = e->t;
        }
        int kind = e->st & 0xF0, ch = e->st & 15;
        if (kind == 0xC0) { prog[ch] = e->a; continue; }
        int patch = prog[ch] < 0 ? 0 : prog[ch];
        if (patch >= 0x60) continue;                         /* (PCM patches play on the PCM channel) */
        if (kind == 0x80 || (kind == 0x90 && e->b == 0)) {
            for (int j = FM_VOICES - 1; j >= 0; j--) if (V[j].on && V[j].ch == ch && V[j].note == e->a) { V[j].on = 0; break; }
            continue;
        }
        if (kind != 0x90) continue;
        int old = FM_VOICES - 1, pick = -1;
        for (int j = FM_VOICES - 2; j >= 0; j--) if (V[j].age >= V[old].age) old = j;
        for (int j = FM_VOICES - 1; j >= 0; j--) {
            if (V[j].on) continue;
            pick = j;
            if (V[j].patch == patch) break;
        }
        /* none off: the oldest, or voice 0 when the oldest has the patch (handle_command_10 .0 keys on a2, voice 0) */
        if (pick < 0) pick = V[old].patch == patch ? 0 : old;
        V[pick].on = 1; V[pick].ch = ch; V[pick].note = e->a; V[pick].patch = patch; V[pick].age = 0;
    }
    if (no) HSNAP(last);
#undef HSNAP
    return ns;
}

/* the first frame where two ham_sim runs differ, or -1 (organEcho.js diverge) */
static int32_t ham_diverge(const struct hsnap *a, int na, const struct hsnap *b, int nb)
{
    int i = 0, j = 0;
    const struct hsnap *ca = NULL, *cb = NULL;
    while (i < na || j < nb) {
        int32_t ta = i < na ? a[i].t : INT32_MAX, tb = j < nb ? b[j].t : INT32_MAX, t = ta < tb ? ta : tb;
        while (i < na && a[i].t == t) ca = &a[i++];
        while (j < nb && b[j].t == t) cb = &b[j++];
        int an = ca ? ca->n : 0, bn = cb ? cb->n : 0;
        if (an != bn || (an && memcmp(ca->note, cb->note, (size_t)an))) return t;
    }
    return -1;
}

/* tune $30 + k's stream with the echo (organEcho.js addEcho and write, step for step) */
static void ham_tune(int k)
{
    uint32_t from = rd32(rom_ptr(SYM_SoundStreamTable + (uint16_t)((0x30 + k) << 2)));
    H.from[k] = from;
    H.at[k] = H.len;
    /* parse: absolute frame times, the filler ($FF) records dropped */
    int n = 0, cap = 64, nrec = 0;
    struct hev *ev = malloc(sizeof *ev * (size_t)cap);
    int32_t t = rb(from), end_delay = 0;
    uint32_t r = from + 1;
    for (;; r += 4, nrec++) {
        uint8_t st = rb(r), a = rb(r + 1), b = rb(r + 2), d = rb(r + 3);
        if (st == 0) break;
        if (st != 0xFF) {
            if (n == cap) { cap *= 2; ev = realloc(ev, sizeof *ev * (size_t)cap); }
            ev[n++] = (struct hev){ t, st, a, b, 1, 0, nrec };
            end_delay = d;                                   /* (endDelayOf: the last real record's delay) */
        }
        t += d;
    }
    H.from_end[k] = r;
    /* the organ's channels: those given patch 11; their notes (a key on again before its key off starts it again) */
    int organ[16] = { 0 };
    for (int i = 0; i < n; i++) if ((ev[i].st & 0xF0) == 0xC0 && ev[i].a == ORGAN_PATCH) organ[ev[i].st & 15] = 1;
    struct hnote *notes = malloc(sizeof *notes * (size_t)(n + 1));
    int nn = 0, open[16][128];
    /* the organ's notes louder by their pitch (organEcho.js louder): the velocity whose attenuation (SetChannelVolume:
     * velocity * $7F / 128 / 8 -> .veltab) is ham_louder steps less, not past HAM_LOUDEST_ATT, never quieter */
    for (int i = 0; i < n; i++) {
        if (!organ[ev[i].st & 15] || !is_on(&ev[i])) continue;
        int note = ev[i].a < 24 ? 24 : ev[i].a > 96 ? 96 : ev[i].a;
        int att = ham_veltab[((ev[i].b * 0x7F) >> 7) >> 3] - ham_louder[note - 24];
        if (att < HAM_LOUDEST_ATT) att = HAM_LOUDEST_ATT;
        int vi = 0;
        while (ham_veltab[vi] > att) vi++;
        int v = vi * 8 + 4 > 127 ? 127 : vi * 8 + 4;
        if (v > ev[i].b) ev[i].b = (uint8_t)v;
    }
    for (int c = 0; c < 16; c++) for (int p = 0; p < 128; p++) open[c][p] = -1;
    for (int i = 0; i < n; i++) {
        int c = ev[i].st & 15, p = ev[i].a & 127;
        if (!organ[c]) continue;
        if (is_on(&ev[i])) open[c][p] = i;
        else if (is_off(&ev[i]) && open[c][p] >= 0) { const struct hev *o = &ev[open[c][p]]; notes[nn++] = (struct hnote){ o->t, ev[i].t, ev[i].a, o->b }; open[c][p] = -1; }
    }
    int32_t last = n ? ev[n - 1].t : 0;
    struct hnote *echo = malloc(sizeof *echo * (size_t)(nn + 1));
    int ne = 0;
    for (int i = 0; i < nn; i++) {
        int v = notes[i].v * 45 / 100;                       /* (Math.floor(v * 0.45)) */
        struct hnote e = { notes[i].s + ECHO_DELAY, notes[i].e + ECHO_DELAY, notes[i].p, (uint8_t)(v < 8 ? 8 : v) };
        if (e.e <= last + ECHO_DELAY * 4) echo[ne++] = e;
    }
    /* the voices, at each note's start and end: an echo only where a voice is free and its pitch not sounding as an echo; a
     * real note starting takes the voice of the oldest echo */
    int32_t *times = malloc(sizeof *times * (size_t)(2 * (nn + ne) + 1));
    int nt = 0;
    for (int i = 0; i < nn; i++) { times[nt++] = notes[i].s; times[nt++] = notes[i].e; }
    for (int i = 0; i < ne; i++) { times[nt++] = echo[i].s; times[nt++] = echo[i].e; }
    for (int i = 1; i < nt; i++) for (int j = i; j > 0 && times[j - 1] > times[j]; j--) { int32_t x = times[j]; times[j] = times[j - 1]; times[j - 1] = x; }
    struct hnote *kept = malloc(sizeof *kept * (size_t)(ne + 1));
    struct hnote **active = malloc(sizeof *active * (size_t)(ne + 1));
    int nk = 0, na = 0;
    for (int ti = 0; ti < nt; ti++) {
        int32_t now = times[ti];
        if (ti && times[ti - 1] == now) continue;
        for (int i = na - 1; i >= 0; i--) if (active[i]->e <= now) { memmove(&active[i], &active[i + 1], sizeof *active * (size_t)(na - 1 - i)); na--; }
        /* (a tune often keys a frame's new notes on before the old ones off: notes ending at a frame where one starts count) */
        int starts = 0, real = 0;
        for (int i = 0; i < nn; i++) starts |= notes[i].s == now;
        for (int i = 0; i < nn; i++) real += notes[i].s <= now && (notes[i].e > now || (notes[i].e == now && starts));
        while (real + na > FM_VOICES && na) {
            for (int i = 1; i < na; i++)                     /* (by start, equal starts in their order: a stable sort) */
                for (int j = i; j > 0 && active[j - 1]->s > active[j]->s; j--) { struct hnote *x = active[j]; active[j] = active[j - 1]; active[j - 1] = x; }
            active[0]->e = now;
            memmove(&active[0], &active[1], sizeof *active * (size_t)(na - 1));
            na--;
        }
        for (int i = 0; i < ne; i++) {
            if (echo[i].s != now || real + na >= FM_VOICES) continue;
            int same = 0;
            for (int j = 0; j < na; j++) same |= active[j]->p == echo[i].p;
            if (same) continue;
            kept[nk] = echo[i];
            active[na++] = &kept[nk++];
        }
    }
    /* then each echo note is checked on the copy of the driver's voice choice: it stays only if the tune's own notes hold
     * voices as on the cartridge, frame by frame; otherwise it ends where it would first change them, or goes */
    struct hev *out = malloc(sizeof *out * (size_t)(n + 1 + 2 * nk));
    struct hsnap *stock = malloc(sizeof *stock * (size_t)(n + 1 + 2 * nk)), *trial = malloc(sizeof *trial * (size_t)(n + 1 + 2 * nk));
    struct hnote *ok = malloc(sizeof *ok * (size_t)(nk + 1));
    int nok = 0;
    int nstock = ham_sim(out, ham_merge(ev, n, NULL, 0, out), stock);
    for (int i = 0; i < nk; i++) {
        if (kept[i].e <= kept[i].s) continue;
        ok[nok] = kept[i];
        int32_t at = ham_diverge(stock, nstock, trial, ham_sim(out, ham_merge(ev, n, ok, nok + 1, out), trial));
        if (at < 0) { nok++; continue; }
        if (at > kept[i].s) {
            ok[nok].e = at;
            if (ham_diverge(stock, nstock, trial, ham_sim(out, ham_merge(ev, n, ok, nok + 1, out), trial)) < 0) nok++;
        }
    }
    /* the stream: the tune's events, a program change to patch 11 on channel 6 at the first, the echo's key ons and offs */
    int no = ham_merge(ev, n, ok, nok, out);
    free(stock); free(trial); free(ok);
    /* write: the first delay, then each record (a delay past 255 frames goes on in filler records), then the end */
    H.map[k] = malloc(sizeof *H.map[k] * (size_t)(nrec + 1));
    H.nmap[k] = nrec + 1;
    for (int i = 0; i <= nrec; i++) H.map[k][i] = UINT32_MAX;
    put8((uint8_t)(no && out[0].t < 255 ? out[0].t : 255));
    uint32_t rec = 0;
    for (int i = 0; i < no; i++) {
        if (out[i].rec >= 0) H.map[k][out[i].rec] = rec;
        int32_t d = i + 1 < no ? out[i + 1].t - out[i].t : end_delay;
        put8(out[i].st); put8(out[i].a & 0x7F); put8(out[i].b & 0x7F);
        rec++;
        while (d > 255) { put8(255); put8(0xFF); put8(0xFF); put8(0xFF); rec++; d -= 255; }
        put8((uint8_t)d);
    }
    put8(0); put8(0xFF); put8(0xFF); put8(0);
    H.map[k][nrec] = rec;                                    /* (the end) */
    for (int i = nrec - 1; i >= 0; i--) if (H.map[k][i] == UINT32_MAX) H.map[k][i] = H.map[k][i + 1];   /* (a filler record: the next real one) */
    free(ev); free(notes); free(echo); free(times); free(kept); free(active); free(out);
}

static void ham_build(void)
{
    if (H.built) return;
    H.built = 1;
    for (int k = 0; k < 0x48; k++) ham_tune(k);
    const char *dir = SDL_getenv("SFXALL_HAMDUMP");          /* (testing: each tune's new stream, as organEcho.js writes it) */
    for (int k = 0; dir && k < 0x48; k++) {
        char path[512];
        snprintf(path, sizeof path, "%s/fmtune_id_%X_cmdstream.bin", dir, 0x30 + k);
        FILE *f = fopen(path, "wb");
        if (!f) continue;
        fwrite(H.buf + H.at[k], 1, (k + 1 < 0x48 ? H.at[k + 1] : H.len) - H.at[k], f);
        fclose(f);
    }
}

/* the new stream of tune n, 0 for any other sound */
static uint32_t ham_stream(uint16_t n) { return n >= 0x30 && n <= 0x77 ? HAM_BASE + H.at[n - 0x30] : 0; }

/* a ROM stream address inside an organ tune (the game's slot, a state loaded) to the same place in its new stream */
static uint32_t ham_place(uint32_t a)
{
    for (int k = 0; k < 0x48; k++) {
        if (a < H.from[k] || a > H.from_end[k]) continue;
        uint32_t i = (a - H.from[k]) / 4;                    /* (the slot points at the delay before record i) */
        if ((int)i >= H.nmap[k]) i = (uint32_t)H.nmap[k] - 1;
        return HAM_BASE + H.at[k] + 4 * H.map[k][i];
    }
    return a;
}

/* FM patch p's bytes, the Hammond's for the organ's patch */
static const uint8_t *patch_of(uint8_t p, uint8_t buf[32])
{
    const uint8_t *r = rom_ptr(SYM_fm_instrument_patches + ((uint32_t)p << 5));
    if (p != ORGAN_PATCH || !X.ham) return r;
    memcpy(buf, r, 32);
    memcpy(buf, hammond_patch, sizeof hammond_patch);
    return buf;
}
static void (*prev_hook)(int ev, uint16_t n);
static int logging;

/* ---- the driver's tables (sound94.asm's, read from the ROM as src/sound.c reads them) ---- */
static uint32_t table_at(uint32_t from, const uint8_t *head, unsigned n, uint32_t *cache)
{
    if (!*cache) *cache = rom_find(from, from + 0x100, head, n);
    return *cache;
}
static const uint8_t *fnum_table(void)
{
    static uint32_t a;
    static const uint8_t head[] = { 0x01, 0x46, 0x01, 0x59, 0x01, 0x6E };
    return rom_ptr(table_at(SYM_UpdateChannelFrequencyAndVolume, head, sizeof head, &a));
}
static const uint8_t *bend_table(void)
{
    static uint32_t a;
    static const uint8_t head[] = { 0x40, 0x00, 0x40, 0x3B, 0x40, 0x76 };
    return rom_ptr(table_at(SYM_UpdateChannelFrequencyAndVolume + 1, head, sizeof head, &a));
}
static const uint8_t *vel_table(void)
{
    static uint32_t a;
    static const uint8_t head[] = { 0x1A, 0x18, 0x16, 0x14, 0x12, 0x10, 0x0E, 0x0C };
    return rom_ptr(table_at(SYM_SetChannelVolume, head, sizeof head, &a));
}
static uint8_t rom8(uint32_t a) { return rom_ptr(a & 0xFFFFF)[0]; }

static uint16_t vkey(uint8_t st, int track) { return (uint16_t)(((st & 0xF) << X.tb) | track); }
static struct voice *voice_of(uint16_t key) { return &X.voice[key & ((8 << X.tb) - 1)]; }
static int track_of(uint16_t key) { return key & ((1 << X.tb) - 1); }
static int slot_of_track(int t) { return X.nslot - 1 - t; }
static int is_pcm(const struct chan *c) { return c >= &X.ch[X.nfm]; }

static int32_t first_song(void) { return (int32_t)rd32(rom_ptr(SYM_SongPointerTable)); }

/* ---- the driver: sound94.asm's routines on the copy's slots and channels ---- */
static void reset_channels(void)
{
    for (int k = 0; k < X.nfm + X.npcm; k++) {
        struct chan *c = &X.ch[k];
        if (k < X.nfm) { c->chip = (uint8_t)(k / FM_PER_CHIP); static const uint8_t outs[5] = { 0, 1, 2, 4, 5 }; c->out = outs[k % FM_PER_CHIP]; }
        else { c->chip = (uint8_t)(k - X.nfm); c->out = 6; }
        c->patch = 0xFF;
        c->key = X.nokey;
        c->note = 0;
        c->flags = 0;
    }
}
/* ClearAllTrackAndSFXSlots */
static void clear_all(void)
{
    for (int i = 0; i < X.nslot; i++) X.slot[i].stream = 0xFFFFFFFF;
    reset_channels();
}

static void stop_pcm(struct chan *c) { struct pcm *p = &X.pcm[c->chip]; p->rate = 0; }

/* ReleaseChannelAndNote */
static void release(struct chan *c)
{
    int on = c->flags & 1;
    c->flags &= (uint8_t)~1;
    if (!on) return;
    if ((int8_t)c->patch >= 0x60) { stop_pcm(c); return; }
    X.bits[c - X.ch] |= 1;
    X.needs = 1;
}

/* SetChannelVolume */
static void set_volume(struct chan *c)
{
    uint16_t v = (uint16_t)((uint16_t)(c->volume * voice_of(c->key)->volume) >> 7);
    if ((int8_t)c->patch < 0x60) {
        X.att[c - X.ch] = vel_table()[v >> 3];
        X.bits[c - X.ch] |= 4;
        X.needs = 1;
        return;
    }
    v = (uint16_t)((v & 0xFF00) | (uint8_t)((uint8_t)v >> 2));
    if ((int16_t)v <= 3) v = 3;
    X.pcm[c->chip].page = (uint8_t)v;
}

/* UpdateChannelFrequencyAndVolume */
static void set_frequency(struct chan *c)
{
    uint32_t oct = m68k_divu(c->note, 12);
    uint16_t octave = (uint16_t)oct;
    uint16_t f = rd16(fnum_table() + 2 * (oct >> 16));
    int16_t bend = voice_of(c->key)->bend;
    if (bend != 0) {
        int16_t range = 0xC;
        if ((int8_t)c->patch < 0x60) range = (int8_t)rom_ptr(SYM_fm_instrument_patches)[(uint16_t)(c->patch << 5) + 0x1E];
        int32_t b = ((int32_t)bend * range) >> 2;
        int16_t idx = (int16_t)((int16_t)b >> 7);
        idx = (int16_t)((idx + 0xC0) * 2);
        uint32_t prod = (uint32_t)f * rd16(bend_table() + idx);
        f = (uint16_t)((prod << 1) >> 16);
    }
    if ((int8_t)c->patch < 0x60) {
        X.freq[c - X.ch] = (uint16_t)(f | octave << 11);
        X.bits[c - X.ch] |= 8;
        X.needs = 1;
        return;
    }
    if (!(c->flags & 1)) return;
    uint16_t shift = (uint16_t)(8 - octave) & 63;
    X.pcm[c->chip].rate = (uint8_t)(shift >= 16 ? 0 : f >> shift);
}

/* a PCM channel's sample from the start (the 68k's $23-$28 and $96 = $29: the relay's restart) */
static void pcm_start(struct chan *c)
{
    const uint8_t *t = rom_ptr(SYM_pcm_sample_table + (uint16_t)(((int8_t)c->patch - 0x60) << 3));
    struct pcm *p = &X.pcm[c->chip];
    p->start = rd32(t) & 0xFFFFFF;
    p->end = rd32(t + 4) & 0xFFFFFF;
    p->hl = p->start;
    p->on = 1;
    p->done = 0;
}

/* handle_command_00: key off the first channel (from the last) playing the key and note that is on */
static void cmd_00(uint32_t e, int track)
{
    uint16_t key = vkey(sm8(e + 1), track);
    uint8_t note = sm8(e + 2);
    for (int k = X.nfm + X.npcm - 1; k >= 0; k--) {
        struct chan *c = &X.ch[k];
        if (c->key == key && c->note == note && (c->flags & 1)) { release(c); return; }
    }
}

/* a PCM channel still sounding: on, and its sample not run out (all sounds: one that has is free) */
static int pcm_busy(const struct chan *c) { return (c->flags & 1) && !(X.all && X.pcm[c->chip].done); }

/* handle_command_10 */
static void cmd_10(uint32_t e, int track)
{
    if (sm8(e + 3) == 0) { cmd_00(e, track); return; }
    uint16_t key = vkey(sm8(e + 1), track);
    uint8_t patch = voice_of(key)->patch;
    if ((int8_t)patch >= 0x60) {                              /* PCM */
        struct chan *c = &X.ch[X.nfm];
        if (X.all) {                                          /* a free one; else the lowest patch (the oldest of those) */
            for (int k = 0; k < X.npcm; k++) {
                struct chan *d = &X.ch[X.nfm + k];
                if (!pcm_busy(d)) { c = d; break; }
                if ((int8_t)d->patch < (int8_t)c->patch || ((int8_t)d->patch == (int8_t)c->patch && d->age > c->age)) c = d;
            }
        }
        int on = pcm_busy(c);
        c->flags |= 1;
        if (on && (int8_t)patch <= (int8_t)c->patch) { X.n_pcm_refused++; if (logging > 1) fprintf(stderr, "sfxall: frame %ld PCM %02X refused (%02X plays)\n", X.frame, patch, c->patch); return; }
        if (on) { X.n_pcm_cut++; if (logging > 1) fprintf(stderr, "sfxall: frame %ld PCM %02X cut by %02X\n", X.frame, c->patch, patch); }
        c->patch = patch;
        c->age = 0;
        c->key = key;
        c->note = sm8(e + 2);
        c->volume = sm8(e + 3);
        pcm_start(c);
        set_volume(c);
        set_frequency(c);
        return;
    }
    struct chan *c, *use;
    int keyon;
    if (!X.all) {                                             /* the 68k's, struct for struct */
        struct chan *oldest = &X.ch[4];
        for (int k = 3; k >= 0; k--) if (!(oldest->age > X.ch[k].age)) oldest = &X.ch[k];
        use = oldest;
        c = &X.ch[5];
        int16_t n = 4;
        for (;;) {
            int free_;
            do { c--; free_ = !(c->flags & 1); } while (!free_ && n-- != 0);
            if (!free_) { keyon = use->patch == patch; X.n_fm_cut++; break; }
            use = c;
            if (use->patch == patch) { keyon = 1; break; }
            if (n-- == 0) { keyon = 0; break; }
        }
    } else {                                                  /* as the 68k: a free channel with the patch, else a free one (the first: the
                                                               * fewest chips run), else the oldest */
        struct chan *same = NULL, *free_ = NULL, *oldest = NULL;
        for (int k = 0; k < X.nfm; k++) {
            struct chan *d = &X.ch[k];
            if (!(d->flags & 1)) {
                if (d->patch == patch && !same) same = d;
                if (!free_) free_ = d;
            } else if (!oldest || d->age > oldest->age) oldest = d;
        }
        use = same ? same : free_ ? free_ : oldest;
        if (!same && !free_) { X.n_fm_cut++; if (logging > 1) fprintf(stderr, "sfxall: frame %ld FM note cut (age %d)\n", X.frame, use->age); }
        c = use;
        keyon = use->patch == patch;
    }
    if (!keyon) {
        c = use;
        c->patch = patch;
        X.patch_tab[c - X.ch] = patch;
        X.bits[c - X.ch] |= 16;
        X.needs = 1;
    }
    c->age = 0;
    c->flags |= 1;
    c->key = key;
    c->note = sm8(e + 2);
    c->volume = sm8(e + 3);
    X.bits[c - X.ch] |= 1 | 2;
    set_volume(c);
    set_frequency(c);
}

/* handle_command_30: controller 7, the volume */
static void cmd_30(uint32_t e, int track)
{
    if (sm8(e + 2) != 7) return;
    uint16_t key = vkey(sm8(e + 1), track);
    struct voice *v = voice_of(key);
    v->volume = (uint16_t)((v->volume & 0xFF00) | sm8(e + 3));
    for (int k = 0; k < X.nfm + X.npcm; k++) if (X.ch[k].key == key) set_volume(&X.ch[k]);
}
/* handle_command_40: the key's patch */
static void cmd_40(uint32_t e, int track) { voice_of(vkey(sm8(e + 1), track))->patch = sm8(e + 2); }
/* handle_command_60: the key's pitch bend */
static void cmd_60(uint32_t e, int track)
{
    uint16_t key = vkey(sm8(e + 1), track);
    voice_of(key)->bend = (int16_t)(sm16(e + 2) - 0x2000);
    for (int k = 0; k < X.nfm + X.npcm; k++) if (X.ch[k].key == key) set_frequency(&X.ch[k]);
}

/* ProcessOneMusicTrack */
static void run_track(struct slot *s, int track)
{
    for (;;) {
        uint16_t delay = (uint16_t)(s->delay - 1);
        s->delay = delay;
        if ((int16_t)delay >= 0) return;
        uint32_t ev;
        for (;;) {
            if ((int32_t)s->stream < 0) return;
            ev = s->stream;
            s->stream = ev + 4;
            s->delay = sm8(ev + 4);
            if (sm8(ev + 1) != 0) break;
            s->stream |= 0xFF000000;
            if ((int16_t)sm16(ev + 2) < 0) return;
            s->stream = sm32(ev + 2);
        }
        switch ((sm8(ev + 1) & 0x70) >> 4) {
        case 0: cmd_00(ev, track); break;
        case 1: cmd_10(ev, track); break;
        case 3: cmd_30(ev, track); break;
        case 4: cmd_40(ev, track); break;
        case 6: cmd_60(ev, track); break;
        default: break;
        }
    }
}

/* ---- the chips: the relay's command ($00D1) for the copy's channels ---- */
/* a register write to a chip, made when the chip is ready for it (render: the relay's own pace) */
static void ym(int chip, int part, uint8_t reg, uint8_t val)
{
    struct pcm *p = &X.pcm[chip];
    if (p->w_n + 2 > WQ) return;
    int at = (p->w_at + p->w_n) % WQ;
    p->w[at].port = (uint8_t)(part * 2); p->w[at].val = reg;
    at = (at + 1) % WQ;
    p->w[at].port = (uint8_t)(part * 2 + 1); p->w[at].val = val;
    p->w_n += 2;
}

/* the track slot of a key: a song the Sega CD disc plays, or a sound the PC's siren or horn plays in place of
 * (segacd.c's and an extension's filter on the game's chip): its notes and samples are kept from the chips */
static int muted(uint16_t key)
{
    if (key == X.nokey) return 0;
    struct slot *s = &X.slot[slot_of_track(track_of(key))];
    if ((int32_t)s->stream >= first_song() && segacd_song_on_cd()) return 1;
    return pcsfx_mutes(s->stream);
}

/* UploadCommandBufferToZ80 and the relay's command: key offs, patches, frequencies, carrier volumes, key ons */
static void flush(void)
{
    if (!X.needs) return;
    X.needs = 0;
    if (!X.fm[0]) { memset(X.bits, 0, sizeof X.bits); return; }
    for (int k = 0; k < X.nfm; k++) if (X.bits[k] & 1) ym(X.ch[k].chip, 0, 0x28, X.ch[k].out);
    for (int k = 0; k < X.nfm; k++) if (X.bits[k] & 16) {
        int part = X.ch[k].out >= 4, n = X.ch[k].out & 3;
        uint8_t pb[32];
        const uint8_t *p = patch_of(X.patch_tab[k], pb);
        uint8_t r = (uint8_t)(0x30 + n);
        for (int i = 0; i < 30; i++) {
            ym(X.ch[k].chip, part, r, p[i]);
            r = (uint8_t)(r + 4);
            if (i == 27) r = (uint8_t)(r + 0x10);
        }
    }
    for (int k = 0; k < X.nfm; k++) if (X.bits[k] & 8) {
        int part = X.ch[k].out >= 4, n = X.ch[k].out & 3;
        ym(X.ch[k].chip, part, (uint8_t)(0xA4 + n), (uint8_t)(X.freq[k] >> 8));
        ym(X.ch[k].chip, part, (uint8_t)(0xA0 + n), (uint8_t)X.freq[k]);
    }
    for (int k = 0; k < X.nfm; k++) if (X.bits[k] & 4) {
        int part = X.ch[k].out >= 4, n = X.ch[k].out & 3;
        uint8_t pb[32];
        uint8_t alg = patch_of(X.patch_tab[k], pb)[0x1C] & 7;
        int carriers = alg < 4 ? 1 : alg < 5 ? 2 : alg < 7 ? 3 : 4;
        for (int i = 0; i < carriers; i++) ym(X.ch[k].chip, part, (uint8_t)(0x4C - 4 * i + n), X.att[k]);
    }
    for (int k = 0; k < X.nfm; k++) if (X.bits[k] & 2) {
        if (!muted(X.ch[k].key)) ym(X.ch[k].chip, 0, 0x28, (uint8_t)(0xF0 + X.ch[k].out));
        X.active[X.ch[k].chip] = X.frame;
    }
    memset(X.bits, 0, sizeof X.bits);
}

/* p_music_vblank's tracks (the pads aside): every slot, the last track first; twice every 6th frame on PAL */
static void tick(void)
{
    for (;;) {
        for (int i = 0; i < X.nslot; i++) run_track(&X.slot[i], X.nslot - 1 - i);
        if (!(g.PALflag[0] & 1)) break;
        if ((int16_t)--X.divider >= 0) break;
        X.divider += 6;
    }
    flush();
    for (int k = 0; k < X.nfm + X.npcm; k++) if (++X.ch[k].age == 0) X.ch[k].age = 0xFF;
}

/* play_sfx_or_music_track (the song's stop_current_song came before, as its own event) */
static void play(uint16_t n)
{
    if (n > 0x7A) return;
    if (n < 0x30) {
        X.n_sfx++;
        if (X.all && segacd_sfx_taken(n)) return;                     /* (the disc's effect plays in its place: segacd.c) */
    }
    int best = 0, track = X.nslot - 1;
    for (int i = 1; i < X.nslot; i++)
        if ((int32_t)X.slot[best].stream > (int32_t)X.slot[i].stream) { best = i; track = X.nslot - 1 - i; }
    struct slot *s = &X.slot[best];
    if ((int32_t)s->stream >= 0) { X.n_noslot++; if (logging > 1) fprintf(stderr, "sfxall: frame %ld sound %02X: no track slot\n", X.frame, n); return; }
    uint32_t stream = rd32(rom_ptr(SYM_SoundStreamTable + (uint16_t)(n << 2)));
    if (X.ham && ham_stream(n)) stream = ham_stream(n);      /* (an organ tune: the Hammond's, with its echo) */
    if (logging > 1 && n >= 0x30) fprintf(stderr, "sfxall: frame %ld song %02X%s\n", X.frame, n, X.ham && ham_stream(n) ? " (Hammond)" : "");
    s->stream = stream;
    s->delay = sm8(stream);
    for (int i = 0; i < 8; i++) {
        struct voice *v = &X.voice[(i << X.tb) | track];
        v->bend = 0;
        v->patch = 0;
        v->volume = 0x7F;
    }
}

/* stop_current_song: d0's high byte (a register the callers leave) puts the 68k's mute elsewhere */
static void stop_song(uint16_t d0)
{
    int32_t first = first_song();
    int i;
    for (i = 0; i < X.nslot; i++) if (first <= (int32_t)X.slot[i].stream) break;
    if (i == X.nslot) return;
    int track = X.nslot - 1 - i;
    X.slot[i].stream = 0xFFFFFFFF;
    for (int k = 0; k < X.nfm + X.npcm; k++) {
        struct chan *c = &X.ch[k];
        if (track_of(c->key) != track) continue;
        release(c);
        if (!(d0 & 0xFF00) && !is_pcm(c)) { X.att[k] = 0x7F; X.bits[k] |= 4; }
        X.needs = 1;
    }
    flush();
}

/* p_turnoff: everything silent */
static void turnoff(void)
{
    clear_all();
    for (int k = 0; k < X.nfm; k++) { X.bits[k] |= 1 | 4; X.att[k] = 0x7F; }
    X.needs = 1;
    flush();
    for (int k = 0; k < X.npcm; k++) X.pcm[k].rate = 0;
}

/* the copy laid out (cartridge limits or all), silent */
static void layout(int all)
{
    memset(X.slot, 0, sizeof X.slot);
    memset(X.ch, 0, sizeof X.ch);
    memset(X.voice, 0, sizeof X.voice);
    memset(X.bits, 0, sizeof X.bits);
    X.all = all;
    X.nslot = all ? NSLOT : 8;
    X.nfm = all ? NFM : 5;
    X.npcm = all ? NPCM : 1;
    X.tb = all ? 5 : 3;
    X.nokey = all ? 0xFFFF : 0xFF;
    turnoff();
}

/* the copy from the game's driver as it is (a state loaded, the row turned on): its slots and voices; the channels
 * start free (the notes sounding go on from their next key on) */
static void sync_from_game(int all, int ham)
{
    layout(all);
    X.ham = ham;
    if (ham) ham_build();
    for (int i = 0; i < 8; i++) {
        int t = 7 - i;
        X.slot[slot_of_track(t)].stream = ham && (int32_t)g.fm_slots[i].stream >= 0 ? ham_place(g.fm_slots[i].stream) : g.fm_slots[i].stream;
        X.slot[slot_of_track(t)].delay = g.fm_slots[i].delay;
        for (int m = 0; m < 8; m++) {
            const struct Voice *v = &g.fm_voices[m << 3 | t];
            struct voice *w = &X.voice[(m << X.tb) | t];
            w->bend = v->bend; w->patch = v->patch; w->volume = v->volume;
        }
    }
    if (!all) {                                               /* (the check: the channels too) */
        for (int k = 0; k < 6; k++) {
            const struct Channel *c = &g.fm_channels[k];
            struct chan *d = &X.ch[k];
            d->key = c->key; d->note = c->note; d->volume = c->volume; d->patch = c->patch; d->age = c->age; d->flags = c->flags;
        }
    }
    X.divider = g.music_tick_divider;
    X.synced = 1;
}

/* SFXALL_CHECK: the copy (cartridge limits) against the game's driver */
static void check_game(void)
{
    char why[128] = "";
    for (int i = 0; i < 8 && !why[0]; i++) {
        const struct slot *s = &X.slot[i];
        if (s->stream != g.fm_slots[i].stream || ((int32_t)s->stream >= 0 && s->delay != g.fm_slots[i].delay))
            snprintf(why, sizeof why, "slot %d: %08X %d, the game's %08X %d", i, s->stream, s->delay, g.fm_slots[i].stream, g.fm_slots[i].delay);
    }
    for (int k = 0; k < 6 && !why[0]; k++) {
        const struct chan *d = &X.ch[k];
        const struct Channel *c = &g.fm_channels[k];
        if (d->key != c->key || d->note != c->note || d->patch != c->patch || d->age != c->age || d->flags != c->flags || (d->flags & 1 && d->volume != c->volume))
            snprintf(why, sizeof why, "channel %d: key %02X note %d patch %02X age %d on %d, the game's %02X %d %02X %d %d", k, d->key, d->note, d->patch,
                     d->age, d->flags, c->key, c->note, c->patch, c->age, c->flags);
    }
    for (int k = 0; k < 64 && !why[0]; k++) {
        const struct voice *v = &X.voice[k];
        const struct Voice *w = &g.fm_voices[k];
        if (v->bend != w->bend || v->patch != w->patch || v->volume != w->volume) snprintf(why, sizeof why, "voice %d", k);
    }
    X.check_frames++;
    if (!why[0]) return;
    if (X.check_bad++ < 10) fprintf(stderr, "sfxall check: frame %ld: %s\n", X.frame, why);
    sync_from_game(0, 0);
}

/* ---- the game's events ---- */
static void event(int ev, uint16_t n)
{
    if (ev != CD_EV_VBLANK && prev_hook) prev_hook(ev, n);
    if (!SDL_AtomicGet(&want) && !SDL_AtomicGet(&hammond) && !SDL_AtomicGet(&check)) return;
    int kind = ev == CD_EV_SFX ? Q_SFX : ev == CD_EV_SONG ? Q_SONG : ev == CD_EV_STOP ? Q_STOP : ev == CD_EV_TURNOFF ? Q_OFF : ev == CD_EV_VBLANK ? Q_TICK : -1;
    if (kind < 0) return;
    if (X.nq == QMAX) { X.overflow = 1; return; }
    X.q[X.nq].tag = native_frames();
    X.q[X.nq].kind = (uint8_t)kind;
    X.q[X.nq].n = kind == Q_SFX ? (uint16_t)(n & 0xFF) : n;
    X.nq++;
}

void sfxall_start(void)
{
    if (cd_event_hook == event) return;
    prev_hook = cd_event_hook;
    cd_event_hook = event;
    const char *l = SDL_getenv("SFXALL_LOG");
    logging = l ? (atoi(l) > 1 ? 2 : 1) : 0;
    if (SDL_getenv("SFXALL_CHECK")) sfxall_set_check(1);
}
void sfxall_set(int on) { SDL_AtomicSet(&want, on ? 1 : 0); }
int sfxall_get(void) { return SDL_AtomicGet(&want); }
void sfxall_set_check(int on) { SDL_AtomicSet(&check, on ? 1 : 0); }
void sfxall_set_hammond(int on) { SDL_AtomicSet(&hammond, on ? 1 : 0); }

/* the game's chip: with all sounds, the notes and the samples are the copy's (the PSG's crowd is the game's) */
uint8_t sfxall_ym(int port, uint8_t v)
{
    if (!X.synced || !X.mute) return v;
    int part = port >> 1;
    if (!(port & 1)) { X.ym_addr[part] = v; return v; }
    if (part == 0 && X.ym_addr[0] == 0x28) return (uint8_t)(v & 0x07);   /* key on: kept off */
    if (part == 0 && X.ym_addr[0] == 0x2A) return 0x80;                   /* a sample byte: the DAC's middle */
    return v;
}

/* ---- the sound ---- */
static void chips_open(unsigned rate)
{
    mdrt_fm *main = native_m ? mdrt_get_fm(native_m) : NULL;
    for (int c = 0; c < CHIPS; c++) {
        if (!X.fm[c]) X.fm[c] = main ? mdrt_fm_new_core(mdrt_fm_core_of(main), mdrt_fm_model(main)) : mdrt_fm_new();
        if (!X.fm[c]) X.fm[c] = mdrt_fm_new();
        mdrt_fm_reset(X.fm[c]);
        X.pcm[c].w_n = X.pcm[c].w_at = 0;
        X.pcm[c].busy = 0;
        ym(c, 0, 0x2B, 0x80);                                 /* the relay's start: the DAC on, the LFO */
        ym(c, 0, 0x22, 0x0C);
        ym(c, 0, 0x2A, 0x80);                                 /* (the DAC's middle until a sample plays: no step for the mixer) */
        mdrt_mix_init(&X.mix[c], rate);
        if (native_m) mdrt_mix_set_clock(&X.mix[c], mdrt_master_clock(native_m));
        X.pcm[c].phase = LOOP_MCLKS;
        int16_t b[2 * 256], o[2 * 256];                        /* (the chip's idle level through the mixer first: no step at the start) */
        for (int k = 0; k < 16; k++) {
            int got = 0;
            for (int i = 0; i < 256 * MDRT_FM_SAMPLE_MCLKS / LOOP_MCLKS && got < 256; i++) {
                struct pcm *p = &X.pcm[c];
                while (p->w_n) { mdrt_fm_write(X.fm[c], p->w[p->w_at].port, p->w[p->w_at].val); p->w_at = (p->w_at + 1) % WQ; p->w_n--; }
                got += mdrt_fm_run(X.fm[c], LOOP_MCLKS, b + 2 * got, 256 - got);
            }
            if (got) { X.pcm[c].idle[0] = b[2 * got - 2]; X.pcm[c].idle[1] = b[2 * got - 1]; }
            mdrt_mix_run(&X.mix[c], b, NULL, got, o);
        }
    }
    X.rate = rate;
    X.mclk_acc = 0;
    X.fifo_n = 0;
}

/* the relay's PCM loop, once: a byte through the volume page to the DAC; a zero byte (the end) goes on at the end pointer */
static void pcm_loop(int chip)
{
    struct pcm *p = &X.pcm[chip];
    if (!p->on || !p->rate) return;                           /* (rate 0, the channel stopped: the same byte again, the DAC holds) */
    uint8_t x = rom8(p->hl);
    int page = p->page < 3 ? 3 : p->page > 0x1F ? 0x1F : p->page;
    int div = 39 - page;                                      /* (p_initialZ80's tables: page $1F divides by 8 ... page 3 by 36) */
    uint8_t a = x ? (uint8_t)((int16_t)m68k_divs((int32_t)(int16_t)((x - 0x80) * 8), (int16_t)div) + 0x80) : 0;
    if (!a) {
        if (p->hl == p->end) p->done = 1;                     /* (the end pointer's byte is the end too: the DAC holds) */
        p->hl = p->end;
        return;
    }
    p->done = 0;
    const struct chan *c = &X.ch[X.nfm + chip];
    ym(chip, 0, 0x2A, muted(c->key) ? 0x80 : a);
    X.active[chip] = X.frame;
    unsigned sum = (unsigned)p->frac + p->rate;
    p->frac = (uint8_t)sum;
    if (sum > 0xFF) p->hl = (p->hl + 1) & 0xFFFFF;
}

/* a chip to run this frame: a note keyed on, a sample streaming, writes waiting, or one in the last 5 s (its release); else it
 * is not run and its last sample stands in (the DAC holds its byte, so that is its level) */
static int chip_live(int c)
{
    if (c >= (X.all ? CHIPS : 1)) return 0;
    if (X.frame - X.active[c] < 300 || X.pcm[c].w_n) return 1;
    for (int k = 0; k < X.nfm; k++) if (X.ch[k].chip == c && (X.ch[k].flags & 1)) return 1;
    return c < X.npcm && X.pcm[c].on && X.pcm[c].rate && !X.pcm[c].done && (X.ch[X.nfm + c].flags & 1);
}

/* a frame of the chips (the frame's master clocks, in whole samples), through their mixers into the FIFO */
static void render(void)
{
    uint32_t frame = native_m ? mdrt_frame_mclks(native_m) : 896040;
    X.mclk_acc += frame;
    int n = (int)(X.mclk_acc / MDRT_FM_SAMPLE_MCLKS);
    X.mclk_acc -= (uint32_t)n * MDRT_FM_SAMPLE_MCLKS;
    if (n > 1100) n = 1100;
    static int16_t buf[2 * 1100], out[2 * 1100];
    static int32_t sum[2 * 1100];
    int made = -1;
    for (int c = 0; c < CHIPS; c++) {
        int live = chip_live(c);
        int got = 0;
        if (live) {
            struct pcm *p = &X.pcm[c];
            uint32_t left = (uint32_t)n * MDRT_FM_SAMPLE_MCLKS;
            while (left) {
                if (!p->busy && p->w_n) {                     /* the next write, once the chip is ready */
                    uint8_t port = p->w[p->w_at].port, val = p->w[p->w_at].val;
                    p->w_at = (p->w_at + 1) % WQ;
                    p->w_n--;
                    mdrt_fm_write(X.fm[c], port, val);
                    p->busy = port & 1 ? BUSY_MCLKS : ADDR_MCLKS;
                    continue;
                }
                if (!p->phase && !p->w_n) { p->phase = LOOP_MCLKS; if (c < X.npcm) pcm_loop(c); continue; }   /* the PCM loop (it waits while the relay sends a command) */
                uint32_t step = left;
                if (p->busy && p->busy < step) step = p->busy;
                if (p->phase && p->phase < step) step = p->phase;
                got += mdrt_fm_run(X.fm[c], step, buf + 2 * got, n - got);
                left -= step;
                p->busy = p->busy > step ? p->busy - step : 0;
                p->phase = p->phase > step ? p->phase - step : 0;
            }
            if (got) { X.pcm[c].idle[0] = buf[2 * got - 2]; X.pcm[c].idle[1] = buf[2 * got - 1]; }
        }
        while (got < n) { buf[2 * got] = X.pcm[c].idle[0]; buf[2 * got + 1] = X.pcm[c].idle[1]; got++; }
        int k = mdrt_mix_run(&X.mix[c], buf, NULL, n, out);
        if (made < 0) { made = k; memset(sum, 0, sizeof sum); }
        for (int i = 0; i < 2 * k && i < 2 * made; i++) sum[i] += out[i];
    }
    for (int i = 0; i < made && X.fifo_n < FIFO; i++, X.fifo_n++)
        for (int ch = 0; ch < 2; ch++) X.fifo[2 * X.fifo_n + ch] = sum[2 * i + ch];
}

/* the events of the frames not heard yet, in the game's order */
static void run_events(void)
{
    long now = native_frames();
    int checking = SDL_AtomicGet(&check);
    int on = SDL_AtomicGet(&want) || SDL_AtomicGet(&hammond) || checking;
    if (!on) { X.nq = 0; X.overflow = 0; X.synced = 0; X.mute = 0; X.heard = now; return; }
    int all = !checking && SDL_AtomicGet(&want), ham = !checking && SDL_AtomicGet(&hammond);   /* (the check: the cartridge's limits, its tunes) */
    X.mute = all || ham;
    if (!X.synced || X.all != all || X.ham != ham || X.overflow || now - 1 < X.heard) {   /* (turned on, a state loaded, or events lost) */
        sync_from_game(all, ham);
        X.nq = 0;
        X.overflow = 0;
        X.heard = now - 1;
        return;
    }
    for (int i = 0; i < X.nq; i++) {
        if (X.q[i].tag <= X.heard) continue;                  /* (a frame played again after a rollback: heard already) */
        switch (X.q[i].kind) {
        case Q_SFX: case Q_SONG: play(X.q[i].n); break;
        case Q_STOP: stop_song(X.q[i].n); break;
        case Q_OFF: turnoff(); break;
        case Q_TICK: tick(); break;
        }
    }
    flush();
    X.nq = 0;
    X.heard = now - 1;
    if (checking) check_game();
}

void sfxall_mix(int32_t *out, int frames, unsigned rate)
{
    X.frame++;
    if (rate && (SDL_AtomicGet(&want) || SDL_AtomicGet(&hammond) || SDL_AtomicGet(&check)) && (!X.fm[0] || X.rate != rate)) { chips_open(rate); X.synced = 0; }
    run_events();
    if (!X.synced || !rate) return;
    render();
    int take = frames < X.fifo_n ? frames : X.fifo_n;
    if (out && !SDL_AtomicGet(&check))
        for (int i = 0; i < take; i++)
            for (int c = 0; c < 2; c++) out[2 * i + c] += X.fifo[2 * i + c];   /* (the wide mix: native/mixbus.c limits it) */
    memmove(X.fifo, X.fifo + 2 * take, (size_t)(X.fifo_n - take) * 2 * sizeof X.fifo[0]);
    X.fifo_n -= take;
    if (X.fifo_n > 2048) X.fifo_n = 0;                         /* (fallen behind: start again) */
}

void sfxall_report(void)
{
    if (!logging) return;
    fprintf(stderr, "sfxall: %s%s: %ld sound effects, %ld with no track slot, %ld PCM samples refused, %ld PCM samples cut, %ld FM notes cut",
            X.all ? "all sounds" : "cartridge limits", X.ham ? ", the Hammond organ" : "", X.n_sfx, X.n_noslot, X.n_pcm_refused, X.n_pcm_cut, X.n_fm_cut);
    if (X.check_frames) fprintf(stderr, "; checked %ld frames against the game's driver, %ld differed", X.check_frames, X.check_bad);
    fprintf(stderr, "\n");
}
