"""The cartridge's stand-up bench men (arena animations 6 and 7: a face-off by the benches, a check into the bench) in NHL 95 PC's
colours (Abdul 2026-12-15). NHL 95 PC has no standing bench men, so these are the cartridge's own drawings with each pixel given an
NHL 95 PC sprite colour number (generated PC style, as the penalty box men): the cartridge colour and where it sits on the man (helmet,
face, neck and shoulder, body, arm) pick the number (`pc_of`), then the hand-made changes in pcs-review.json win (the mapping tool's).

Run in rom.py after gen7.py (it needs TPL, OUT, tilebytes, np), or alone to look at the map:
  python3 benchup.py --json OUT.json        the pieces in PC colour numbers ({"tile:attr": rows}), for the mapping tool and previews

Writes (PCS_OUT):
  pcsbnup.bin   per template (TPL order) the 50 tiles of the cartridge's set ($ED1B0: NHLPALogo.map.jim + $32DA) in that template's
                slots, in the cartridge's tile order (each tile is in one piece only)
  pcsbnups.bin  the pieces, the same for every template, in the cartridge's sprite list format (AddArenaAnimSprite reads it in
                place of the cartridge's): 12 word offsets from the table's start (frames 0-10, frame 0 none, and the end), then
                8 byte entries x, y, tile = the char it is loaded to (from arenaanimchars), attribute (palette line 2 home, 3 visitors)
  pcsbnupl.bin  the tiles each frame loads, in that order into chars 0, 1, ...: 12 word offsets as above, then 4 byte runs
                (side 0 home 1 visitors, first cartridge tile, count, 0): one DMA each from the side's template
Both benches show in one frame with the same cartridge tiles in two teams' colours, so each frame loads only what it shows (44 tiles
at most, frame 7) into the cartridge's own 50 chars (setupice gives the arena animation $32).
"""
import os, sys, json, struct
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import paths

SET_OFF = 0x32DA        # ArenaAnims 6 / 7 (arena94.asm): NHLPALogoMap+$32DA
NTILES = 50

def _jim():
    b = open(os.path.join(paths.G94, 'NHLPALogo.map.jim'), 'rb').read()
    return b[SET_OFF:]

def _w(b, o): return struct.unpack('>H', b[o:o + 2])[0]
def _sw(b, o): return struct.unpack('>h', b[o:o + 2])[0]
def _l(b, o): return struct.unpack('>I', b[o:o + 4])[0]

def load():
    """the set's tiles (n x 32 bytes) and its 10 frames' sprite entries"""
    b = _jim()
    n = _w(b, 8)
    tiles = b[10:10 + n * 32]
    sl = _l(b, 4)
    frames = {}
    for fr in range(1, 11):
        a = sl + _w(b, sl + fr * 2); e = sl + _w(b, sl + fr * 2 + 2)
        frames[fr] = [(_sw(b, p), _sw(b, p + 2), _w(b, p + 4), _w(b, p + 6)) for p in range(a, e, 8)]
        frames[fr] = [s for s in frames[fr] if not (s[0] == 0 and s[1] == 0)]   # (frame 1's stray piece at 0,0: off the rink)
    return tiles, frames

def _size(at): sz = at & 0xFF; return ((sz >> 2) & 3) + 1, (sz & 3) + 1

def piece_img(tiles, t, at):
    """a piece's cartridge colours (0-15), flips applied"""
    wd, ht = _size(at)
    im = np.zeros((ht * 8, wd * 8), int)
    for cx in range(wd):
        for cy in range(ht):
            ti = t + cx * ht + cy
            for yy in range(8):
                for xx in range(8):
                    bt = tiles[ti * 32 + yy * 4 + xx // 2]
                    im[cy * 8 + yy, cx * 8 + xx] = (bt >> 4) if xx % 2 == 0 else bt & 15
    if (at >> 11) & 1: im = im[:, ::-1]
    if (at >> 12) & 1: im = im[::-1]
    return im

def pc_of(p):
    """cartridge colours -> NHL 95 PC colour numbers (255 clear). The cartridge's team line (roster-jerseys.js GEN_NAMES): 1 dark,
    2 black, 3-5 pants, 6-7 skin, 8 stripe 1 shade, 9 stripe 1, 10 stripe 2, 11-13 jersey (shade, main, dark), 14 stick blade, 15 stick.
    Where on the man: the face is the skin's box; the helmet the 4 rows above it; neck and shoulder the rows at the face's bottom,
    behind it (the men lean toward the ice)."""
    h, w = p.shape
    out = np.full((h, w), 255, int)
    sk = np.argwhere((p == 6) | (p == 7))
    if len(sk): (sy0, sx0), (sy1, sx1) = sk.min(0), sk.max(0)
    for y in range(h):
        for x in range(w):
            v = int(p[y, x])
            if v == 0: continue
            head = len(sk) and sy0 - 4 <= y < sy0 and sx0 - 2 <= x <= sx1 + 1
            face = len(sk) and sy0 <= y <= sy1 and sx0 - 1 <= x <= sx1 + 1
            neck = len(sk) and sy1 - 1 <= y <= sy1 + 2 and x < sx0
            if v == 6: o = 0x85                         # skin light
            elif v == 7: o = 0x87                       # skin dark
            elif v == 1: o = 0x08                       # dark (the blade's colour)
            elif v == 2: o = 0x00                       # black
            elif v == 3: o = 0xB1                       # pants dark
            elif v in (4, 5): o = 0xB4                  # pants
            elif v == 14: o = 0x00 if face else 0x08    # the eye in a face, else the blade
            elif v == 15: o = 0x88                      # stick
            elif v in (11, 12, 13):
                if head or (face and v == 13): o = {12: 0xBE, 11: 0xBE, 13: 0xBF}[v]     # helmet medium / dark
                else: o = {12: 0xA5, 11: 0xA6, 13: 0xA7}[v]                             # jersey light / medium / dark
            elif neck or face: o = {9: 0xA1, 10: 0xA3, 8: 0xA2}[v]                       # yoke 3 / 2 / 1
            else: o = {9: 0x9A, 10: 0x97, 8: 0x9B}[v]                                   # arm stripes
            out[y, x] = o
    return out

def key(t, at): return f'{t}:{at & 0x18FF}'

def pc_pieces(tiles, frames, review=True):
    """each piece (cartridge tile + flips) in PC colour numbers, with the colour review's changes (pcs-review.json, set
    benchup, item = the piece's key; null = pc_of's colour)"""
    import review as _rv
    out = {}
    for fr in frames.values():
        for x, y, t, at in fr:
            k = key(t, at)
            if k in out: continue
            m = pc_of(piece_img(tiles, t, at))
            for px, py, v in (_rv.edits('benchup', k) if review else []):
                if v is not None and 0 <= py < m.shape[0] and 0 <= px < m.shape[1]: m[py, px] = int(v)
            out[k] = m
    return out

def stock_tiles(pcp):
    """each cartridge tile's 8x8 PC colour numbers, flips undone (the tile as stored)"""
    st = {}
    for k, m in pcp.items():
        t, at = map(int, k.split(':'))
        if (at >> 12) & 1: m = m[::-1]
        if (at >> 11) & 1: m = m[:, ::-1]
        wd, ht = _size(at)
        for cx in range(wd):
            for cy in range(ht):
                st[t + cx * ht + cy] = m[cy * 8:cy * 8 + 8, cx * 8:cx * 8 + 8]
    return st

def frame_tables(frames):
    """pcsbnups.bin (the pieces, the cartridge's sprite list format) and pcsbnupl.bin (the tiles each frame loads)"""
    spr_b, load_b = [b''], [b'']                            # (frame 0: none)
    for fr in range(1, 11):
        loads, spr = [], []
        for x, y, t, at in frames[fr]:
            side = 0 if (at >> 13) & 3 == 2 else 1
            wd, ht = _size(at)
            for i in range(wd * ht):
                if (side, t + i) not in loads: loads.append((side, t + i))
            spr.append((x, y, (side, t), at))
        # loaded in (bench, cartridge tile) order: few DMA runs (the template keeps the cartridge's order), and a piece's tiles
        # still sit one after another (each cartridge tile is in one piece only)
        loads.sort()
        for j, (x, y, st, at) in enumerate(spr):
            first = loads.index(st); wd, ht = _size(at)
            assert all(loads[first + i] == (st[0], st[1] + i) for i in range(wd * ht)), (fr, st)
            spr[j] = (x, y, first, at)
        assert len(loads) <= NTILES, (fr, len(loads))
        spr_b.append(b''.join(struct.pack('>hhHH', *e) for e in spr))
        runs = []                                           # (bench, first cartridge tile, count): one DMA each
        for side, t in loads:
            if runs and runs[-1][0] == side and runs[-1][1] + runs[-1][2] == t: runs[-1][2] += 1
            else: runs.append([side, t, 1])
        load_b.append(b''.join(bytes((a, b, c, 0)) for a, b, c in runs))
    def table(parts):
        offs, o = [], 2 * (len(parts) + 1)
        for b in parts: offs.append(o); o += len(b)
        offs.append(o)
        return b''.join(struct.pack('>H', v) for v in offs) + b''.join(parts)
    return table(spr_b), table(load_b)

def build(TPL, OUT, tilebytes):
    tiles, frames = load()
    st = stock_tiles(pc_pieces(tiles, frames))
    data = b''
    for T in TPL:
        lut = T['lut']
        for t in range(NTILES):
            m = st.get(t)
            if m is None: data += bytes(32); continue
            idx = np.where(m == 255, 0, lut[np.where(m == 255, 0, m)])
            data += tilebytes(idx.astype(np.uint8))
    open(os.path.join(OUT, 'pcsbnup.bin'), 'wb').write(data)
    sp, ld = frame_tables(frames)
    open(os.path.join(OUT, 'pcsbnups.bin'), 'wb').write(sp)
    open(os.path.join(OUT, 'pcsbnupl.bin'), 'wb').write(ld)
    print('stand-up bench men: templates', len(TPL), 'tiles', NTILES, 'bytes', len(data))

if 'TPL' in globals() and 'tilebytes' in globals():   # (exec'd by rom.py after gen7.py)
    build(TPL, OUT, tilebytes)
elif __name__ == '__main__':
    if len(sys.argv) > 2 and sys.argv[1] == '--json':
        tiles, frames = load()
        json.dump({'pieces': {k: m.tolist() for k, m in pc_pieces(tiles, frames).items()},
                   'frames': {fr: s for fr, s in frames.items()}}, open(sys.argv[2], 'w'))
        print('wrote', sys.argv[2])
    else:
        print(__doc__)
