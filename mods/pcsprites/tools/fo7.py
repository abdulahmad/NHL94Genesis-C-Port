# The face-off close-up in NHL 95 PC's jersey parts (Abdul 2026-12-12): every pixel of the cartridge's six player frames
# (FaceOff.anim frames 1-6) is given an NHL 95 PC colour number (jersey, yoke, arm stripes, waist lines, pants, socks,
# helmet, each shade its own: faceoff-map.json, the map Abdul painted in the mapper, 2026-12-13) and drawn in each jersey's
# own colours: each colour number goes to the nearest of that jersey's 16 (pcsfolog.bin, pcsfojt.bin). Frames 1-3 (the front player) wear the jersey's crest: the league's logo for that
# jersey, fitted to 10 x 8, turned 40 degrees clockwise, drawn only on jersey and yoke pixels and one pixel clear of the arm.
# Exec'd after gen7.py (needs TPL, JREC, KEYS, OUT, np, struct, paths).
#   pcsfomap.bin : 180 bytes: per cartridge tile of FaceOff.anim (179) its place in a template's block (0-74 frames 1-3,
#                  75-150 frames 4-6), 255 for the referee's tiles (they keep the cartridge's colours: PcsFoLoad)
#   pcsfopk3.bin : 179 words: per cartridge tile of frames 1-6 its char (from the first) when both takers are of one hand: the
#                  visitors' man's whole set in the other hand's chars and past them ($FFFF none); 2 words: each set's chars
#   pcsfopak.bin : 179 words: per cartridge tile that starts a piece of frames 1-6, the char (from the first) it goes to when both
#                  takers are of one hand: the visitors' man's frame packed into the other hand's chars ($FFFF none)
#   pcsfo.bin    : per base template (TPL order) its block: 151 tiles (4832 bytes) in the template's slots; an SSF2 template's
#                  block is in its own bank of pcsbanks.bin at $7E000 (its window: $300000 home, $380000 visitors)
#   pcsfolog.bin : the block (151 tiles) as logical colours, a byte a pixel: 0 blank, 1 shadow, 2 + n the n-th of _PCV
#   pcsfojt.bin  : per jersey (KEYS order) 2 x 64 bytes: logical colour -> slot, its SSF2 half (its full template) then its base
#   pcsfocr.bin  : the crest: per jersey (KEYS order) two longs, the file offset of its SSF2 half's list and its base half's;
#                  a list is word nibble number in the block (2 x byte + 1 for an odd x), byte slot, byte 0, ended by $FFFF
#   pcsforink.bin: the crest's rink-coloured pixels (Abdul 2026-12-13: the crest may take the rink's colours where the jersey has
#                  none close; the ROM draws them with one extra 16 x 16 sprite on palette line 0 over each taker's crest): per
#                  jersey (KEYS order) two longs, the file offset of its SSF2 half's tiles and its base half's ($FFFFFFFF none);
#                  each = 3 frames x 4 tiles (2 x 2 sprite, column first: x 0-7 y 0-7, x 0-7 y 8-15, x 8-15 y 0-7, x 8-15
#                  y 8-15), a pixel a nibble = the rink colour's index in line 0 (1-15), 0 clear
#   pcsforkxy.bin: the rink crest sprite's place on frames 1-3 (3 x word x, word y: the crest cell's top left, as a piece's seX/seY)
#   pcsfocr0.bin : pcsfocr.bin drawn without the rink colours (as before 2026-12-14: the pcsfaceoff mod's rink colours off)
# _CREST_ONLY (focrest.py): only the crest files again (pcsfocr, pcsforink, pcsfocrf), from the jersey tables already made
# (pcsfojt.bin); no disc needed.
import json as _json, os as _os, os
from PIL import Image as _Image
_CREST_ONLY = globals().get('_CREST_ONLY', False)

def _rd(n):
    return open(_os.path.join(paths.G94, n), 'rb').read()

def _unpack(R, src):
    """decompress94.asm DecompressBytecode: the tiles' bytes"""
    ring = bytearray(256); st = {'i': 0}; out = bytearray()
    def put(b):
        ring[st['i']] = b; st['i'] = (st['i'] + 1) & 255
        if st['i'] == 0: out.extend(ring)
    def run(c, d, rev=False):
        f = (st['i'] - d) & 255
        for _ in range(c + 1):
            put(ring[f]); f = (f + (-1 if rev else 1)) & 255
    while True:
        op = R[src]; src += 1; h = op >> 4
        if h < 2:
            for _ in range((op & 31) + 1): put(R[src]); src += 1
        elif h == 2:
            for _ in range((op & 15) + 1): put(0)
        elif h == 3:
            b = R[src]; src += 1
            for _ in range((op & 15) + 3): put(b)
        elif h < 8: run((op & 7) + 1, ((op >> 3) & 7) + 1)
        elif h == 8: run((op & 15) + 2, R[src]); src += 1
        elif h in (9, 15): run(((op << 1 | R[src] >> 7) & 31) + 2, (R[src] & 127) + 1, h == 15); src += 1
        elif h == 10: run((((op << 8 | R[src]) >> 6) & 63) + 2, (R[src] & 63) + 1); src += 1
        elif h == 11: run((((op << 8 | R[src]) >> 5) & 127) + 2, (R[src] & 31) + 1); src += 1
        elif h in (12, 13): run((op & 3) + 1, ((op >> 2) & 7) + 1, True)
        else:
            c = (op & 15) + 2; d = R[src]; src += 1
            if d: run(c, d, True)
            else:
                if st['i']: out.extend(ring[:st['i']])
                return bytes(out)

_A = _rd('FaceOff.anim')
_w = lambda a: struct.unpack('>H', _A[a:a + 2])[0]
_NT = _w(8) & 0x7FFF
_TB = _unpack(_A, 10)[:_NT * 32] if _w(8) & 0x8000 else _A[10:10 + _NT * 32]
assert len(_TB) == _NT * 32 == 179 * 32, 'FaceOff.anim: not the cartridge\'s 179 tiles'
_ft = struct.unpack('>I', _A[4:8])[0]
_FR = {}
for _f in range(1, 11):
    _o, _e = _w(_ft + 2 * _f), _w(_ft + 2 * _f + 2)
    _FR[_f] = [struct.unpack('>hhHH', _A[_ft + _o + 8 * k:_ft + _o + 8 * k + 8]) for k in range((_e - _o) // 8)]

def _px(t, x, y):
    b = _TB[t * 32 + y * 4 + x // 2]; return b >> 4 if x % 2 == 0 else b & 15

def _where(f):
    """frame f: {(x, y): (stock value, tile, tile x, tile y)} as the frame draws it"""
    out = {}
    for x0, y0, t, fl in _FR[f]:
        wd, ht = ((fl >> 2) & 3) + 1, (fl & 3) + 1
        for cx in range(wd):
            for cy in range(ht):
                tn = (t & 0x7FF) + cx * ht + cy
                for py in range(8):
                    for px in range(8):
                        v = _px(tn, px, py)
                        if not v: continue
                        sx, sy = cx * 8 + px, cy * 8 + py
                        if fl & 0x800: sx = wd * 8 - 1 - sx
                        if fl & 0x1000: sy = ht * 8 - 1 - sy
                        out[(x0 + sx, y0 + sy)] = (v, tn, px, py)
    return out

_W = {f: _where(f) for f in range(1, 7)}
_SETA = sorted({t for f in (1, 2, 3) for (_v, t, _x, _y) in _W[f].values()})
_SETB = sorted({t for f in (4, 5, 6) for (_v, t, _x, _y) in _W[f].values()})
# (every tile of a set, blank pixels too: the pieces' own tiles)
def _tiles_of(fs):
    s = set()
    for f in fs:
        for x0, y0, t, fl in _FR[f]:
            s |= set(range(t & 0x7FF, (t & 0x7FF) + (((fl >> 2) & 3) + 1) * ((fl & 3) + 1)))
    return sorted(s)
_SETA, _SETB = _tiles_of((1, 2, 3)), _tiles_of((4, 5, 6))
assert len(_SETA) == 75 and len(_SETB) == 76 and not set(_SETA) & set(_SETB), (len(_SETA), len(_SETB))
_PLACE = {t: k for k, t in enumerate(_SETA + _SETB)}
open(f'{OUT}/pcsfomap.bin', 'wb').write(bytes(_PLACE.get(t, 255) for t in range(179)) + b'\xff')

# both takers of one hand: the visitors' man is drawn from the other hand's tiles, which no one shows. Only his frame of the moment
# is there: each frame's pieces packed into the other set's runs of chars (a piece's chars in a row), frame by frame. The table is one
# per tile that starts a piece, so a tile that starts a piece in two frames (72: frame 4's 1 x 2 cheek, frame 6's 4 x 3 body) has
# one char for both: room for its biggest piece, kept clear in each of those frames (frame 4's body and cheek each had char 16)
def _pack(fs, other):
    runs = []
    for t in other:
        if runs and runs[-1][0] + runs[-1][1] == t: runs[-1][1] += 1
        else: runs.append([t, 1])
    size = {}
    for f in fs:
        for x0, y0, t, fl in _FR[f]:
            size[t & 0x7FF] = max(size.get(t & 0x7FF, 0), (((fl >> 2) & 3) + 1) * ((fl & 3) + 1))
    out = {}
    for f in fs:
        free = [list(r) for r in runs]
        def take(a, n):                                  # (chars a .. a + n - 1 out of this frame's free runs)
            for k, r in enumerate(free):
                if r[0] <= a and a + n <= r[0] + r[1]:
                    free[k:k + 1] = [x for x in ([r[0], a - r[0]], [a + n, r[0] + r[1] - a - n]) if x[1]]
                    return
            raise AssertionError('fo7 pack: frame %d, chars %d-%d not free' % (f, a, a + n - 1))
        ps = [p[2] & 0x7FF for p in _FR[f]]
        for t in ps:
            if t in out: take(out[t], size[t])
        for t in sorted((t for t in ps if t not in out), key=lambda t: -size[t]):
            r = next(r for r in free if r[1] >= size[t])  # (StopIteration: a frame that does not fit)
            out[t] = r[0]; take(r[0], size[t])
    return out
_PAK = {**_pack((1, 2, 3), _SETB), **_pack((4, 5, 6), _SETA)}
open(f'{OUT}/pcsfopak.bin', 'wb').write(b''.join(struct.pack('>H', _PAK.get(t, 0xFFFF)) for t in range(179)))

_MAP = _json.load(open(paths.here('faceoff-map.json')))['frames']
_LBL = {f: {(x, y): v for x, y, v in _MAP[str(f)]} for f in range(1, 7)}
import review as _rv                                   # (the colour review's changes, set faceoff: frame coordinates, null = stock)
for _f in range(1, 7):
    for _x, _y, _v in _rv.edits('faceoff', _f):
        if _v is None: _LBL[_f].pop((_x, _y), None)
        else: _LBL[_f][(_x, _y)] = int(_v)
_CRESTV = {0xA1, 0xA2, 0xA3, 0xA5, 0xA6, 0xA7}          # (the crest goes on the body and the yoke lines)
_ARMV = set(range(0x90, 0x9F))                         # (forearm, arm stripes, upper arm: the crest stays 1 px clear)
_SKIN, _STICK, _BLACK = {6: 0x85, 7: 0x87}, 0x88, 0x00     # (the cartridge's face pair: light 6, shade 7; Abdul 12-13 "the original had shading")
_TAPE = {}
for _f in range(1, 7):
    _E = [(x, y) for (x, y), (v, *_r) in _W[_f].items() if v == 14]
    _yb = max(y for x, y in _E); _TAPE[_f] = (min(x for x, y in _E if y == _yb) + 2, max(x for x, y in _E) - 2)

def _pcof(f, q, v):
    """the PC colour number a pixel is drawn in"""
    if q in _LBL[f]: return _LBL[f][q]
    if v in _SKIN: return _SKIN[v]
    if v == 14: return _BLACK if _TAPE[f][0] <= q[0] <= _TAPE[f][1] else _STICK   # (the blade taped black, as the PC's)
    if v in (1, 2): return _BLACK
    return None                                                                       # (15: the shadow, slot 15 in every template)

_blocks = []
for T in ([] if _CREST_ONLY else TPL):
    blk = np.zeros((151, 8, 8), np.uint8)
    for f in range(1, 7):
        for q, (v, tn, px, py) in _W[f].items():
            pv = _pcof(f, q, v)
            blk[_PLACE[tn], py, px] = 15 if pv is None else int(T['lut'][pv])
    _blocks.append(b''.join(bytes(((int(t[r, c]) << 4) | int(t[r, c + 1])) for r in range(8) for c in range(0, 8, 2)) for t in blk))
# the base templates' blocks in pcsfo.bin (the main ROM); each SSF2 template's in its own bank at FO_BANK_AT (the side's window
# holds that bank while he wears it: $300000 / $380000 + FO_BANK_AT), so the main ROM carries only the base templates'
_NB = 0 if _CREST_ONLY else len(base)
if not _CREST_ONLY: open(f'{OUT}/pcsfo.bin', 'wb').write(b''.join(_blocks[:_NB]))
FO_BANK_AT = 0x7E000
_bk = bytearray(open(f'{OUT}/pcsbanks.bin', 'rb').read()) if os.path.exists(f'{OUT}/pcsbanks.bin') else bytearray()
for _k, _b in enumerate(_blocks[_NB:]):
    _at = _k * 0x80000 + FO_BANK_AT
    if _at + len(_b) > len(_bk): break                  # (a set made for fewer banks: its templates past them have none)
    assert set(_bk[_at:_at + len(_b)]) <= {0xFF} or bytes(_bk[_at:_at + len(_b)]) == _b, 'bank %d: no room at $%X for the face-off tiles' % (8 + _k, FO_BANK_AT)
    _bk[_at:_at + len(_b)] = _b
if _bk and not _CREST_ONLY: open(f"{OUT}/pcsbanks.bin", "wb").write(bytes(_bk))

# ---- the crest --------------------------------------------------------------------------------------------------------
_CREST = {1: (-27 + 6, -37 + 4 + 2), 2: (-23 + 6 - 1, -36 + 4 + 3), 3: (-24 + 6 - 1, -36 + 4 + 3)}   # (centres: Abdul 12-12)
_ANG = 40
def _logo_dirs():
    lg = paths.LEAGUE and _os.path.join(paths.LEAGUE, 'art', 'logos')
    if _os.environ.get('PCS_SET') != '93-94' and lg and _os.path.isdir(lg): return ('league', lg)
    cr = _os.environ.get('PCS_CRESTS') or _os.path.join(paths.ROSTERS or '', '..', 'look', 'art', 'crests')
    return ('season', cr) if _os.path.isdir(cr) else (None, None)
_KIND, _LDIR = _logo_dirs()

def _rgb(gw): return ((gw & 15) // 2 * 36, (gw >> 4 & 15) // 2 * 36, (gw >> 8 & 15) // 2 * 36)
import base as _base
def _src(team, side):
    """another season's jersey (base.other_seasons): its own league's logos folder and its name there; else this league's"""
    e = _base.EXTRA.get((team, side))
    return (_os.path.join(e['dir'], 'art', 'logos'), e['side']) if e else (_LDIR, side)
def _logo_of(team, side, light):
    """the picture of a jersey's crest (RGBA), None when there is none"""
    if _KIND == 'season':
        # (a jersey's own crest first: crests/jersey/1993-94_<TEAM>_<side>.png, then _<TEAM>.png: PIT away and NYR's diagonal
        # wordmarks, the All-Stars' 1994 conference logos (Abdul 2026-12-13); then the team's crest)
        tries = [_os.path.join(_LDIR, 'jersey', '1993-94_%s_%s.png' % (team, side)), _os.path.join(_LDIR, 'jersey', '1993-94_%s.png' % team),
                 _os.path.join(_LDIR, '1993-94_%s.png' % team)]
        return next((p for p in tries if _os.path.exists(p)), None)
    ld, side = _src(team, side)
    tries = [_os.path.join(ld, 'source', 'jersey', '%s_%s.png' % (team, side))]          # (the jersey's own crest: a wordmark ...)
    if side.startswith('alt'): tries.append(_os.path.join(ld, 'dark', '%s_%s.png' % (team, side)))
    tries += [_os.path.join(ld, 'rgba' if light else 'dark', team + '.png'), _os.path.join(ld, 'rgba', team + '.png')]
    return next((p for p in tries if _os.path.exists(p)), None)

def _lab(c):
    def f(u):
        u /= 255; return ((u + 0.055) / 1.055) ** 2.4 if u > 0.04045 else u / 12.92
    r, g, b = map(f, c); X = (0.4124 * r + 0.3576 * g + 0.1805 * b) / 0.9505; Y = 0.2126 * r + 0.7152 * g + 0.0722 * b
    Z = (0.0193 * r + 0.1192 * g + 0.9505 * b) / 1.089
    h = lambda t: t ** (1 / 3) if t > 0.008856 else 7.787 * t + 16 / 116
    return (116 * h(Y) - 16, 500 * (h(X) - h(Y)), 200 * (h(Y) - h(Z)))

# ---- each jersey's own colours (Abdul 2026-12-12: a template's slots hold no yoke, upper arm or pants of their own) ------
_PCV = [0x00, 0x85, 0x86, 0x87, 0x88] + list(range(0x90, 0xC0)) + [0x8C]   # (0x8C last, the PC face's eye: the ROM's
# version D face, pcsfaceoff.js, puts the light, cheek, neck, jaw and eye in from pcsfoface.bin; the ids before it stay)
_LID = {v: 2 + k for k, v in enumerate(_PCV)}; _LID[None] = 1
assert 2 + len(_PCV) <= 64
_lg = np.zeros((151, 8, 8), np.uint8)
for f in range(1, 7):
    for q, (v, tn, px, py) in _W[f].items(): _lg[_PLACE[tn], py, px] = _LID[_pcof(f, q, v)]
open(f'{OUT}/pcsfolog.bin', 'wb').write(_lg.tobytes())
# both takers of one hand, the visitors' man's whole set in the other hand's chars (Abdul 2026-12-14: made once as the close-up
# opens, so his frame changes make nothing): pcsfopk3.bin, 179 words, per cartridge tile of a set the char (from the first) he
# draws it from then ($FFFF none), then 2 words: per set (frames 1-3, 4-6) the chars it needs from the first. A piece's tiles
# take chars in a row, so the tiles that pieces join (their spans, overlapping ones merged) go whole into the other set's runs
# of chars, the biggest first, and past the cartridge's 179 tiles where they do not fit (frames 4-6: a 16 and two 12s, the
# other set has one run of 24 and one of 12). PcsFoPack checks those chars are below plane B's map ($C000: char $600) and packs
# a frame at a time (pcsfopak.bin) when they are not.
def _spans(fs):
    iv = sorted({(p[2] & 0x7FF, (p[2] & 0x7FF) + (((p[3] >> 2) & 3) + 1) * ((p[3] & 3) + 1)) for f in fs for p in _FR[f]})
    out = []
    for a, b in iv:
        if out and a < out[-1][1]: out[-1][1] = max(out[-1][1], b)
        else: out.append([a, b])
    return out
def _pack3(fs, other):
    free = []
    for t in other:
        if free and free[-1][0] + free[-1][1] == t: free[-1][1] += 1
        else: free.append([t, 1])
    free.sort(key=lambda r: r[1]); free.append([179, 64])       # (smallest run that fits; past the 179 last)
    out = {}
    for a, b in sorted(_spans(fs), key=lambda s: (s[0] - s[1], s[0])):
        n = b - a
        k = next(k for k, r in enumerate(free) if r[1] >= n)
        for i in range(n): out[a + i] = free[k][0] + i
        free[k] = [free[k][0] + n, free[k][1] - n]
    return out
_PK3a = _pack3((1, 2, 3), _SETB); _PK3b = _pack3((4, 5, 6), _SETA)
assert set(_PK3a) == set(_SETA) and set(_PK3b) == set(_SETB), 'fo7 pack3: a tile left out'
_PK3 = {**_PK3a, **_PK3b}
_need = [max(_PK3a.values()) + 1, max(_PK3b.values()) + 1]
open(f'{OUT}/pcsfopk3.bin', 'wb').write(b''.join(struct.pack('>H', _PK3.get(t, 0xFFFF)) for t in range(179)) + struct.pack('>HH', *_need))
print('face-off whole-set pack: frames 1-3 need %d chars, frames 4-6 %d' % tuple(_need))
_ICE = set(range(0x90, 0xC0))   # (every jersey colour: the slot the on-ice men wear it in, Abdul 2026-12-14: "when it crunches
# down the on-ice sprite to a specific template, it should do the exact same thing to the face-off sprite". His map gives each
# close-up pixel an NHL 95 PC colour number, so the template's own table (T['lut'], the one every on-ice frame is drawn
# through) places it: a part the template merges (a yoke into the body, socks into the yoke) is merged on the close-up too,
# and the close-up always matches the skaters on the ice. Before, each colour went to its nearest slot, which could show a
# yoke or sock stripe the on-ice template doesn't have)
def _jt(j, T, pal, near=False):
    """logical colour -> slot for one half: a jersey colour number to the template's own slot (as on the ice; near=True: the
    nearest of the jersey's slots 1-14, for the crests' colour choice), skin, stick and black to the template's own slots"""
    labs = {k: _lab(_rgb(pal[k])) for k in range(1, 15)}
    out = [0, 15] + [0] * 62
    for v in _PCV:
        if v in (0x85, 0x87): out[_LID[v]] = 6 if v == 0x85 else 7; continue    # (the face in the cartridge's own pair, slots 6
        if v < 0x90: out[_LID[v]] = int(T['lut'][v]); continue                    # and 7, which every jersey keeps: its shading back)
        if v in _ICE and not near and 1 <= int(T['lut'][v]) <= 14: out[_LID[v]] = int(T['lut'][v]); continue
        lc = _lab(tuple(int(x) for x in j['col'][v]))
        out[_LID[v]] = min(range(1, 15), key=lambda k: sum((a - b) ** 2 for a, b in zip(lc, labs[k])))
    return out
_JT = {}; _JTN = {}   # (_JTN: the socks' nearest slots too, as before 2026-12-14: the crests' colour choice stays as it was)
if _CREST_ONLY:
    _jtb = open(f'{OUT}/pcsfojt.bin', 'rb').read(); assert len(_jtb) == 128 * len(KEYS), 'pcsfojt.bin: not this set\'s jerseys'
    for _i, k in enumerate(KEYS): _JT[k] = (list(_jtb[128 * _i:128 * _i + 64]), list(_jtb[128 * _i + 64:128 * _i + 128]))
    _jtn = open(f'{OUT}/pcsfojtn.bin', 'rb').read() if _os.path.exists(f'{OUT}/pcsfojtn.bin') else _jtb
    for _i, k in enumerate(KEYS): _JTN[k] = (list(_jtn[128 * _i:128 * _i + 64]), list(_jtn[128 * _i + 64:128 * _i + 128]))
else:
    for k in KEYS:
        r = JREC[k]; j = by[f'{k[0]} {k[1]}']
        _JT[k] = (_jt(j, TPL[r['full'] if r['full'] >= 0 else r['base']], r['pf'] if r['full'] >= 0 else r['pb']), _jt(j, TPL[r['base']], r['pb']))
        _JTN[k] = (_jt(j, TPL[r['full'] if r['full'] >= 0 else r['base']], r['pf'] if r['full'] >= 0 else r['pb'], True), _jt(j, TPL[r['base']], r['pb'], True))
    open(f'{OUT}/pcsfojt.bin', 'wb').write(b''.join(bytes(a) + bytes(b) for a, b in (_JT[k] for k in KEYS)))
    open(f'{OUT}/pcsfojtn.bin', 'wb').write(b''.join(bytes(a) + bytes(b) for a, b in (_JTN[k] for k in KEYS)))   # (crests only: the nearest-colour tables)

# How each crest is drawn (Abdul 2026-12-13): mods/pcsprites/crest-engine.js (the same engine Studio's previews use) makes
# the 16 x 16 cell in the jersey's colours with the league's pick (default M6, point sample); a hand-made cell
# (<crests>/faceoff/<TEAM>_<jersey>.png, made in Studio's Jersey editor) takes the engine's place. Picks:
# <crests>/faceoff/picks.csv (team,jersey,method,rink). <crests> = the league's art/logos, or for 1993-94 the season crests.
# Rink colours (rink 1, the default as in Studio): the crest drawn once with the jersey's colours and the rink colours it may
# take (crest-engine.js rinkSet); its rink pixels go to pcsforink.bin (the ROM's rink crest sprite) and, in pcsfocr.bin, to the
# nearest of the jersey's colours (what shows with the pcsfaceoff mod's rink colours off, as before).
import base64 as _b64, subprocess as _sp, csv as _csv
_ENGINE = _os.path.join(_os.path.dirname(paths.here('fo7.py')), '..', 'crest-engine.js')
_FODIR = _LDIR and _os.path.join(_LDIR, 'faceoff')
_PICKS = {}
if _FODIR and _os.path.exists(_os.path.join(_FODIR, 'picks.csv')):
    for _r in _csv.DictReader(open(_os.path.join(_FODIR, 'picks.csv'))): _PICKS[(_r['team'], _r['jersey'])] = _r
for (_t, _s), _e in _base.EXTRA.items():                  # (another season's jersey: its own league's pick)
    _pp = _os.path.join(_e['dir'], 'art', 'logos', 'faceoff', 'picks.csv')
    if _os.path.exists(_pp): _PICKS[(_t, _s)] = next((r for r in _csv.DictReader(open(_pp)) if (r['team'], r['jersey']) == (_t, _e['side'])), {})
_DEFAULT_METHOD = _os.environ.get('FO_CREST_METHOD', 'M6')
def _cands(jt, jtn):
    # (never the skin's or the stick's slots unless a jersey colour shares them: a light crest on a dark jersey went pink, ASW 12-13)
    # (jtn: the jersey colours' nearest slots, the socks' too, as before the socks took the template's slot: the crests stay as they were)
    skin = {jt[_LID[v]] for v in (0x85, 0x86, 0x87, 0x88)} - {jtn[_LID[v]] for v in range(0x90, 0xC0)}
    return [k for k in range(1, 15) if k not in skin]
def _manual(team, side):
    ld, side = _src(team, side) if _KIND == 'league' else (_LDIR, side)
    p = ld and _os.path.join(ld, 'faceoff', '%s_%s.png' % (team, side))
    return _Image.open(p).convert('RGBA').resize((16, 16), _Image.NEAREST) if p and _os.path.exists(p) else None
# the rink's palette line 0, colours 1-15 (crest-engine.js RINK: the cartridge rink's Rinktilelist)
_RINKW = [0x0EEE, 0x0EEC, 0x0CCC, 0x0000, 0x0AAA, 0x0666, 0x0444, 0x0AAC, 0x088E, 0x064C, 0x0C86, 0x02AC, 0x0EA8, 0x0222, 0x0EC8]
_RINK = [_rgb(w) for w in _RINKW]
def _rink_on(team, side):
    if _os.environ.get('FO_CREST_RINK') == '0': return False                  # (no rink colours at all)
    p = _PICKS.get((team, side)); return p.get('rink') == '1' if p else True
def _cells(reqs):
    """crest-engine.js on a batch: [(id, logo path, method, pal, under, rink)] -> {id: [256 indices, -1 clear, k < len(pal) a
    jersey colour, else a rink colour: its line-0 index + len(pal) - 1 (1-15)]}; a rink pixel's jersey colour (the crest drawn
    without rink colours) in {(id, 'j'): ...}"""
    if not reqs: return {}
    pics = {}; lines = []
    for rid, path, m, pal, under, rink in reqs:
        if path not in pics:
            im = _Image.open(path).convert('RGBA'); pics[path] = dict(width=im.width, height=im.height, rgba=_b64.b64encode(im.tobytes()).decode())
        lines.append(_json.dumps(dict(id=rid, logo=pics[path], method=m, pal=pal, under=under, rink=bool(rink))))
        if rink: lines.append(_json.dumps(dict(id=list(rid) + ['j'], logo=pics[path], method=m, pal=pal, under=under, rink=False)))
    out = _sp.run(['node', _ENGINE], input='\n'.join(lines), capture_output=True, text=True)
    if out.returncode: raise SystemExit('crest-engine.js: ' + out.stderr[-2000:])
    res = {}; npal = {tuple(rid): len(pal) for rid, path, m, pal, under, rink in reqs}
    for a in map(_json.loads, out.stdout.splitlines()):
        rid = tuple(a['id']); n = npal.get(rid)
        if n is None: res[rid] = a['idx']; continue
        ln = [_RINK.index(tuple(c)) + 1 for c in a['rink']]          # (rinkUsed: exact line-0 colours)
        res[rid] = [i if i < n else n - 1 + ln[i - n] for i in a['idx']]
    return res
def _crest_list(pal, cell, jt):
    """one half's crest pixels from its 16 x 16 cell (a slot a pixel, 0 = clear): (nibble number, slot), in nibble order"""
    out = []
    for f in (1, 2, 3):
        lab = _LBL[f]; cx, cy = _CREST[f]
        for yy in range(16):
            for xx in range(16):
                s = cell[yy * 16 + xx]; q = (cx - 8 + xx, cy - 8 + yy)
                if not s or q not in _W[f]: continue
                if lab.get(q) not in _CRESTV: continue                                         # (behind the arm, glove, stick, waist)
                if any(lab.get((q[0] + d, q[1])) in _ARMV for d in (-1, 1)): continue          # (clear of the arm)
                v, tn, px, py = _W[f][q]
                if s == jt[_LID[_pcof(f, q, v)]]: continue                                     # (the jersey's own colour there: nothing to put in)
                out.append(((_PLACE[tn] * 32 + py * 4 + px // 2) * 2 + (px & 1), s))
    return sorted(out)

_halves = {}; _reqs = []
for k in KEYS:
    r = JREC[k]
    for hi, (ti, pal) in enumerate(((r['full'] if r['full'] >= 0 else r['base'], r['pf'] if r['full'] >= 0 else r['pb']), (r['base'], r['pb']))):
        T = TPL[ti]; jt = _JT[k][hi]; under = jt[_LID[0xA5]]; light = sum(_rgb(pal[under])) > 380
        p = _logo_of(k[0], k[1], light) if _KIND else None
        cand = _cands(jt, _JTN[k][hi]); cols = [list(_rgb(pal[c])) for c in cand]
        pick = _PICKS.get((k[0], k[1]), {}); m = pick.get('method') or _DEFAULT_METHOD
        _halves[(k, hi)] = (p, cand, cols, jt, under)
        if p and _manual(k[0], k[1]) is None: _reqs.append(((k[0], k[1], hi), p, m, cols, list(_rgb(pal[under])), _rink_on(k[0], k[1])))
_CELLS = _cells(_reqs)
_ncrest = 0
_RCELL = {}                                               # (k, hi) -> the rink cell: 256 line-0 indices (0 clear)
_JCELL = {}                                               # (k, hi) -> (the cell drawn with rink colours, their pixels in the
_RLAB = [_lab(c) for c in _RINK]                          #   nearest jersey colour; the cell drawn without them): slots, 0 clear
for k in KEYS:
    for hi in (0, 1):
        p, cand, cols, jt, under = _halves[(k, hi)]; man = _manual(k[0], k[1]); cell = plain = None; rcell = [0] * 256
        if man is not None:                               # (a hand-made cell: each pixel to the nearest of this half's colours,
            labs = [_lab(tuple(c)) for c in cols]; cell = []   # or of the rink's when closer: Studio's editor paints in both)
            for i, (rr, gg, bb, aa) in enumerate(man.getdata()):
                if aa < 128: cell.append(0); continue
                lc = _lab((rr, gg, bb)); d2 = lambda L: sum((a - b) ** 2 for a, b in zip(lc, L))
                j = min(range(len(cand)), key=lambda i: d2(labs[i])); cell.append(cand[j])
                if _rink_on(k[0], k[1]):
                    r = min(range(15), key=lambda i: d2(_RLAB[i]))
                    if d2(_RLAB[r]) < d2(labs[j]): rcell[i] = r + 1
            plain = cell
        elif p:
            ix = _CELLS[(k[0], k[1], hi)]; jx = _CELLS.get((k[0], k[1], hi, 'j'), ix); n = len(cand)
            cell = [0 if i < 0 else cand[i] if i < n else cand[jx[e]] if jx[e] >= 0 else 0 for e, i in enumerate(ix)]
            plain = [cand[i] if i >= 0 else 0 for i in jx]
            rcell = [i - n + 1 if i >= n else 0 for i in ix]
        _RCELL[(k, hi)] = rcell; _JCELL[(k, hi)] = (cell, plain)
        if cell: _ncrest += 1
def _crest_file(name, which):
    head = b''; lists = []; seen = {}; off0 = len(KEYS) * 8
    for k in KEYS:
        offs = []
        for hi in (0, 1):
            cell = _JCELL[(k, hi)][which]
            lst = _crest_list(None, cell, _halves[(k, hi)][3]) if cell else []
            key = tuple(lst)
            if key not in seen:
                seen[key] = off0 + sum(len(x) for x in lists)
                lists.append(b''.join(struct.pack('>HBB', n, s, 0) for n, s in lst) + b'\xff\xff')
            offs.append(seen[key])
        head += struct.pack('>II', *offs)
    open(f'{OUT}/{name}', 'wb').write(head + b''.join(lists))
    return len(head) + sum(len(x) for x in lists)
# pcsfocr.bin: drawn with the rink colours (their pixels in the nearest jersey colour, the rink crest sprite over them);
# pcsfocr0.bin: drawn without them, as before (the pcsfaceoff mod's rink colours off)
_crsize = _crest_file('pcsfocr.bin', 0); _crest_file('pcsfocr0.bin', 1)

# the rink crest sprite's tiles (pcsforink.bin): each half's rink pixels on frames 1-3, the same pixels the crest list may use
# (jersey and yoke, clear of the arm), in a 16 x 16 sprite at the crest's cell (frame x cx - 8, y cy - 8)
def _rink_tiles(rcell):
    out = b''; any_ = False
    for f in (1, 2, 3):
        lab = _LBL[f]; cx, cy = _CREST[f]; px = np.zeros((16, 16), np.uint8)
        for yy in range(16):
            for xx in range(16):
                s = rcell[yy * 16 + xx]; q = (cx - 8 + xx, cy - 8 + yy)
                if not s or q not in _W[f] or lab.get(q) not in _CRESTV: continue
                if any(lab.get((q[0] + d, q[1])) in _ARMV for d in (-1, 1)): continue
                px[yy, xx] = s; any_ = True
        for tx in (0, 8):
            for ty in (0, 8):
                t = px[ty:ty + 8, tx:tx + 8]
                out += bytes((int(t[r, c]) << 4) | int(t[r, c + 1]) for r in range(8) for c in range(0, 8, 2))
    return out if any_ else None
_rk_head = b''; _rk_body = []; _rk_seen = {}; _nrink = 0
for k in KEYS:
    for hi in (0, 1):
        t = _rink_tiles(_RCELL[(k, hi)])
        if t is None: _rk_head += b'\xff\xff\xff\xff'; continue
        _nrink += 1
        if t not in _rk_seen: _rk_seen[t] = len(KEYS) * 8 + 384 * len(_rk_body); _rk_body.append(t)
        _rk_head += struct.pack('>I', _rk_seen[t])
open(f'{OUT}/pcsforink.bin', 'wb').write(_rk_head + b''.join(_rk_body))
open(f'{OUT}/pcsforkxy.bin', 'wb').write(b''.join(struct.pack('>hh', _CREST[f][0] - 8, _CREST[f][1] - 8) for f in (1, 2, 3)))   # (the sprite's place in frames 1-3)
print('face-off rink crests: %d halves with rink colours (%d different), %d bytes' % (_nrink, len(_rk_body), len(_rk_head) + 384 * len(_rk_body)))

# The native port's full-colour crest (Abdul 2026-12-13: "native = full colour"): pcsfocrf.bin, per jersey a long (its list's
# offset), each list = the crest's pixels on frames 1-3 (the same pixels the cartridge crest may use: jersey and yoke, clear of
# the arm) as word nibble number in the block, byte r, g, b, coverage (255 solid; less: blended over the jersey's own pixel), $FFFF
# ends. The logo in its own colours (crest-engine.js method 'full', drawn on black and on white to get each pixel's coverage); a
# hand-made cell (<crests>/faceoff/<TEAM>_<jersey>.png) as it is.
def _rgba_cells(reqs):
    if not reqs: return {}
    pics = {}; lines = []
    for rid, path, under in reqs:
        if path not in pics:
            im = _Image.open(path).convert('RGBA'); pics[path] = dict(width=im.width, height=im.height, rgba=_b64.b64encode(im.tobytes()).decode())
        lines.append(_json.dumps(dict(id=rid, logo=pics[path], method='full', pal=[], under=under, rink=False)))
    out = _sp.run(['node', _ENGINE], input='\n'.join(lines), capture_output=True, text=True)
    if out.returncode: raise SystemExit('crest-engine.js: ' + out.stderr[-2000:])
    return {tuple(a['id']): _b64.b64decode(a['rgba']) for a in map(_json.loads, out.stdout.splitlines())}
def _crest_pixels():
    """every frame's crest pixels: (cell index 0-255, nibble number), as _crest_list takes them (without the jersey colour test)"""
    out = []
    for f in (1, 2, 3):
        lab = _LBL[f]; cx, cy = _CREST[f]
        for yy in range(16):
            for xx in range(16):
                q = (cx - 8 + xx, cy - 8 + yy)
                if q not in _W[f] or lab.get(q) not in _CRESTV: continue
                if any(lab.get((q[0] + d, q[1])) in _ARMV for d in (-1, 1)): continue
                v, tn, px, py = _W[f][q]
                out.append((yy * 16 + xx, ((_PLACE[tn] * 32 + py * 4 + px // 2) * 2 + (px & 1))))
    return sorted(out, key=lambda t: t[1])
_CPX = _crest_pixels()
_freq = []
for k in KEYS:
    p = _halves[(k, 0)][0]
    if p and _manual(k[0], k[1]) is None:
        _freq += [((k[0], k[1], 0), p, [0, 0, 0]), ((k[0], k[1], 1), p, [255, 255, 255])]
_FULL = _rgba_cells(_freq)
_fh = b''; _fl = []; _fseen = {}; _foff = len(KEYS) * 4
for k in KEYS:
    man = _manual(k[0], k[1]); px = None
    if man is not None:
        d = list(man.getdata()); px = [(r, g, b, a) for r, g, b, a in d]
    elif (k[0], k[1], 0) in _FULL:
        bk, wt = _FULL[(k[0], k[1], 0)], _FULL[(k[0], k[1], 1)]; px = []
        for i in range(256):
            cb = bk[i * 4:i * 4 + 3]; cw = wt[i * 4:i * 4 + 3]
            if not bk[i * 4 + 3]: px.append((0, 0, 0, 0)); continue
            a = max(0.0, min(1.0, 1 - sum(w - b for w, b in zip(cw, cb)) / 765))
            px.append(tuple(min(255, round(c / a)) if a > 0 else 0 for c in cb) + (round(a * 255),))
    lst = b''
    if px:
        for ci, nib in _CPX:
            r, g, b, a = px[ci]
            if a >= 8: lst += struct.pack('>HBBBB', nib, r, g, b, a)
    lst += b'\xff\xff'
    if lst not in _fseen: _fseen[lst] = _foff + sum(len(x) for x in _fl); _fl.append(lst)
    _fh += struct.pack('>I', _fseen[lst])
open(f'{OUT}/pcsfocrf.bin', 'wb').write(_fh + b''.join(_fl))
# The native port's PC face (Abdul 2026-12-13, version D: NHL 95 PC's own face shading on the close-up's two players, the light
# skin on the front of the face, the mid on the cheek, the redder neck behind the jaw, the darkest on the jaw and a soft dark-red
# eye dot): pcsfoface.bin, one list for every jersey: word nibble number in the block (frames 1-6), byte k (0 light, 1 mid, 2 neck,
# 3 jaw, 4 eye), byte 0; $FFFF ends. faceoff-face.json lists each frame's pixels as faceoff-map.json does. The tiles keep the
# cartridge's two face shades (slots 6 and 7, NHL94Genesis #526): the port draws these over the picture (pcs_fo_face).
_FACE = _json.load(open(paths.here('faceoff-face.json')))['frames']
_fnib = {}
for _f in range(1, 7):
    for _x, _y, _k in _FACE[str(_f)]:
        assert (_x, _y) in _W[_f], ('faceoff-face.json: frame %d has no pixel at' % _f, _x, _y)
        _v, _tn, _px, _py = _W[_f][(_x, _y)]
        _n = (_PLACE[_tn] * 32 + _py * 4 + _px // 2) * 2 + (_px & 1)
        assert _fnib.get(_n, _k) == _k, ('faceoff-face.json: one tile pixel, two shades', _f, _x, _y)
        _fnib[_n] = _k
open(f'{OUT}/pcsfoface.bin', 'wb').write(b''.join(struct.pack('>HBB', n, k, 0) for n, k in sorted(_fnib.items())) + b'\xff\xff')
print('face-off PC face: %d pixels' % len(_fnib))
print('face-off full-colour crests: %d different, %d bytes' % (sum(1 for x in _fl if len(x) > 2), len(_fh) + sum(len(x) for x in _fl)))
print('face-off close-up: %d templates x 151 tiles (%d in the main ROM), crests %d halves (%s), %d bytes' % (len(TPL), _NB, _ncrest, _LDIR, _crsize))
