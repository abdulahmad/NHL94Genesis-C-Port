# the controller setup's skater (the jersey selector): NHL 95 PC's anthem frame 369 drawn through each template, the
# same way as every in-game frame (the template's PC colour -> slot table), so it shows each jersey as its in-game
# sprites do. Exec'd after gen7.py (needs TPL, JREC, KEYS, PF, tilebytes, OUT, np, struct).
#   pcsanthem.bin : per template (TPL order) 24 x 40: 3 x 4 tiles then 3 x 1, column order (480 bytes)
#   pcsalut.bin   : per jersey (KEYS order) two words: the anthem of its SSF2 half's template, of its base half's
#   pcsacrest.bin : the frame's crest pixels (the same place in every template), by nibble: word nibble number in the
#                   480 bytes (2 x byte + 1 for an odd x), byte crest cell + 1 (pcsclut.bin gives the jersey's slot), 0;
#                   in nibble order, ended by $FFFF. The ROM puts each jersey's crest colours in as it writes the tiles
_ANF = 369
_out = b''
for T in TPL:
    idx = T['lut'][PF[_ANF]]; h, w = idx.shape
    g = np.zeros((40, 24), np.uint8); g[4:4+h, 2:2+w] = idx
    _out += b''.join(tilebytes(g[r*8:r*8+8, c*8:c*8+8]) for c in range(3) for r in range(4))
    _out += b''.join(tilebytes(g[32:40, c*8:c*8+8]) for c in range(3))
assert len(_out) == 480*len(TPL)
_px = PF[_ANF]; _cr = []
for _y, _x in zip(*np.nonzero(np.isin(_px, CV))):
    _v = int(_px[_y, _x]); _gy, _gx = _y + 4, _x + 2
    _t = (_gx >> 3) * 4 + (_gy >> 3) if _gy < 32 else 12 + (_gx >> 3)
    _cr.append(((_t * 32 + (_gy & 7) * 4 + ((_gx & 7) >> 1)) * 2 + (_gx & 1), ((_v - 0xC0) >> 4) * 5 + (_v & 15) + 1))
_cr.sort()
open(f'{OUT}/pcsacrest.bin', 'wb').write(b''.join(struct.pack('>HBB', n, c, 0) for n, c in _cr) + b'\xff\xff')
open(f'{OUT}/pcsanthem.bin', 'wb').write(_out)
with open(f'{OUT}/pcsalut.bin', 'wb') as f:
    for k in KEYS:
        r = JREC[k]; f.write(struct.pack('>HH', r['full'] if r['full'] >= 0 else r['base'], r['base']))
print('anthem', len(_out), 'bytes,', len(KEYS), 'jerseys,', len(_cr), 'crest pixels')
