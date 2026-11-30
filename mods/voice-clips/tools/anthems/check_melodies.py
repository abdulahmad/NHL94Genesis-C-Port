#!/usr/bin/env python3
"""Programmatic melody checks.
1) Score check: my transcribed melody (pitch + rhythm) is aligned against the
   melody line extracted from each source score/MIDI (LilyPond -> MIDI for the
   Wikipedia scores). Transposition-invariant semi-global alignment.
2) Render check: the melody-only render (same organ patches) is pitch-tracked
   (Praat autocorrelation) and each note's median f0 is compared with the
   intended MIDI pitch.
"""
import json, os, sys
import mido, numpy as np, parselmouth
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_anthems as M
ROOT = M.ROOT; S = os.path.join(ROOT, "src"); L = os.path.join(S, "lymidi")

SOURCES = {  # (label, file, track or None=all tracks merged skyline)
 "canada": [("en.wikipedia 'O Canada' LilyPond (soprano)", f"{L}/en_canada_score0.mid", 1),
            ("es.wikipedia 'O Canada' LilyPond", f"{L}/es_canada_score0.mid", 1),
            ("Commons 'O Canada.mid' (Denelson83, PD)", f"{S}/ca_commons.mid", 1)],
 "usa": [("Commons '2 Star Spangled Banner.mid' (Hyacinth, PD; modern form)", f"{S}/us_commons.mid", 1),
         ("it.wikipedia Carr 1814 edition LilyPond (older rhythm)", f"{L}/it_usa_score1.mid", 1),
         ("en.wikipedia 'The Anacreontic Song' LilyPond (parent tune)", f"{L}/en_anacreontic_score0.mid", 1)],
 "sweden": [("en.wikipedia 'Du gamla, Du fria' LilyPond", f"{L}/en_sweden_score0_u.mid", 1),
            ("sv.wikipedia 'Du gamla, du fria' LilyPond (in G)", f"{L}/sv_sweden_score0_u.mid", 2)],
 "finland": [("en.wikipedia 'Maamme' LilyPond (Swedish/Finnish text)", f"{L}/en_finland_score0.mid", 1),
             ("pianumero.com letter-note sheet (C major, pitch classes only)", "LETTERS:E A G G C G E G C D E C A D C B C", None)],
 "czechia": [("Commons 'Kde domov můj.mid' (Mormegil, PD; Škroup/Cmíral)", f"{S}/cz_commons.mid", 1)],
 "slovakia": [("sk.wikipedia 'Nad Tatrou sa blýska' LilyPond (voice 1)", f"{L}/sk_slovakia_score0_u.mid", 1)],
 "switzerland": [("Commons 'Trittst im Morgenrot daher.mid' (Rabanus Flavus, PD)", f"{S}/ch_commons.mid", 1)],
 "germany": [("en.wikipedia 'Deutschlandlied' LilyPond", f"{L}/en_germany_score0_u.mid", 1),
             ("fr.wikipedia 'Gott erhalte Franz den Kaiser' LilyPond (Haydn original)", f"{L}/fr_germany_score0_u.mid", 1),
             ("Commons 'Einigkeit und Recht.mid' (Rabanus Flavus, CC0)", f"{S}/de_commons.mid", 1)],
 "france": [("it.wikipedia 'La Marsigliese' LilyPond (modern official form, B-flat)", f"{L}/it_france_score1.mid", 1),
            ("it.wikipedia 'La Marsigliese' LilyPond (older form, C)", f"{L}/it_france_score0.mid", 1),
            ("Commons 'Allons, enfants de la patrie.mid' (Rabanus Flavus, CC0; Strasbourg 1792)", f"{S}/fr_commons.mid", 1)],
 "italy": [("en.wikipedia 'Il Canto degli Italiani' LilyPond (chorus section)", f"{L}/en_italy_score2.mid", 1)],
 "latvia": [],
 "denmark": [("da.wikipedia 'Der er et yndigt land' LilyPond", f"{L}/da_denmark_score0.mid", 1),
             ("en.wikipedia 'Der er et yndigt land' LilyPond", f"{L}/en_denmark_score0.mid", 1),
             ("Commons 'Der er et yndigt land.mid' (CC BY-SA 2.5)", f"{S}/dk_commons.mid", 1)],
}
VISUAL = {
 "canada": "Commons 'O Canada' 1906 sheet music not machine-read.",
 "czechia": "Visually checked against the official score PDF on Commons ('Notový záznam české státní hymny', bars 13-17) - identical.",
 "slovakia": "Visually checked against Annex 5 of Slovak Act 63/1993 (official notation, refrain + 2nd ending) - identical.",
 "switzerland": "Visually checked against 'Schweizerpsalm.svg' (Rettinghaus, E-flat) and 'Swiss Psalm Italian sheet music.jpg' (PD, B-flat) - identical.",
 "sweden": "Visually checked against 'Du gamla, du fria.pdf' (A. Ewaldz SATB, G major) soprano - identical.",
 "italy": "Visually checked against 'Inno Italia ITA2.jpg' (Commons, solfege-labelled melody): same contour; that sheet has one extra repeated note on 'pronti alla' (un-elided syllable).",
 "latvia": "No machine-readable source found. Melody read from 'Latvian Anthem Sheet Music.svg' (Commons, PD, F major) and checked note-for-note against the official Ministry of Culture SATB score (km.gov.lv, B-flat, crotchet = 69) - identical.",
 "usa": "CC0 'The Star Spangled Banner Score, With Lyrics.png' on Commons was rejected: its last line puts 'land' on D instead of B-flat (contradicts all other sources).",
}

def src_notes(path, track):
    if path.startswith("LETTERS:"):
        seq, out, prev = path[8:].split(), [], None
        for l in seq:
            pc = M.PC[l]; cands = [pc + 12*o for o in range(4, 7)]
            p = cands[1] if prev is None else min(cands, key=lambda c: abs(c-prev))
            out.append((len(out), 1.0, p)); prev = p
        return out, True
    f = mido.MidiFile(path); tpb = f.ticks_per_beat; allnotes = []
    for ti, tr in enumerate(f.tracks):
        if track is not None and ti != track: continue
        t = 0; on = {}
        for m in tr:
            t += m.time
            if m.type == "note_on" and m.velocity > 0: on[(m.channel, m.note)] = t
            elif m.type in ("note_off", "note_on") and (m.channel, m.note) in on:
                s = on.pop((m.channel, m.note)); allnotes.append((s/tpb, (t-s)/tpb, m.note))
    allnotes.sort()
    sky = []
    for s, d, p in allnotes:  # skyline: keep note if nothing higher is sounding/started with it
        if any((s2 <= s + 1e-6 and s2 + d2 > s + 1e-6 and p2 > p) for s2, d2, p2 in allnotes): continue
        sky.append((s, d, p))
    # remove duplicates at same onset (keep highest)
    out = []
    for n in sky:
        if out and abs(out[-1][0]-n[0]) < 1e-6: out[-1] = max(out[-1], n, key=lambda x: x[2])
        else: out.append(n)
    return out, False

def align(mine, src, pc_only=False):
    """semi-global alignment, all transpositions; returns best (cost, trans, start, ops)"""
    best = None
    mp = [p for _, _, p in mine]
    sp = [p for _, _, p in src]
    for tr in range(-24, 25):
        a = [p + tr for p in mp]
        n, m = len(a), len(sp)
        D = np.zeros((n+1, m+1)); D[1:, 0] = np.arange(1, n+1)
        for i in range(1, n+1):
            for j in range(1, m+1):
                eq = (a[i-1] % 12 == sp[j-1] % 12) if pc_only else (a[i-1] == sp[j-1])
                D[i, j] = min(D[i-1, j-1] + (0 if eq else 1), D[i-1, j] + 1, D[i, j-1] + 1)
        j = int(np.argmin(D[n])); c = D[n, j]
        if best is None or c < best[0] or (c == best[0] and abs(tr) < abs(best[1])):
            # traceback
            i, jj, ops = n, j, []
            while i > 0:
                eq = (a[i-1] % 12 == sp[jj-1] % 12) if (pc_only and jj > 0) else (jj > 0 and a[i-1] == sp[jj-1])
                if jj > 0 and D[i, jj] == D[i-1, jj-1] + (0 if eq else 1):
                    ops.append(("=" if eq else "sub", i-1, jj-1)); i -= 1; jj -= 1
                elif D[i, jj] == D[i-1, jj] + 1: ops.append(("del", i-1, None)); i -= 1
                else: ops.append(("ins", None, jj-1)); jj -= 1
            best = (c, tr, jj, ops[::-1])
    return best

def rhythm_dev(mine, src, ops):
    pairs = [(mine[i], src[j]) for o, i, j in ops if o == "="]
    if len(pairs) < 3: return None
    # compare inter-onset intervals of consecutive matched notes, scaled by best ratio
    io_m = np.diff([p[0][0] for p in pairs]); io_s = np.diff([p[1][0] for p in pairs])
    ok = io_s > 0
    if ok.sum() < 2: return None
    k = np.median(io_m[ok]/io_s[ok])
    dev = np.abs(io_m[ok] - k*io_s[ok])
    return float(k), float(dev.max()), int((dev > 0.13).sum())

def flute_render(key):
    src = os.path.join(ROOT, "work", key + "_melody.mid"); dst = os.path.join(ROOT, "work", key + "_melody_flute.mid")
    f = mido.MidiFile(src)
    for tr in f.tracks:
        for m in tr:
            if m.type == "program_change": m.program = 73
    f.save(dst); wav = dst.replace(".mid", ".wav"); M.render(dst, wav); return wav
def render_check(key, info, wav=None):
    snd = parselmouth.Sound(wav or os.path.join(ROOT, "work", key + "_melody_raw.wav"))
    pitch = snd.to_pitch_ac(time_step=0.005, pitch_floor=120, pitch_ceiling=1200)
    t = pitch.xs(); f = pitch.selected_array["frequency"]
    res = []
    for s0, s1, p in info["note_onsets_s"]:
        a, b = s0 + 0.35*(s1-s0), s0 + 0.85*(s1-s0)
        sel = f[(t >= a) & (t <= b) & (f > 0)]
        if len(sel) == 0: res.append((p, None)); continue
        mm = 69 + 12*np.log2(np.median(sel)/440.0); res.append((p, float(mm)))
    return res

def main():
    info = json.load(open(os.path.join(ROOT, "work", "render_info.json")))
    report = {}; md = ["# Melody check (programmatic)\n",
        "Score check = my transcription aligned against each source melody (transposition-invariant, semi-global edit distance over pitches; "
        "rhythm = max inter-onset deviation in beats after tempo scaling). Render check = the melody-only MIDI rendered with FluidSynth (flute patch for absolute pitch, "
        "plus the real organ patch folded to pitch class), pitch-tracked with Praat; median f0 per note vs intended pitch.\n"]
    for a in M.ANTHEMS:
        k = a["key"]; mine = [(t, d, p) for t, d, p in M.parse_seq(a["mel"], "mel")[0] if p is not None]
        md.append(f"\n## {a['name']}\n\nBars: {a['bars']}  \nLyric: {a['lyric']}  \nMy melody ({len(mine)} notes): "
                  + " ".join(M.name(p) for _, _, p in mine) + "\n")
        for label, path, tr in SOURCES[k]:
            src, pco = src_notes(path, tr)
            c, trans, start, ops = align(mine, src, pc_only=pco)
            subs = [(M.name(mine[i][2]), M.name(src[j][2]-trans)) for o, i, j in ops if o == "sub"]
            dels = [M.name(mine[i][2]) for o, i, j in ops if o == "del"]
            ins = [M.name(src[j][2]-trans) for o, i, j in ops if o == "ins"]
            rd = None if pco else rhythm_dev(mine, src, ops)
            line = (f"- **{label}**: pitch edit distance **{int(c)}** / {len(mine)} notes; source is transposed {(-trans):+d} semitones from mine")
            if subs: line += f"; substitutions (mine->source) {subs}"
            if dels: line += f"; notes not in source {dels}"
            if ins: line += f"; extra source notes {ins}"
            if rd: line += f"; rhythm: max onset deviation {rd[1]:.2f} beat, {rd[2]} onsets differ >0.13 beat"
            md.append(line)
            report.setdefault(k, []).append(dict(src=label, dist=int(c), trans=-trans, subs=subs, dels=dels, ins=ins, rhythm=rd))
        if k in VISUAL: md.append(f"- Visual: {VISUAL[k]}")
        rc = render_check(k, info[k], flute_render(k))
        errs = [(M.name(p), None if m is None else round(m - p, 2)) for p, m in rc if m is None or abs(m - p) > 0.5]
        ro = render_check(k, info[k])
        oerr = [(M.name(p), None if m is None else round(m - p, 2)) for p, m in ro
                if m is None or abs(((m - p + 6) % 12) - 6) > 0.5]
        md.append(f"- Render check (melody-only render, flute patch, absolute pitch): {len(rc)-len(errs)}/{len(rc)} notes within ±0.5 semitone"
                  + (f"; problems: {errs}" if errs else "")
                  + f". Organ-patch render (octave-folded, the GM church organ has a 16' rank): {len(ro)-len(oerr)}/{len(ro)} correct pitch class"
                  + (f"; problems: {oerr}" if oerr else ""))
        report.setdefault(k, []).append(dict(render_ok=len(rc)-len(errs), render_n=len(rc), render_errs=errs))
        print(k, [(r.get("dist"), r.get("trans")) for r in report[k] if "dist" in r], "render", len(rc)-len(errs), "/", len(rc), errs[:5])
    open(os.path.join(ROOT, "CHECK.md"), "w").write("\n".join(md) + "\n")
    json.dump(report, open(os.path.join(ROOT, "work", "check.json"), "w"), indent=1, ensure_ascii=False)

if __name__ == "__main__":
    main()
