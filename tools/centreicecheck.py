#!/usr/bin/env python3
"""make centreicecheck: the Realistic centre ice and red line are drawn, and drawn the same, in every view (docs/RENDERING.md).

The centre ice kept going missing: at the screen's edge, in the instant replay's 16:9 sides, in the reverse angle (Abdul
2026-12-04). tools/rendercheck.py did not see it: a picture missing everywhere is "the same everywhere", and it ran without a
roster set, so there was no full-colour centre ice to draw. This check loads one (mods/rosters-modern's current set, the
Rangers at home) and asks, for each view (4:3 and 16:9, the cartridge's sprites and the PC's, the normal angle and the
reverse one), with the instant replay stopped and its camera moved over the rink:

  1. drawn: against the same frame without --real-ice --ice-line, the centre ice's box and the red line each side of it
     have changed (the picture is there, the season's line is there);
  2. the same everywhere: every pixel of the rink in the picture's box and on the line's rows, wherever the camera puts it
     (the middle, the top and bottom edges, the 16:9 sides), is the pixel the frame with the centre ice in the middle has
     for that place of the rink;
  3. the reverse angle: its centre ice is the normal angle's turned half a turn about the rink's middle.

Where the rink is comes from the program (f*.txt: plane B's scroll; f*.src: which pixels are the rink's, not a sprite's or
an overlay's). Needs the ROM as make nhl94 does, numpy and Pillow; the PC variants need NHL 95 PC's disc or files beside
build/nhl94 (skipped, and said so, without them). Writes out/centreicecheck/<variant>.png for a failure. Exit status 1.

  python3 -I tools/centreicecheck.py [--only 169] [--keep]
"""
import argparse
import os
import re
import shutil
import subprocess
import sys

try:
    import numpy as np
    from PIL import Image
except ImportError:
    sys.exit('centreicecheck: needs numpy and Pillow (pip install numpy pillow)')

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rendercheck as rc

OUT = os.path.join(rc.ROOT, 'out', 'centreicecheck')
SET = os.path.join(rc.ROOT, 'mods', 'rosters-modern', 'sets', 'current')
INI = 'play_mode=0\nplayers=1\nteam1=16\nteam2=10\nperiod_length=0\ngoalies=0\nuser_records=1\npenalties=2\nline_changes=2\n'
BASE = ['--white-ice', '--full-logos', '--shadows']
ICE = ['--real-ice', '--ice-text', '--ice-line']
CX, CY, RW, RH = 192, 112, 116, 94        # the picture's box in plane B's coordinates (native/logocolor.c: ICE_CX, ICE_CY)
X0, Y0 = CX - RW // 2, CY - RH // 2
LINE = (56, 327, 109, 114)                # the red line: x from, to; y from, to
SPAN = (0, 384, 40, 184)                  # the part of the rink kept for each frame: x from, to; y from, to
VARIANTS = [
    ('43-genesis', []), ('43-pc', ['--pc-sprites']), ('169-genesis', ['--widescreen']), ('169-pc', ['--widescreen', '--pc-sprites']),
]
CAMS = ['0,0'] + ['%d,%d' % (x, y) for y in range(-208, 265, 24) for x in (-64, 0, 64)]


def run(name, flags, rev, cams):
    d = os.path.join(OUT, name)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    s = os.path.join(d, 'input.txt')
    rc.script(s, rev)
    with open(os.path.join(d, 'setup.ini'), 'w') as f:
        f.write(INI)
    spec, p = [], rc.FIRST + (30 if rev else 0)
    for c in cams:
        spec.append('%d=%s' % (p, c))
        p += rc.HOLD
    env = dict(os.environ, NHL94_TEST_REPLAYCAM=' '.join(spec), NHL94_SHOTS_FROM='3000', NHL94_SHOTS_STATE='1', NHL94_SHOTS_SRC='1')
    r = subprocess.run([rc.NHL94, '--rom', rc.ROM, '--headless', '--frames', str(3040 + p + rc.HOLD), '--input', s, '--shots', d,
                        '--every', '1', '--rosters', SET, '--setup-options', os.path.join(d, 'setup.ini'),
                        '--sram', os.path.join(d, 'game.srm')] + flags, env=env, cwd=d,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if r.returncode:
        sys.exit('nhl94 failed (%d):\n%s' % (r.returncode, r.stderr[-2000:]))
    frames = [int(m.group(1)) for m in re.finditer(r'TEST replaycam pass \d+ frame (\d+)', r.stderr)]
    return d, [f - 1 for f in frames[1:]] + [frames[-1] + rc.HOLD - 1]   # (the last frame at each place: settled)


def rink(d, f):
    """the frame as a map of the rink (SPAN): colours, -1 where the frame does not show the rink there (off the screen, a
    sprite, an overlay) -> the map, the frame's picture, where each of its pixels is on the map (or -1)"""
    c, src, st = rc.load(d, f)
    H, W = c.shape
    M = (W - 256) // 2                    # (the replay is the cartridge's 256 columns: 16:9 has 32 a side)
    hs, vs = int(st['scroll'][2]), int(st['scroll'][3])
    hs, vs = (hs - 1024 if hs >= 512 else hs), (vs - 1024 if vs >= 512 else vs)
    sy, sx = np.mgrid[0:H, 0:W]
    rx, ry = sx - M - hs, sy + vs
    ok = ((src == 0) | (src == 2)) & (rx >= SPAN[0]) & (rx < SPAN[1]) & (ry >= SPAN[2]) & (ry < SPAN[3])
    m = np.full((SPAN[3] - SPAN[2], SPAN[1] - SPAN[0]), -1, np.int64)
    m[ry[ok] - SPAN[2], rx[ok] - SPAN[0]] = c[ok]
    at = np.where(ok, (ry - SPAN[2]) * (SPAN[1] - SPAN[0]) + rx - SPAN[0], -1)
    return m, c, at


def parts():
    """the map's pixels that are the picture's box, and the red line's each side of it"""
    yy, xx = np.mgrid[SPAN[2]:SPAN[3], SPAN[0]:SPAN[1]]
    box = (xx >= X0) & (xx < X0 + RW) & (yy >= Y0) & (yy < Y0 + RH)
    row = (yy >= LINE[2]) & (yy <= LINE[3])
    return box, row & (xx >= LINE[0]) & (xx < X0), row & (xx >= X0 + RW) & (xx <= LINE[1])


def variant(name, flags, rev, keep):
    """-> the failures (strings), the centre ice's map when its frame was read"""
    fails = []
    d, shots = run(name, BASE + ICE + flags, rev, CAMS)
    d0, shots0 = run(name + '-off', BASE + flags, rev, CAMS[:1])
    ref, _, _ = rink(d, shots[0])
    off, _, _ = rink(d0, shots0[0])
    box, left, right = parts()
    both = (ref >= 0) & (off >= 0)
    n = {k: int((both & m & (ref != off)).sum()) for k, m in (('the centre ice', box), ('the red line left of it', left), ('the red line right of it', right))}
    for k, least in (('the centre ice', 1500), ('the red line left of it', 100), ('the red line right of it', 100)):
        if n[k] < least:
            fails.append('%s is not drawn: %d pixels differ from the game without it (at least %d)' % (k, n[k], least))
    bad, seen, worst = 0, 0, None
    edges = {'top': 0, 'bottom': 0, 'left': 0, 'right': 0}
    mine = (box | left | right).ravel()
    flat = ref.ravel()
    for f in shots[1:]:
        if not os.path.exists('%s/f%06d.ppm' % (d, f)):
            continue
        _, c, at = rink(d, f)
        ok = at >= 0
        ok[ok] = mine[at[ok]] & (flat[at[ok]] >= 0)
        if not ok.any():
            continue
        wrong = ok & (c != flat[np.where(ok, at, 0)])
        H, W = c.shape
        boxed = ok.copy()
        boxed[ok] = box.ravel()[at[ok]]
        edges['top'] += bool(boxed[0].any()); edges['bottom'] += bool(boxed[H - 1].any())
        edges['left'] += bool(ok[:, 0].any()); edges['right'] += bool(ok[:, W - 1].any())
        seen += int(ok.sum())
        if wrong.any():
            bad += int(wrong.sum())
            if worst is None or wrong.sum() > worst[1].sum():
                worst = (f, wrong, c)
    if bad:
        fails.append('%d pixels of the centre ice or its line differ from the frame with it in the middle (frame %d the worst)' % (bad, worst[0]))
        a = rc.rgb(worst[2])
        m = a.copy()
        m[worst[1]] = (255, 0, 255)
        pic = np.concatenate([a, np.full((a.shape[0], 4, 3), 48, np.uint8), m], 1)
        Image.fromarray(pic).resize((pic.shape[1] * 2, pic.shape[0] * 2), Image.NEAREST).save(os.path.join(OUT, name + '.png'))
    for k, v in edges.items():
        if not v:
            fails.append('the camera never put the centre ice or its line at the screen\'s %s edge: the check is not testing it' % k)
    print('%-16s %s: drawn %d / %d / %d pixels, %d pixels of it checked in %d camera places, %d differ' % (
        name, 'FAIL' if fails else 'ok', n['the centre ice'], n['the red line left of it'], n['the red line right of it'], seen, len(shots) - 1, bad))
    if not keep and not fails:
        shutil.rmtree(d, ignore_errors=True)
    shutil.rmtree(d0, ignore_errors=True)
    return fails, ref


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--only', default='')
    ap.add_argument('--keep', action='store_true')
    o = ap.parse_args()
    if not os.path.exists(rc.ROM):
        sys.exit('centreicecheck: no ROM at %s' % rc.ROM)
    pc = any(os.path.exists(os.path.join(rc.ROOT, 'build', n)) for n in ('NHL95.iso', 'NHL95.PC', 'nhl95.iso'))
    failed = []
    for name, flags in VARIANTS:
        if o.only and o.only not in name:
            continue
        if '--pc-sprites' in flags and not pc:
            print('%-16s skipped: no NHL 95 PC disc or files beside build/nhl94' % name)
            continue
        refs = {}
        for rev in (False, True):
            full = name + ('-rev' if rev else '')
            fails, refs[rev] = variant(full, flags, rev, o.keep)
            for s in fails:
                print('    ' + s)
            if fails:
                failed.append(full)
        # the reverse angle's centre ice: the normal angle's turned half a turn about the rink's middle (2 * CX - 1 - x, 2 * CY - 1 - y)
        box, _, _ = parts()
        a, b = refs[False], refs[True]
        turned = np.full_like(a, -1)
        yy, xx = np.mgrid[SPAN[2]:SPAN[3], SPAN[0]:SPAN[1]]
        tx, ty = 2 * CX - 1 - xx - SPAN[0], 2 * CY - 1 - yy - SPAN[2]
        ok = (tx >= 0) & (tx < a.shape[1]) & (ty >= 0) & (ty < a.shape[0])
        turned[ok] = a[ty[ok], tx[ok]]
        both = box & (turned >= 0) & (b >= 0)
        diff = int((both & (turned != b)).sum())
        good = int(both.sum()) >= 1500 and diff * 100 <= int(both.sum()) * 8
        print('%-16s %s: the reverse angle\'s centre ice is the normal one turned round (%d of %d pixels differ)' % (
            name + '-turn', 'ok' if good else 'FAIL', diff, int(both.sum())))
        if not good:
            failed.append(name + '-turn')
    if failed:
        print('centreicecheck: %d failed (%s)' % (len(failed), ', '.join(failed)))
        sys.exit(1)
    print('centreicecheck: ok')


if __name__ == '__main__':
    main()
