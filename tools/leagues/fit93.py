#!/usr/bin/env python3
"""NHLPA Hockey '93's ratings on NHL '94's scale (native/rosters93fit.inc), for nhl94 --export-rosters --from <the 93 ROM>.

  python3 -I tools/leagues/fit93.py NHLPA93.bin NHL94.bin > native/rosters93fit.inc

NHLPA 93 keeps its players as NHL 94 does (a String, the number, 14 rating nibbles in 94's order), but rates the skills 0 to
15 (stats93.asm AttribRating: "of 15") where 94 rates them 0 to 6 (a 7 plays as a 6), and the weight on its own scale. So
each 93 value is put on 94's scale the way EA moved its own players a year later: for every player on both cartridges (by
his name; skaters and goalies apart), the median 94 value of each 93 value, rating by rating. A 93 value no common player
has takes its neighbours'. The handed bit is the other way round in 93 (1 = left), and 93's fighting (bits 1-3) is mapped
by the same medians. The ROMs are read as data and only these tables come out of them.
"""
import struct, sys, statistics, collections

def be16(b, a): return struct.unpack(">H", b[a:a + 2])[0]
def be32(b, a): return struct.unpack(">I", b[a:a + 4])[0]

def teams(path, n):
    b = open(path, "rb").read()
    for a in range(0x200, 0x4000, 2):
        ps = [be32(b, a + 4 * t) for t in range(n)]
        if all(p and not p & 1 and p + 16 < len(b) and all(8 <= be16(b, p + 2 * k) < 0x800 for k in range(6)) for p in ps): break
    else: sys.exit(f"{path}: no team table")
    out = []
    for p in ps:
        w, g = be16(b, p + be16(b, p + 10)), 0
        while True:
            g += 1; w = (w << 4) & 0xFFFF
            if not w: break
        q, pl = p + be16(b, p), []
        while be16(b, q) > 2:
            n = be16(b, q)
            name = b[q + 2:q + n].split(b"\0")[0].decode("latin1")
            pl.append((name, len(pl) < g, [(b[q + n + 1 + k // 2] >> (0 if k & 1 else 4)) & 15 for k in range(14)]))
            q += n + 8
        out.append(pl)
    return out

def fill(row, rising=True):
    """a 93 value no common player has: the nearest one's (the lower first), never lower than a lower value's"""
    out = row[:]
    for v in range(16):
        if out[v] is None:
            near = [k for k in sorted(range(16), key=lambda k: (abs(k - v), k)) if row[k] is not None]
            out[v] = row[near[0]] if near else 0
    for v in range(1, 16 if rising else 0): out[v] = max(out[v], out[v - 1])          # (a better 93 rating is never a worse 94 one)
    return out

def main():
    t93, t94 = teams(sys.argv[1], 26), teams(sys.argv[2], 28)
    on94 = {name: (g, nib) for pl in t94 for name, g, nib in pl}
    pairs = {True: collections.defaultdict(list), False: collections.defaultdict(list)}
    for pl in t93:
        for name, g, nib in pl:
            if name in on94 and on94[name][0] == g:
                n4 = on94[name][1]
                for j in range(14):
                    a, b = nib[j], n4[j]
                    if j == 7: a, b = (a >> 1, b >> 1) if not g else (a & 1, b & 1)   # (skaters: the fighting; goalies: the glove hand)
                    pairs[g][(j, a)].append(b)
    print("/* NHLPA 93's ratings on NHL 94's scale: tools/leagues/fit93.py (the median 94 rating of the players on both")
    print(" * cartridges with that 93 rating), [goalie][rating][the 93 value]. Rating 7: for skaters the fighting (bits 1-3, the")
    print(" * handed bit is turned round apart), for goalies the glove hand */")
    print("static const uint8_t fit93[2][14][16] = {")
    for g in (False, True):
        print("    { /* %s */" % ("goalies" if g else "skaters"))
        for j in range(14):
            row = [round(statistics.median(pairs[g][(j, v)])) if pairs[g][(j, v)] else None for v in range(16)]
            if g and j in (6, 8, 9): row = [0] * 16                       # (unused1-3: used by nothing)
            if j == 7 and g: row = [1, 0] + [0] * 14                         # (the glove hand: 93's 1 is 94's 0)
            print("        { %s }," % ", ".join(str(x) for x in fill(row, not (j == 7 and g))))
        print("    },")
    print("};")

main()
