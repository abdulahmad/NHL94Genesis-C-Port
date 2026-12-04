#!/usr/bin/env python3
"""make rendercheck: the picture checked the same way everywhere on the screen (docs/RENDERING.md).

The bugs that kept coming back (the centre ice not drawn at the screen's edge, junk in the 16:9 sides, sprites cut at the
edges, the reverse angle's junk, layers in the wrong order only in some places) have one thing in common: a spot of the
rink looked different depending on where on the screen it was. So this test holds the game still (the instant replay,
stopped) and moves the camera over every place it can go, a frame at each, in 4:3 and 16:9, with the cartridge's sprites
and the PC's, the normal angle and the reverse one. Each spot of the rink must then look the same in every frame it is
in: at the middle, at the 4:3 edge, in the 16:9 sides. What does not is a bug, and the report shows it (magenta) beside
how the same spot looks when it is nearest the screen's middle.

Left out, by what the program says each pixel is (f*.src, f*.txt beside each shot, written with NHL94_SHOTS_SRC and
NHL94_SHOTS_STATE): plane A and the window (the replay's icons and banner: pinned to the screen), the off-screen arrows
(pinned to the screen's edge), and what is the same on the screen in 9 of 10 frames (pinned to the screen too).

  python3 -I tools/rendercheck.py                  every variant
  python3 -I tools/rendercheck.py --only 169-pc    the variants whose name has it
  python3 -I tools/rendercheck.py --step 16        a coarser camera grid (quicker)

Needs the ROM as make nhl94 does, numpy and Pillow; the PC variants need NHL 95 PC's disc or files beside build/nhl94
(skipped, and said so, without them). Writes out/rendercheck/<variant>/ (the shots, deleted when it passes, unless --keep)
and out/rendercheck/<variant>.png (the failures). Exit status 1 when any variant fails.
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
    sys.exit('rendercheck: needs numpy and Pillow (pip install numpy pillow)')

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = '.exe' if os.name == 'nt' else ''
NHL94 = os.path.join(ROOT, 'build', 'nhl94' + EXE)
ROM = os.path.join(ROOT, 'NHL 94 (UE) [!].gen')
GAME = os.path.join(ROOT, 'tools', 'oracle', 'scripts', 'full_game_30s.txt')
OUT = os.path.join(ROOT, 'out', 'rendercheck')

# the game to the opening faceoff and some play (the seed 1994 script), then the pause menu's Instant Replay: it opens stopped
ENTER = ['2880:', '2900:START', '2906:', '2990:DOWN', '2996:', '3014:C', '3020:']
HOLD = 8                 # frames at each camera place (the picture follows the camera a few frames behind)
FIRST = 20               # the replay's first pass moved to
N = 1024                 # the planes' scroll wraps at 1024

# Abdul's look (16:9 adds --widescreen; pc adds --pc-sprites): white ice, the realistic centre ice and logos, shadows
LOOK = ['--white-ice', '--real-ice', '--full-logos', '--shadows']
REVERSE = ['3052:START', '3058:', '3066:C', '3072:']   # (the replay's banner, then C: the reverse angle, its own map of the rink; still stopped)
VARIANTS = [
    ('43-genesis', []),
    ('43-pc', ['--pc-sprites']),
    ('169-genesis', ['--widescreen']),
    ('169-pc', ['--widescreen', '--pc-sprites']),
    ('43-genesis-rev', ['rev']),
    ('43-pc-rev', ['--pc-sprites', 'rev']),
    ('169-genesis-rev', ['--widescreen', 'rev']),
    ('169-pc-rev', ['--widescreen', '--pc-sprites', 'rev']),
]


def script(path, rev=False):
    with open(GAME) as f:
        lines = f.read().split('\n')
    events = [e for e in lines[1].split(',') if e and int(e.split(':')[0]) < 2880] + ENTER + (REVERSE if rev else [])
    with open(path, 'w') as f:
        f.write('# rendercheck: tools/oracle/scripts/full_game_30s.txt to frame 2880, then the Instant Replay (stopped)\n')
        f.write(','.join(events) + '\n')


def sweep(name, flags, step):
    d = os.path.join(OUT, name)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    rev = 'rev' in flags
    flags = [f for f in flags if f != 'rev']
    s = os.path.join(OUT, name + '.txt')
    script(s, rev)
    xs = list(range(-64, 65, step))            # (past the camera's reach: it stops at the rink's ends, as it should)
    ys = list(range(-208, 265, step * 2))
    spec, p = [], FIRST + (30 if rev else 0)
    for k, y in enumerate(ys):                 # (a row at a time, back and forth: the picture never has far to go)
        for x in (xs if k % 2 == 0 else xs[::-1]):
            spec.append('%d=%d,%d' % (p, x, y))
            p += HOLD
    env = dict(os.environ, NHL94_TEST_REPLAYCAM=' '.join(spec), NHL94_SHOTS_FROM='3000', NHL94_SHOTS_STATE='1',
               NHL94_SHOTS_SRC='1')
    r = subprocess.run([NHL94, '--rom', ROM, '--headless', '--frames', str(3040 + p + HOLD), '--input', s,
                        '--shots', d, '--every', '1'] + LOOK + flags, env=env, cwd=d,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if r.returncode:
        sys.exit('nhl94 failed (%d):\n%s' % (r.returncode, r.stderr[-2000:]))
    frames = [int(m.group(1)) for m in re.finditer(r'TEST replaycam pass \d+ frame (\d+)', r.stderr)]
    shots = [f - 1 for f in frames[1:]] + [frames[-1] + HOLD - 1]   # (the last frame at each place: settled)
    with open(d + '.shots', 'w') as f:
        f.write('\n'.join(map(str, shots)) + '\n')
    return d, shots


def played(name, flags):
    """the reverse angle played (C at 3080), PC sprites on: frames where the PC's men lost their sprite table entries (and the
    cartridge's showed instead, Abdul 2026-12-04); the hook's lists must match the table on every frame"""
    d = os.path.join(OUT, name)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    s = os.path.join(OUT, name + '.txt')
    script(s, True)
    with open(s) as f:
        t = f.read().rstrip('\n') + ',3080:C,3086:\n'
    with open(s, 'w') as f:
        f.write(t)
    env = dict(os.environ, PCSPR_LOG='1', NHL94_SHOTS_FROM='3080')   # (the pictures are only put together for a shot)
    r = subprocess.run([NHL94, '--rom', ROM, '--headless', '--frames', '3400', '--input', s, '--shots', d, '--every', '1']
                       + LOOK + flags, env=env, cwd=d,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    shutil.rmtree(d, ignore_errors=True)
    if r.returncode:
        sys.exit('nhl94 failed (%d):\n%s' % (r.returncode, r.stderr[-2000:]))
    return sum(1 for m in re.finditer(r'pcspr: no match at frame (\d+)', r.stderr) if int(m.group(1)) >= 3080)   # (the replay's
    # (the console's frames, a few ahead of the script's): a menu's own sprites before it never match the game's men, nor should)


def load(d, f):
    a = np.asarray(Image.open('%s/f%06d.ppm' % (d, f))).astype(np.int64)
    src = np.asarray(Image.open('%s/f%06d.src' % (d, f)))
    t = open('%s/f%06d.txt' % (d, f)).read().split()
    st = {}
    k = 0
    while k < len(t):                          # ("name v v v ..." runs)
        if not re.match(r'-?\d', t[k]) and not re.match(r'^[0-9a-f]+$', t[k]):
            name, vals = t[k], []
            k += 1
            while k < len(t) and re.match(r'^-?[0-9a-f]+$', t[k]):
                vals.append(t[k])
                k += 1
            st[name] = vals
        else:
            k += 1
    return (a[..., 0] << 16) | (a[..., 1] << 8) | a[..., 2], src, st


def check(d, shots):
    """-> [(frame, bad mask, picture, reference)], the screen-pinned mask"""
    pics = [load(d, f) for f in shots if os.path.exists('%s/f%06d.ppm' % (d, f))]
    H, W = pics[0][0].shape
    M = (W - 256) // 2 if W > 256 else 0       # (16:9: the 256 replay with 32 a side)
    stack = np.sort(np.stack([p[0] for p in pics]), 0)
    run = np.ones(stack.shape[1:], int)
    best = np.ones(stack.shape[1:], int)
    for k in range(len(pics) - 1):             # the longest run of one colour at each screen pixel
        run = np.where(stack[k + 1] != stack[k], 1, run + 1)
        best = np.maximum(best, run)
    pinned = best >= 0.9 * len(pics)
    sy, sx = np.mgrid[0:H, 0:W]
    middle = np.abs(sx - W / 2) + np.abs(sy - H / 2)
    ref = np.full(N * N, -1, np.int64)
    refd = np.full(N * N, 1e9)
    keep = []
    for (c, src, st), f in zip(pics, shots):
        hs, vs = int(st['scroll'][2]), int(st['scroll'][3])    # (plane B: the rink)
        at = ((sy + vs) % N) * N + (sx - M - hs) % N
        skip = pinned | (src == 1)
        a = [int(v) for v in st.get('arrows', [])]
        for i in range(0, len(a), 2):          # (the off-screen arrows, pinned to the screen's edge: their sprite pixels within 24 of the place)
            x0, y0 = a[i] + M, a[i + 1]
            box = (slice(max(0, y0 - 24), max(0, y0 + 25)), slice(max(0, x0 - 24), max(0, x0 + 25)))
            arrow = np.zeros_like(skip)
            arrow[box] = src[box] == 3
            near = arrow.copy()               # (and the pixels by it: white ice's starbursts are told by their neighbours)
            near[1:] |= arrow[:-1]; near[:-1] |= arrow[1:]; near[:, 1:] |= arrow[:, :-1]; near[:, :-1] |= arrow[:, 1:]
            edge = np.zeros_like(skip)        # (an arrow past the screen's edge: the screen's edge row or column by it)
            edge[0, :] = edge[-1, :] = True
            edge[:, 0] = edge[:, -1] = True
            edge[:, M - 1:M + 1] = edge[:, W - M - 1:W - M + 1] = M > 0
            inbox = np.zeros_like(skip)
            inbox[box] = True
            skip |= near | (edge & inbox)
        better = (middle < refd[at]) & ~skip
        ref[at[better]] = c[better]
        refd[at[better]] = middle[better]
        keep.append((f, at, skip, c))
    out = []
    for f, at, skip, c in keep:
        r = ref[at]
        bad = (r != c) & ~skip & (r >= 0)
        out.append((f, bad, c, r))
    return out, pinned


def middle(d4, s4, d16, s16):
    """the 16:9 picture's middle 256 against the 4:3 picture at the same camera place (the same plane B scroll): they must be
    the same but for what is pinned to the screen's edge (the replay's icon and banner, moved out into the sides; the
    off-screen arrows) -> [(frame, bad mask, 16:9 middle, 4:3)]"""
    out = []
    for f4, f16 in zip(s4, s16):
        if not (os.path.exists('%s/f%06d.ppm' % (d4, f4)) and os.path.exists('%s/f%06d.ppm' % (d16, f16))):
            continue
        a, sa, ta = load(d4, f4)
        b, sb, tb = load(d16, f16)
        if a.shape[1] != 256 or b.shape[1] != 320 or ta['scroll'][2:] != tb['scroll'][2:]:
            continue                           # (the camera stopped at another place: 16:9 stops 32 sooner)
        b, sb = b[:, 32:288], sb[:, 32:288]
        skip = (sa == 1) | (sb == 1)
        for arr in (ta.get('arrows', []), tb.get('arrows', [])):
            v = [int(x) for x in arr]
            for i in range(0, len(v), 2):
                x0, y0 = v[i], v[i + 1]
                skip[max(0, y0 - 24):max(0, y0 + 25), max(0, x0 - 24):max(0, x0 + 25)] = True
        bad = (a != b) & ~skip
        out.append((f16, bad, b, a))
    return out


def rgb(c):
    return np.stack([(c >> 16) & 255, (c >> 8) & 255, c & 255], -1).astype(np.uint8)


def sheet(res, path, n=6):
    order = sorted(range(len(res)), key=lambda k: -res[k][1].sum())
    pick = []
    for k in order:
        if not res[k][1].any():
            break
        if all(abs(k - j) > 8 for j in pick):
            pick.append(k)
        if len(pick) >= n:
            break
    if not pick:
        return
    rows = []
    for k in pick:
        f, bad, c, r = res[k]
        a = rgb(c)
        m = a.copy()
        m[bad] = (255, 0, 255)
        rr = rgb(np.where(r < 0, 0, r))
        gap = np.full((a.shape[0], 4, 3), 48, np.uint8)
        rows.append(np.concatenate([a, gap, m, gap, rr], 1))
    pic = np.concatenate([np.concatenate([r, np.full((4, r.shape[1], 3), 48, np.uint8)]) for r in rows])
    Image.fromarray(pic).resize((pic.shape[1] * 2, pic.shape[0] * 2), Image.NEAREST).save(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--only', default='')
    ap.add_argument('--step', type=int, default=8)
    ap.add_argument('--keep', action='store_true')
    ap.add_argument('--allow', type=int, default=0, help='bad pixels a variant may have (default 0)')
    o = ap.parse_args()
    if not os.path.exists(ROM):
        sys.exit('rendercheck: no ROM at %s' % ROM)
    pc = any(os.path.exists(os.path.join(ROOT, 'build', n)) for n in ('NHL95.iso', 'NHL95.PC', 'nhl95.iso'))
    failed, kept = [], {}
    for name, flags in VARIANTS:
        if o.only and o.only not in name:
            continue
        if '--pc-sprites' in flags and not pc:
            print('%-12s skipped: no NHL 95 PC disc or files beside build/nhl94' % name)
            continue
        d, shots = sweep(name, flags, o.step)
        res, pinned = check(d, shots)
        bad = sum(int(r[1].sum()) for r in res)
        frames = sum(1 for r in res if r[1].any())
        png = os.path.join(OUT, name + '.png')
        if os.path.exists(png):
            os.remove(png)
        ok = bad <= o.allow
        print('%-12s %s: %d camera places, %d frames with a spot that looks different, %d pixels%s' % (
            name, 'ok' if ok else 'FAIL', len(res), frames, bad, '' if ok else ' (%s)' % png))
        if not ok:
            sheet(res, png)
            failed.append(name)
        kept[name] = (d, shots)
        if not ok:
            continue
    for name, flags in [('43-pc-revplay', ['--pc-sprites']), ('169-pc-revplay', ['--widescreen', '--pc-sprites'])]:
        if (o.only and o.only not in name) or not pc:
            continue
        lost = played(name, flags)
        print('%-12s %s: the reverse angle playing, %d frames where the PC sprites lost their table entries' % (
            name, 'ok' if not lost else 'FAIL', lost))
        if lost:
            failed.append(name)
    for name in [n for n in kept if n.startswith('169-')]:   # (on the 256 wide replay: the 16:9 middle is the 4:3 picture)
        twin = '43-' + name[4:]
        if twin not in kept:
            continue
        res = middle(kept[twin][0], kept[twin][1], kept[name][0], kept[name][1])
        bad = sum(int(r[1].sum()) for r in res)
        png = os.path.join(OUT, name + '-middle.png')
        if os.path.exists(png):
            os.remove(png)
        ok = bad <= o.allow
        print('%-12s %s: the 16:9 middle against the 4:3 picture, %d camera places, %d frames differ, %d pixels%s' % (
            name, 'ok' if ok else 'FAIL', len(res), sum(1 for r in res if r[1].any()), bad, '' if ok else ' (%s)' % png))
        if not ok:
            sheet(res, png)
            failed.append(name + ' middle')
    if not o.keep:
        for name, (d, shots) in kept.items():
            if not any(f.startswith(name) or f.startswith('169-' + name[3:]) or f.startswith('43-' + name[4:]) for f in failed):
                shutil.rmtree(d, ignore_errors=True)
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
