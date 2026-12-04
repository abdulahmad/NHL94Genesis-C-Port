#!/usr/bin/env python3
"""The ice's reflections, line shimmer and wear (native/icefx.c) through the game's fades: make icefadetest.

Abdul (2026-12-04): "when the image fades out and in i see the old ice lights and the image wear (and maybe reflection) looks
bright while everything else fades to black". The effects drew their colours at full brightness over a faded picture, and the
frames a fade runs without the game drawing (dfok clear) showed the cartridge's starbursts again.

Each frame of three fades, in 16:9 with White ice (Abdul's set up): the rink fading to the pause screen and back from it
(pause_menus.txt), and the period's end (full_game_30s.txt). The picture with no effect against the picture with them:
  1. no effect pixel is brighter than the brightest pixel of the plain picture (the fade's white, a little leeway): they fade
     with it; on a black frame nothing of theirs shows;
  2. with reflections on, every frame of the rink from the last steady one to black (and from black back to the rink) has
     the reflections in place of the cartridge's starbursts (f*.txt: icefx 3).
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = '.exe' if os.name == 'nt' else ''
NHL94 = os.path.join(ROOT, 'build', 'nhl94' + EXE)
ROM = os.path.join(ROOT, 'NHL 94 (UE) [!].gen')
SCRIPTS = os.path.join(ROOT, 'tools', 'oracle', 'scripts')
OUT = os.path.join(ROOT, 'out', 'icefadetest')
# (script, first frame, last, fade out (to black) or in (from black))
WINDOWS = [('pause_menus.txt', 2690, 2735, 'out'), ('pause_menus.txt', 8420, 8470, 'in'), ('full_game_30s.txt', 3585, 3625, 'out')]
EFFECTS = [('glow', ['--ice-reflections', '3', '--ice-shimmer', '1', '--ice-wear', '3']),
           ('parallax', ['--ice-reflections', '1', '--ice-shimmer', '2', '--ice-wear', '1'])]
LEEWAY = 6          # (of r + g + b: a blend's rounding)


def run(name, script, first, last, extra):
    d = os.path.join(OUT, name)
    os.makedirs(d, exist_ok=True)
    for f in os.listdir(d):
        os.remove(os.path.join(d, f))
    srm = os.path.join(OUT, name + '.srm')
    if os.path.exists(srm):
        os.remove(srm)
    r = subprocess.run([NHL94, '--rom', ROM, '--headless', '--frames', str(last), '--input', os.path.join(SCRIPTS, script),
                        '--widescreen', '--white-ice', '--sram', srm, '--shots', d, '--every', '1'] + extra,
                       cwd=os.path.join(ROOT, 'build'), env=dict(os.environ, NHL94_SHOTS_FROM=str(first), NHL94_SHOTS_STATE='1'),
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if r.returncode:
        sys.exit('nhl94 failed (%d):\n%s' % (r.returncode, r.stderr[-2000:]))
    return d


def ppm(path):
    with open(path, 'rb') as f:
        d = f.read()
    parts = d.split(b'\n', 3)
    w, h = map(int, parts[1].split())
    px = parts[3]
    return w, h, [px[i] + px[i + 1] + px[i + 2] for i in range(0, w * h * 3, 3)]


def state(path):
    with open(path) as f:
        t = f.read().split()
    return int(t[t.index('icefx') + 1])


def main():
    for p in (NHL94, ROM):
        if not os.path.exists(p):
            sys.exit('missing %s' % p)
    os.makedirs(OUT, exist_ok=True)
    fails = 0
    for wi, (script, first, last, way) in enumerate(WINDOWS):
        base = run('base%d' % wi, script, first, last, [])
        frames = sorted(f for f in os.listdir(base) if f.endswith('.ppm'))
        means = {}
        for f in frames:
            w, h, lum = ppm(os.path.join(base, f))
            means[f] = sum(lum) / len(lum)
        # (the fade's frames of the rink: from the last steady one to black, or from black on)
        black = [f for f in frames if means[f] < 1]
        if not black:
            print('FAIL %s %d-%d: no black frame (the fade moved?)' % (script, first, last))
            fails += 1
            continue
        fade = [f for f in frames if (f < black[0] if way == 'out' else f > black[-1])]
        for name, extra in EFFECTS:
            eff = run('%s%d' % (name, wi), script, first, last, extra)
            bright = []
            drawn = 0
            for f in frames:
                w, h, lb = ppm(os.path.join(base, f))
                _, _, le = ppm(os.path.join(eff, f))
                top = max(lb)                          # (the fade's white: the brightest the picture has now)
                for i in range(w * h):
                    if le[i] != lb[i] and le[i] > top + LEEWAY:
                        bright.append((f, i % w, i // w, le[i], top))
                        break
            missing = [f for f in fade if state(os.path.join(eff, f[:-4] + '.txt')) != 3]
            drawn = sum(1 for f in fade if state(os.path.join(eff, f[:-4] + '.txt')) == 3)
            ok = not bright and not missing and drawn
            print('%s %s %d-%d fade %s, %s: %d frames of the rink, reflections in %d%s%s' % (
                'ok  ' if ok else 'FAIL', script, first, last, way, name, len(fade), drawn,
                '; brighter than the picture: ' + ', '.join('%s (%d,%d) %d > %d' % b for b in bright[:4]) if bright else '',
                '; the starbursts back: ' + ' '.join(m[1:7].lstrip('0') for m in missing[:12]) if missing else ''))
            fails += not ok
    if fails:
        sys.exit('%d failed' % fails)
    print('icefadetest: all passed')


if __name__ == '__main__':
    main()
