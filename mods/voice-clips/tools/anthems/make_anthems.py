#!/usr/bin/env python3
"""Generate instrumental organ endings of 12 national anthems.

Melodies are transcribed by hand from public-domain scores (see SOURCES.md).
Harmonies are original, written for this project as chord symbols and voiced
automatically into 4 parts (smooth voice leading, no parallel 5ths/8ves).
Rendering: FluidSynth + FluidR3_GM.sf2 (MIT licence), Church Organ + Drawbar
Organ melody layer + pedal octave, sox reverb, -16 LUFS, 44.1 kHz.
"""
import itertools, json, math, os, re, subprocess, sys
import mido, numpy as np, soundfile as sf, pyloudnorm as pyln

ROOT = os.path.dirname(os.path.abspath(__file__))
SF2 = "/usr/share/sounds/sf2/FluidR3_GM.sf2"
SR = 44100
LUFS = -16.0

# ---------------------------------------------------------------- anthems
# melody: "Pitch:beats" (beats = quarter notes), r = rest.  chords: "Sym:beats".
ANTHEMS = [
 dict(key="canada", name="Canada - O Canada", tempo=96, rit=(4, 0.85), hold=0.0,
      bars="last 4 bars (final line), pickup-free start on 'O'",
      lyric="O Canada, we stand on guard for thee (final)",
      mel="C5:2 F5:1.5 F5:0.5 | D5:1 Bb4:1 A4:1 G4:1 | C5:2 E4:2 | F4:4",
      chords="F:2 F/A:2 | Bb:1 Gm:1 Dm:1 C7:1 | F/C:2 C7:2 | F:4"),
 dict(key="usa", name="United States - The Star-Spangled Banner", tempo=84, rit=(3, 0.8), hold=0.0,
      fermata=[(4.0, 6.0, 1.6)],
      bars="last 4 bars + 2-eighth pickup (fermata on 'free')",
      lyric="O'er the land of the free and the home of the brave",
      mel="F4:0.5 F4:0.5 | Bb4:1.5 C5:0.5 D5:0.5 Eb5:0.5 | F5:2 Bb4:0.5 C5:0.5 | D5:1.5 Eb5:0.5 C5:1 | Bb4:2",
      chords="F7:1 | Bb:1 Bb/D:1 Eb:1 | Bb:2 Gm:1 | Bb/F:2 F7:1 | Bb:2"),
 dict(key="sweden", name="Sweden - Du gamla, Du fria", tempo=88, rit=(3, 0.85), hold=0.0,
      bars="last 4 bars + pickup (the closing line and its repeat)",
      lyric="Din sol, din himmel, dina ängder gröna. (x2)",
      mel="F4:0.5 | Bb4:0.75 A4:0.25 Bb4:0.5 C5:0.5 D5:0.5 Bb4:0.5 Eb5:0.5 D5:0.5 | C5:2 Bb4:1 r:0.5 F4:0.5 | "
          "Bb4:0.75 A4:0.25 Bb4:0.5 C5:0.5 D5:0.5 Bb4:0.5 Eb5:0.5 D5:0.5 | C5:2 Bb4:2",
      chords="F7:0.5 | Bb:2 Gm:1 Eb:1 | F:1 F7:1 Bb:1.5 F7:0.5 | Bb:1 Bb/D:1 Gm:1 Eb:1 | F:1 F7:1 Bb:2"),
 dict(key="finland", name="Finland - Maamme / Vårt land", tempo=76, rit=(3, 0.75), hold=1.0,
      bars="last 3 bars + 4 (final two lines, from the eighth-note pickup)",
      lyric="kuin kotimaa tää pohjoinen, maa kallis isien (Sw: Mer älskad än vår bygd i nord, än våra fäders jord)",
      mel="E4:0.5 | A4:0.75 E4:0.25 C#4:0.5 E4:0.5 A4:0.5 B4:0.5 | C#5:2 A4:1 | F#4:0.75 B4:0.25 A4:1 G#4:1 | A4:2",
      chords="E7:0.5 | A:1 A/C#:1 D:1 | A:2 F#m:1 | Bm:1 A/E:1 E7:1 | A:2"),
 dict(key="czechia", name="Czechia - Kde domov můj", tempo=90, rit=(3, 0.85), hold=0.0,
      bars="bars 13(beat 4)-17 of the official score (final line)",
      lyric="země česká domov můj, země česká domov můj",
      mel="C#5:0.5 C#5:0.5 | C#5:0.5 B4:0.5 B4:2 A4:0.5 B4:0.5 | G#4:1 E5:2 D#5:0.5 C#5:0.5 | C#5:1 B4:2 F#4:0.5 G#4:0.5 | E4:2",
      chords="A:1 | A:1 E:1 E/G#:1 B7:1 | E:1 C#m:2 B/D#:1 | F#m:1 E/B:2 B7:1 | E:2"),
 dict(key="slovakia", name="Slovakia - Nad Tatrou sa blýska", tempo=88, rit=(3, 0.75), hold=1.5,
      bars="refrain bars 9-12 + 2nd ending (last pass), fermata on final note",
      lyric="ale blesky hromu vzbudzujú ho k tomu, aby sa prebralo (2nd stanza; = 'Zastavme ich, bratia... Slováci ožijú')",
      mel="D5:0.5 D5:0.5 D5:1 | C5:1 C5:0.5 C5:0.5 | C5:0.5 D5:0.5 C5:1 | Bb4:1 Bb4:0.5 Bb4:0.5 | A4:0.5 Bb4:0.5 C5:0.5 Bb4:0.5 | A4:1 G4:1",
      chords="Bb:2 | F:2 | F:1 F7:1 | Bb:1 Gm:1 | F:1 Cm7:1 | D:1 Gm:1"),
 dict(key="switzerland", name="Switzerland - Swiss Psalm", tempo=74, rit=(3, 0.85), hold=0.0,
      bars="last 4 bars",
      lyric="Gott, den Herrn, im hehren Vaterland (It: al'Elvezia serba ognor)",
      mel="D5:1.5 D5:0.5 Eb5:0.5 C5:0.5 | Bb4:2 Bb4:1 | Bb4:1 A4:0.5 G4:0.5 A4:1 | Bb4:3",
      chords="Bb:1 Gm:1 Cm:1 | Bb/D:2 Eb:1 | Bb/F:1 F7:2 | Bb:3"),
 dict(key="germany", name="Germany - Das Lied der Deutschen (3rd stanza)", tempo=92, rit=(3, 0.85), hold=0.0,
      bars="last 4 bars + half-bar pickup (final repeat)",
      lyric="Blüh im Glanze dieses Glückes, blühe, deutsches Vaterland!",
      mel="Eb5:1.5 D5:0.5 | D5:0.5 C5:0.5 Bb4:1 C5:1.5 Bb4:0.5 | Bb4:0.5 Ab4:0.5 G4:1 F4:1.5 G4:0.25 Ab4:0.25 | "
          "Bb4:0.5 C5:0.5 Ab4:0.5 F4:0.5 Eb4:1 G4:0.5 F4:0.5 | Eb4:2",
      chords="Eb:2 | Bb/D:1 Eb:1 Ab:2 | Eb:1 Cm:1 Bb:1 Bb7:1 | Eb/G:1 Fm/Ab:1 Eb/Bb:1 Bb7:1 | Eb:2"),
 dict(key="france", name="France - La Marseillaise", tempo=112, rit=(4, 0.82), hold=0.0,
      bars="last 5 bars + pickup (from the second 'marchons')",
      lyric="...marchons! Qu'un sang impur abreuve nos sillons!",
      mel="Bb4:1 | D5:2 r:2 | Eb5:2 F5:1 G5:1 | C5:3 G5:0.75 F5:0.25 | F5:2.75 D5:0.25 Eb5:0.75 C5:0.25 | Bb4:2",
      chords="Bb:1 | Bb:2 Bb/D:2 | Eb:2 Bb/D:1 Gm:1 | Cm:3 Eb:1 | Bb/F:3 F7:1 | Bb:2"),
 dict(key="italy", name="Italy - Il Canto degli Italiani", tempo=104, accel=1.08, rit=(1, 0.8), hold=2.0,
      bars="last 4 bars + pickup (second 'Stringiamci a coorte' to the end)",
      lyric="Stringiamci a coorte, siam pronti alla morte, siam pronti alla morte, l'Italia chiamò!",
      mel="G4:0.25 | G4:1 G4:0.75 F4:0.25 | Ab4:1 G4:0.5 r:0.25 Bb4:0.25 Bb4:1 A4:0.75 Bb4:0.25 | "
          "D5:1 C5:0.5 r:0.25 C5:0.25 C5:0.75 D5:0.25 Eb5:0.75 F5:0.25 | G5:1 G5:0.75 G5:0.25 F5:1 F5:0.75 F5:0.25 | Eb5:0.5",
      chords="Cm:1.25 G7:1 | Fm:1 Cm:1 Bb/D:1 F7:1 | Bb:1 F:1 Fm7:1 Ab:1 | Eb/Bb:2 Bb7:2 | Eb:0.5"),
 dict(key="latvia", name="Latvia - Dievs, svētī Latviju!", tempo=88, rit=(4, 0.85), hold=0.0,
      bars="bars 14-15 + 2nd ending (last 4 bars)",
      lyric="laid mums tur laimē diet, mūs' Latvijā!",
      mel="Eb5:2 Eb5:1 G5:1 | F5:1.5 Eb5:0.5 D5:1 D5:1 | D5:2 C5:2 | Bb4:4",
      chords="Eb:2 Cm:1 Eb/G:1 | F7/A:2 Bb:1 Gm:1 | Bb/F:2 F7:2 | Bb:4"),
 dict(key="denmark", name="Denmark - Der er et yndigt land", tempo=88, rit=(3, 0.85), hold=0.0,
      bars="last 4 bars + eighth pickup",
      lyric="sin top i bølgen blå, sin top i bølgen blå",
      mel="A4:0.5 | A4:1 G#4:1 G4:1 F#4:1 | B4:1 D5:1.5 D5:0.5 C#5:0.75 B4:0.25 | B4:1 A4:2 C#4:1 | D4:2",
      chords="A7:0.5 | D:1 E7/D:1 A7/C#:1 Bm:1 | G:1 G:1 E7/G#:1 A7:1 | G:1 D/A:2 A7:1 | D:2"),
]

# ---------------------------------------------------------------- music helpers
PC = {"C":0,"D":2,"E":4,"F":5,"G":7,"A":9,"B":11}
def pname2midi(p):
    m = re.fullmatch(r"([A-G])([#b]?)(-?\d)", p)
    n = PC[m.group(1)] + {"#":1,"b":-1,"":0}[m.group(2)]
    return n + 12*(int(m.group(3))+1)
def pcname(p):
    m = re.fullmatch(r"([A-G])([#b]?)", p); return (PC[m.group(1)] + {"#":1,"b":-1,"":0}[m.group(2)]) % 12
QUAL = {"":[0,4,7], "m":[0,3,7], "7":[0,4,7,10], "m7":[0,3,7,10], "maj7":[0,4,7,11], "dim":[0,3,6]}
def parse_chord(sym):
    main, _, bass = sym.partition("/")
    m = re.fullmatch(r"([A-G][#b]?)(m7|maj7|m|7|dim)?", main)
    root = pcname(m.group(1)); q = m.group(2) or ""
    pcs = [(root+i) % 12 for i in QUAL[q]]
    return dict(sym=sym, root=root, pcs=pcs, third=pcs[1], seventh=(pcs[3] if len(pcs) > 3 else None),
                bass=pcname(bass) if bass else root)
def parse_seq(s, kind):
    out, t = [], 0.0
    for tok in s.replace("|", " ").split():
        a, d = tok.rsplit(":", 1); d = float(d)
        out.append((t, d, None if a == "r" else (pname2midi(a) if kind == "mel" else parse_chord(a))))
        t += d
    return out, t
def name(m):
    return ["C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"][m % 12] + str(m//12 - 1)

# ---------------------------------------------------------------- voicing (DP)
RANGES = dict(B=(36, 60), T=(48, 67), A=(55, 74))
def candidates(ch, s):
    res = []
    for b in range(RANGES["B"][0], RANGES["B"][1]+1):
        if b % 12 != ch["bass"]: continue
        for t in range(max(RANGES["T"][0], b+3), RANGES["T"][1]+1):
            if t % 12 not in ch["pcs"] or t - b > 19: continue
            for a in range(max(RANGES["A"][0], t+1), min(RANGES["A"][1], s-1 if s > 58 else s)+1):
                if a % 12 not in ch["pcs"] or a - t > 12 or s - a > 12: continue
                pcs = [x % 12 for x in (s, a, t, b)]
                if ch["root"] not in pcs or ch["third"] not in pcs: continue
                cost = 0.0
                if ch["seventh"] is not None and ch["seventh"] not in pcs: cost += 3
                if pcs.count(ch["third"]) > 1 and ch["bass"] != ch["third"]: cost += 2
                if ch["seventh"] is not None and pcs.count(ch["seventh"]) > 1: cost += 4
                if len(set(pcs)) < 3: cost += 3
                cost += abs(b - 46) * 0.08 + abs(t - 57) * 0.05 + abs(a - 64) * 0.03
                res.append(((b, t, a), cost))
    return res
def trans_cost(p, q, sp, sq):
    (b1, t1, a1), (b2, t2, a2) = p, q
    c = abs(a2-a1) + abs(t2-t1) + 0.5*abs(b2-b1)
    v1, v2 = (sp, a1, t1, b1), (sq, a2, t2, b2)
    for i, j in itertools.combinations(range(4), 2):
        if v1[i] == v2[i] and v1[j] == v2[j]: continue
        i1, i2 = (v1[i]-v1[j]) % 12, (v2[i]-v2[j]) % 12
        if i1 == i2 and i1 in (0, 7) and (v2[i]-v1[i])*(v2[j]-v1[j]) > 0: c += 25
    if a2 > sp and a1 < sp: c += 2
    return c
def voice(mel, chords):
    def sop_at(t):
        cur = None
        for (st, d, p) in mel:
            if p is not None and st <= t + 1e-9: cur = p
        return cur
    states = []
    for (t, d, ch) in chords:
        s = sop_at(t)
        states.append((s, candidates(ch, s)))
    best = [{c: (cost, None) for c, cost in states[0][1]}]
    for k in range(1, len(states)):
        s0, s1 = states[k-1][0], states[k][0]; layer = {}
        for c, cost in states[k][1]:
            bp = min(best[-1].items(), key=lambda kv: kv[1][0] + trans_cost(kv[0], c, s0, s1))
            layer[c] = (bp[1][0] + trans_cost(bp[0], c, s0, s1) + cost, bp[0])
        best.append(layer)
    c = min(best[-1], key=lambda k: best[-1][k][0]); path = [c]
    for k in range(len(best)-1, 0, -1):
        c = best[k][c][1]; path.append(c)
    return path[::-1]

# ---------------------------------------------------------------- time map
def make_timemap(a, total):
    T0 = a["tempo"]; accel = a.get("accel", 1.0); rb, rf = a.get("rit", (0, 1.0))
    ferm = a.get("fermata", [])
    step = 1/96.0; bs = np.arange(0, total + a["hold"] + 4, step)
    tempo = T0 * (1 + (accel-1) * np.clip(bs/total, 0, 1))
    if rb:
        x = np.clip((bs - (total - rb)) / rb, 0, 1); tempo = tempo * (1 - (1-rf) * x)
    for (b0, b1, f) in ferm:
        tempo = np.where((bs >= b0) & (bs < b1), tempo / f, tempo)
    secs = np.concatenate([[0], np.cumsum(60.0/tempo*step)])[:-1]
    return lambda b: float(np.interp(b, bs, secs))

# ---------------------------------------------------------------- MIDI build
def build_midi(a, path, melody_only=False):
    mel, total = parse_seq(a["mel"], "mel"); chords, ctot = parse_seq(a["chords"], "chord")
    assert abs(total-ctot) < 1e-6, (a["key"], total, ctot)
    hold = a["hold"]; tm = make_timemap(a, total)
    path_v = voice(mel, chords)
    notes = []  # (start_s, end_s, ch, pitch, vel)
    # melody (soprano)
    for i, (st, d, p) in enumerate(mel):
        if p is None: continue
        end_b = st + d + (hold if i == len(mel)-1 else 0)
        s0, s1 = tm(st), tm(end_b)
        nxt = next((m for m in mel[i+1:]), None)
        gap = 0.05 if (nxt and nxt[2] == p) else 0.012
        if i == len(mel)-1: gap = 0
        notes.append((s0, max(s0+0.05, s1-gap), 0, p, 92))     # church organ
        notes.append((s0, max(s0+0.05, s1-gap), 2, p, 80))     # drawbar melody layer
    if not melody_only:
        for vi, vname in enumerate(["B", "T", "A"]):
            seq = [(t, d, v[vi]) for (t, d, _), v in zip(chords, path_v)]
            merged = []
            for t, d, p in seq:
                if merged and merged[-1][2] == p: merged[-1][1] += d
                else: merged.append([t, d, p])
            for k, (t, d, p) in enumerate(merged):
                last = k == len(merged)-1
                s0, s1 = tm(t), tm(t + d + (hold if last else 0))
                s1 = s1 if last else s1 - 0.012
                notes.append((s0, s1, 0, p, 84))
                if vname == "B":
                    notes.append((s0, s1, 1, p-12, 84))       # pedal 16' octave
    mid = mido.MidiFile(ticks_per_beat=480); tr = mido.MidiTrack(); mid.tracks.append(tr)
    tr.append(mido.MetaMessage("set_tempo", tempo=500000))  # 120 bpm -> 960 ticks/s
    for ch, prog in ((0, 19), (1, 19), (2, 16)):
        tr.append(mido.Message("program_change", channel=ch, program=prog))
        tr.append(mido.Message("control_change", channel=ch, control=7, value={0:100,1:88,2:70}[ch]))
        tr.append(mido.Message("control_change", channel=ch, control=91, value=0))
        tr.append(mido.Message("control_change", channel=ch, control=93, value=0))
    ev = []
    for s0, s1, ch, p, v in notes:
        ev.append((round(s0*960), 1, mido.Message("note_on", channel=ch, note=p, velocity=v)))
        ev.append((round(s1*960), 0, mido.Message("note_off", channel=ch, note=p, velocity=0)))
    ev.sort(key=lambda e: (e[0], e[1])); last = 0
    for tk, _, m in ev:
        m.time = tk - last; last = tk; tr.append(m)
    tr.append(mido.MetaMessage("end_of_track", time=0))
    mid.save(path)
    end_s = max(n[1] for n in notes)
    return dict(mel=mel, chords=chords, voicing=path_v, end_s=end_s, tm=tm, total=total)

# ---------------------------------------------------------------- audio
def render(mid, wav):
    subprocess.run(["fluidsynth", "-ni", "-q", "-g", "0.5", "-r", str(SR),
                    "-o", "synth.reverb.active=0", "-o", "synth.chorus.active=0",
                    "-F", wav, SF2, mid], check=True, stdout=subprocess.DEVNULL)
def post(raw, out, end_s, tail=1.3):
    tmp = out + ".rev.wav"
    subprocess.run(["sox", raw, tmp, "pad", "0", "3", "reverb", "38", "45", "90", "80", "18", "-3"], check=True)
    x, sr = sf.read(tmp); os.remove(tmp)
    if x.ndim == 1: x = np.stack([x, x], 1)
    # trim leading silence (onset) and cut tail
    env = np.abs(x).max(1); thr = env.max() * 10**(-50/20)
    start = max(0, int(np.argmax(env > thr)) - int(0.005*sr))
    stop = min(len(x), int((end_s + tail) * sr))
    y = x[start:stop].copy(); n = len(y)
    fi = int(0.03*sr); y[:fi] *= np.linspace(0, 1, fi)[:, None]
    fo = int(0.7*sr); y[-fo:] *= (np.cos(np.linspace(0, np.pi, fo))*0.5+0.5)[:, None]**1.5
    meter = pyln.Meter(sr); L = meter.integrated_loudness(y)
    y = y * 10**((LUFS - L)/20)
    pk = np.abs(y).max()
    if pk > 10**(-1/20):  # simple peak safety (should not trigger)
        y = y / pk * 10**(-1/20)
    sf.write(out, y.astype(np.float32), sr, subtype="PCM_16")
    return dict(dur=n/sr, lufs=meter.integrated_loudness(y), peak_db=20*np.log10(np.abs(y).max()))
def mp3(wav, mp3p):
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", wav, "-codec:a", "libmp3lame", "-b:a", "192k", mp3p], check=True)

# ---------------------------------------------------------------- main
def main():
    os.makedirs(os.path.join(ROOT, "midi"), exist_ok=True)
    os.makedirs(os.path.join(ROOT, "work"), exist_ok=True)
    info = {}
    for a in ANTHEMS:
        k = a["key"]; midp = os.path.join(ROOT, "midi", k + ".mid")
        r = build_midi(a, midp)
        build_midi(a, os.path.join(ROOT, "work", k + "_melody.mid"), melody_only=True)
        raw = os.path.join(ROOT, "work", k + "_raw.wav"); render(midp, raw)
        st = post(raw, os.path.join(ROOT, k + ".wav"), r["end_s"])
        mp3(os.path.join(ROOT, k + ".wav"), os.path.join(ROOT, k + ".mp3"))
        rawm = os.path.join(ROOT, "work", k + "_melody_raw.wav")
        render(os.path.join(ROOT, "work", k + "_melody.mid"), rawm)
        info[k] = dict(name=a["name"], dur=round(st["dur"], 2), lufs=round(st["lufs"], 2), peak_db=round(st["peak_db"], 2),
                       tempo=a["tempo"], bars=a["bars"], lyric=a["lyric"],
                       melody=[(round(t, 3), round(d, 3), name(p) if p else "r") for t, d, p in r["mel"]],
                       voicing=[(c["sym"], [name(x) for x in v]) for (_, _, c), v in zip(r["chords"], r["voicing"])],
                       note_onsets_s=[(round(r["tm"](t), 3), round(r["tm"](t+d), 3), p) for t, d, p in r["mel"] if p])
        print(f"{k:12s} {st['dur']:5.2f}s  LUFS {st['lufs']:.1f}  peak {st['peak_db']:.1f} dBFS")
    json.dump(info, open(os.path.join(ROOT, "work", "render_info.json"), "w"), indent=1, ensure_ascii=False)
    # reel: each ending + 1 s gap, in brief order
    parts = []
    for a in ANTHEMS:
        y, sr = sf.read(os.path.join(ROOT, a["key"] + ".wav")); parts += [y, np.zeros((sr, 2))]
    reel = np.concatenate(parts[:-1]); rw = os.path.join(ROOT, "work", "anthems_reel.wav")
    sf.write(rw, reel.astype(np.float32), SR, subtype="PCM_16"); mp3(rw, os.path.join(ROOT, "anthems_reel.mp3"))
    print("reel", round(len(reel)/SR, 2), "s")

if __name__ == "__main__":
    main()
