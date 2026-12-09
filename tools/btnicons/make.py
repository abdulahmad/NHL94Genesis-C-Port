"""Button icons' data (native/btnicons_data.inc) from frames of the game and the pieces here.

Each target is a screen that names a button: the game's own frame (a --shots picture of the port with Button icons off), the cells
under it (NHL94_BTNICONS_DUMP: plane A's or the window's cell under each screen cell, its tile's hash, and the picture without plane
A), and that frame redrawn for the PlayStation and the Xbox (the functions below: the PlayStation pieces and the Xbox replay panel
and option discs from pieces/, the Xbox letters drawn by icons.py, the words OPTIONS and MENU in the game's own letters). The
cells that differ (and the context cells named) become the target: their tiles' hashes, and for each set a picture of them in
which a pixel is kept, shows what is beneath plane A, or is a colour.

The frames (the port built, the retail ROM beside it, from the port's folder; CAP any folder):
  NHL94_BTNICONS_DUMP=$CAP/rp  ./build/nhl94 --rom ROM --headless --frames 4045 --input tools/btnicons/replay.txt --sram $CAP/s1 --shots $CAP/rp --every 10
  NHL94_BTNICONS_DUMP=$CAP/ne  ./build/nhl94 --rom ROM --headless --frames 1705 --input tools/oracle/scripts/name_entry.txt --sram $CAP/s2 --shots $CAP/ne --every 100
  NHL94_BTNICONS_DUMP=$CAP/ros ./build/nhl94 --rom ROM --headless --frames 4005 --input tools/oracle/scripts/full_game_30s.txt --sram $CAP/s3 --shots $CAP/ros --every 100
  NHL94_BTNICONS_DUMP=$CAP/lc  ./build/nhl94 --rom ROM --headless --frames 3700 --input tools/oracle/scripts/full_game_30s.txt --setup-options tools/btnicons/lines.ini --sram $CAP/s4 --shots $CAP/lc --every 30
then: python3 -I tools/btnicons/make.py $CAP native/btnicons_data.inc [preview.png]"""
import os
import sys
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from icons import put, colour, MAP  # noqa: E402

CAP = OUT = PREVIEW = None
WHITE, BLACK = (238, 238, 238), (0, 0, 0)


def load(name, frame):
    return Image.open('%s/%s/f%06d.ppm' % (CAP, name, frame)).convert('RGB')


def piece(name):
    return Image.open(os.path.join(HERE, 'pieces', name + '.png')).convert('RGB')


# ---- the replay options box's small font: the cartridge's footer and the French one of the pieces; B and X drawn the same way
def footer_glyphs():
    out = {}
    for im, y0, text in ((load('rp', 4040), 0, 'START=RETURN TO GAME'), (piece('footer_fra'), -70, 'TOUCHE OPTIONS=RETOUR')):
        p = im.load()
        ink = lambda x: any(p[x, y + y0] == WHITE for y in range(74, 84))  # noqa: E731
        groups, cur = [], None
        for x in range(27, 135):
            if ink(x) and cur is None:
                cur = x
            if not ink(x) and cur is not None:
                groups.append((cur, x))
                cur = None
        for ch, (a, b) in zip(text.replace(' ', ''), groups):
            if ch not in out:
                out[ch] = [[1 if p[x, y + y0] == WHITE else 0 for x in range(a, b)] for y in range(76, 81)]
    out['B'] = [[1, 1, 1, 0], [1, 0, 0, 1], [1, 1, 1, 0], [1, 0, 0, 1], [1, 1, 1, 0]]
    out['X'] = [[1, 0, 0, 0, 1], [0, 1, 0, 1, 0], [0, 0, 1, 0, 0], [0, 1, 0, 1, 0], [1, 0, 0, 0, 1]]
    return out


GLY = None


def footer_text(im, text, x0=27, x1=134):
    global GLY
    GLY = GLY or footer_glyphs()
    w = sum((len(GLY[c][0]) + 1) if c != ' ' else 3 for c in text) - 1
    p = im.load()
    for y in range(75, 83):
        for x in range(x0 + 1, x1 - 1):
            p[x, y] = (102, 102, 102)
    x = x0 + (x1 - x0 - w) // 2
    for c in text:
        if c == ' ':
            x += 3
            continue
        g = GLY[c]
        for j, row in enumerate(g):
            for i, v in enumerate(row):
                if v:
                    p[x + i, 76 + j] = WHITE
                    if p[x + i + 1, 77 + j] != WHITE:
                        p[x + i + 1, 77 + j] = BLACK
        x += len(g[0]) + 1


PSCOL = {'O': (238, 102, 102), 'SQ': (238, 170, 204), 'X': (136, 204, 238)}   # the line box pieces' colours


def tint(im, x, y, col):
    p = im.load()
    for j in range(8):
        for i in range(8):
            if p[x + i, y + j] != BLACK:
                p[x + i, y + j] = col


# ---- the 8 x 8 font: the letters of the name entry screen's letter grid
def grid_cell(ch):
    rows = ['ABCDEF', 'GHIJKL', 'MNOPQR', 'STUVWX', 'YZ.12']
    for r, s in enumerate(rows):
        if ch in s:
            c = s.index(ch)
            g = load('ne', 1700).crop((200 + 16 * c, 136 + 16 * r, 208 + 16 * c, 144 + 16 * r))
            p = g.load()
            for y in range(8):
                for x in range(8):
                    if p[x, y] != (34, 238, 238):
                        p[x, y] = BLACK
            return g
    raise KeyError(ch)


def write_cells(im, x, y, text):
    for k, ch in enumerate(text):
        if ch == ' ':
            im.paste(BLACK, (x + 8 * k, y, x + 8 * k + 8, y + 8))
        else:
            im.paste(grid_cell(ch), (x + 8 * k, y))


def copy_cells(im, src, sx, sy, n, dx, dy):
    im.paste(src.crop((sx, sy, sx + 8 * n, sy + 8)), (dx, dy))


def xicon(im, x, y, fn):
    """the Xbox's in an 8 x 8 cell: the coloured letter"""
    im.paste(BLACK, (x, y, x + 8, y + 8))
    put(im.load(), x, y, MAP[fn]['xb'], colour(MAP[fn]['xb'], WHITE))


# ---- the screens: (the game's frame, each set's)
def replay_panel(s):
    im = load('rp', 3160)
    im.paste(piece('ps_panel' if s == 'ps' else 'xb_panel').crop((0, 0, 64, 18)), (16, 16))   # the buttons; the arrows stay the game's (it lights the one playing)
    return im


def options_box(s):
    im = load('rp', 4040)
    im.paste(piece('ps_discs' if s == 'ps' else 'xb_discs'), (18, 28))   # the two button discs; the words stay
    footer_text(im, 'OPTIONS BUTTON=EXIT' if s == 'ps' else 'MENU BUTTON=EXIT')
    return im


def line_box(s):
    im = load('lc', 3690)
    if s == 'ps':
        im.paste(piece('ps_line'), (184, 192))
    else:
        for k, fn in enumerate('ABC'):
            xicon(im, 184, 192 + 8 * k, fn)
    return im


def name_grid(s):
    im = load('ne', 1700)
    im.paste(piece('ps_name'), (16, 176))
    if s == 'ps':
        for k, c in enumerate(('O', 'SQ', 'X')):
            tint(im, 16, 176 + 8 * k, PSCOL[c])
    else:
        for k, fn in enumerate('CAB'):
            xicon(im, 16, 176 + 8 * k, fn)
        src = im.copy()
        im.paste(BLACK, (16, 200, 176, 208))
        write_cells(im, 16, 200, 'MENU')
        copy_cells(im, src, 16 + 7 * 8, 200, 13, 16 + 4 * 8, 200)   # " button - save"
    return im


def name_log(s):
    im = load('ne', 1600)
    src = im.copy()
    im.paste(BLACK, (16, 184, 168, 192))
    copy_cells(im, src, 16, 184, 6, 16, 184)                       # "Press "
    word = 'OPTIONS' if s == 'ps' else 'MENU'
    write_cells(im, 16 + 6 * 8, 184, word)
    copy_cells(im, src, 16 + 11 * 8, 184, 3, 16 + (6 + len(word)) * 8, 184)   # " to"
    if s == 'ps':
        im.paste(piece('ps_name').crop((0, 16, 8, 24)), (16 + 6 * 8, 200))   # the cross
        tint(im, 16 + 6 * 8, 200, PSCOL['X'])
    else:
        xicon(im, 16 + 6 * 8, 200, 'B')
    return im


def roster(s):
    im = load('ros', 4000)
    under = Image.open('%s/ros/f%06d.under.ppm' % (CAP, 3999)).convert('RGB')
    p, u = im.load(), under.load()
    y = next(y for y in range(196, 224) if any(p[x, y][0] > 200 and p[x, y][1] > 200 and p[x, y][2] < 100 for x in range(96, 104)))
    for j in range(8):
        for i in range(8):
            p[96 + i, y + j] = u[96 + i, y + j]        # the letter gone: what is beneath it
    if s == 'ps':
        q = piece('ps_line').crop((0, 0, 8, 8)).load()   # the square
        for j in range(8):
            for i in range(8):
                if q[i, j] != BLACK:
                    p[96 + i, y + j] = q[i, j]
    else:
        put(p, 96, y, 'xX', colour('xX', None))
    return im


# name, the frames' folder, the frame, the screen, the context cells (left, top, right, bottom) the target also matches
TARGETS = [
    ('replay panel', 'rp', 3160, replay_panel, (0, 0, 0, 0)),
    ('replay options', 'rp', 4040, options_box, (0, 0, 0, 0)),
    ('line box', 'lc', 3690, line_box, (1, 0, 0, 0)),
    ('name entry letters', 'ne', 1700, name_grid, (0, 0, 0, 0)),
    ('name entry log', 'ne', 1600, name_log, (0, 0, 0, 0)),
    ('roster switch teams', 'ros', 4000, roster, (0, 0, 15, 0)),
]


def cells_of(name, frame):
    cells, w = {}, None
    for line in open('%s/%s/f%06d.cells' % (CAP, name, frame - 1)):
        if line.startswith('#'):
            w = int(line.split()[2])
            continue
        cx, cy, pl, pcx, pcy, fx, fy, e, h = line.split()
        cells[int(cx), int(cy)] = (int(pl), int(pcx), int(pcy), int(fx), int(fy), int(e, 16), int(h, 16))
    return cells, w


def main():
    global CAP, OUT, PREVIEW
    CAP, OUT = sys.argv[1], sys.argv[2]
    PREVIEW = sys.argv[3] if len(sys.argv) > 3 else None
    out = ['/* Button icons\' targets (native/btnicons.c): made by tools/btnicons/make.py, do not edit */']
    previews = []
    for ti, (title, folder, frame, fn, ctx) in enumerate(TARGETS):
        gen = load(folder, frame)
        under = Image.open('%s/%s/f%06d.under.ppm' % (CAP, folder, frame - 1)).convert('RGB')
        sets = [fn('ps'), fn('xb')]
        W, H = gen.size
        gp, up = gen.load(), under.load()
        sp = [s.load() for s in sets]
        diff = [(x, y) for y in range(H) for x in range(W) if any(q[x, y] != gp[x, y] for q in sp)]
        if not diff:
            raise SystemExit(title + ': nothing differs')
        x0 = min(x for x, _ in diff) // 8 - ctx[0]
        y0 = min(y for _, y in diff) // 8 - ctx[1]
        x1 = max(x for x, _ in diff) // 8 + 1 + ctx[2]
        y1 = max(y for _, y in diff) // 8 + 1 + ctx[3]
        cells, _ = cells_of(folder, frame)
        c0 = cells[x0, y0]
        hashes = []
        for cy in range(y0, y1):
            for cx in range(x0, x1):
                c = cells[cx, cy]
                if c[0] != c0[0] or c[3] or c[4] or c[1] - c0[1] != cx - x0 or c[2] - c0[2] != cy - y0:
                    raise SystemExit('%s: cell %d,%d is not on the same plane in a row: %r' % (title, cx, cy, c))
                hashes.append(c[6])
        tw, th = x1 - x0, y1 - y0
        sym = 't%d' % ti
        out.append('#define %s_W %d\n#define %s_H %d' % (sym, tw, sym, th))
        out.append('static const uint32_t %s_hash[%d] = { %s };' % (sym, tw * th, ', '.join('0x%08Xu' % h for h in hashes)))
        for k, s in enumerate(('ps', 'xb')):
            pal, pix = [], []
            for y in range(y0 * 8, y1 * 8):
                for x in range(x0 * 8, x1 * 8):
                    c = sp[k][x, y]
                    if c == gp[x, y]:
                        pix.append(0)
                    elif c == up[x, y]:
                        pix.append(1)
                    else:
                        if c not in pal:
                            pal.append(c)
                        pix.append(2 + pal.index(c))
            if len(pal) > 254:
                raise SystemExit(title + ': too many colours')
            out.append('static const uint32_t %s_%s_pal[%d] = { %s };' % (sym, s, max(len(pal), 1),
                       ', '.join('0xFF%02X%02X%02Xu' % c for c in pal) or '0'))
            rows = []
            for r in range(0, len(pix), 64):
                rows.append('    ' + ','.join(str(v) for v in pix[r:r + 64]) + ',')
            out.append('static const uint8_t %s_%s_pix[%d] = {\n%s\n};' % (sym, s, len(pix), '\n'.join(rows)))
        previews.append((title, gen.crop((x0 * 8 - 16, y0 * 8 - 16, x1 * 8 + 16, y1 * 8 + 16)),
                         [q.crop((x0 * 8 - 16, y0 * 8 - 16, x1 * 8 + 16, y1 * 8 + 16)) for q in sets]))
        print('%-22s %2dx%-2d cells at %d,%d (plane %s %d,%d)' % (title, tw, th, x0, y0, 'A' if c0[0] == 1 else 'window', c0[1], c0[2]))
    out.append('static const bi_target targets[] = {')
    for ti, (title, *_rest) in enumerate(TARGETS):
        out.append('    { "%s", %s_W, %s_H, %s_hash, { %s_ps_pix, %s_xb_pix }, { %s_ps_pal, %s_xb_pal } },' % ((title,) + ('t%d' % ti,) * 7))
    out.append('};')
    with open(OUT, 'w') as f:
        f.write('\n'.join(out) + '\n')
    if PREVIEW:
        from PIL import ImageDraw
        z = 3
        W = max(sum(p.width * z + 20 for p in [g] + q) for _, g, q in previews) + 20
        H = sum(max(p.height for p in [g] + q) * z + 40 for _, g, q in previews) + 20
        S = Image.new('RGB', (W, H), (24, 26, 32))
        d = ImageDraw.Draw(S)
        y = 10
        for title, g, q in previews:
            d.text((20, y), 'Native port: ' + title + '  (Genesis | PlayStation | Xbox)', fill=(255, 220, 90))
            x = 20
            for p in [g] + q:
                S.paste(p.resize((p.width * z, p.height * z), Image.NEAREST), (x, y + 18))
                x += p.width * z + 20
            y += max(p.height for p in [g] + q) * z + 40
        S.save(PREVIEW)


if __name__ == '__main__':
    main()
