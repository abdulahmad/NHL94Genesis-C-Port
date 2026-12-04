#!/usr/bin/env python3
"""make benchcheck: the PC's bench players cover the cartridge's bench art (docs/RENDERING.md).

With PC sprites on, the benches' men are NHL 95 PC's (native/pcspr.c, bench_draw): the cartridge's painted men on plane B are
cleared to the floor and the PC's men drawn over it, seated, standing, cheering, turning, drinking. Two things have gone wrong
there: a painted man of the cartridge's left showing where the PC's men leave a gap, and the PC's standing frames (its skaters'
celebrations, drawn on the ice) bringing their ice with them, light and dark blue round the skates and between the men.
Both read as the cartridge's art showing through (Abdul 2026-12-04).

So this runs the game (the seed 1994 script, then the instant replay, its camera down the benches) with each of the benches'
pictures forced (PCBENCH_FRAME), in 4:3 and 16:9, in Abdul's look, and the program counts in every 4th finished picture
(NHL94_TEST_BENCH): pixels of a painted man still shown where no PC man is, and pixels of the PC's ice colours on the benches.
Any is a failure.

  python3 -I tools/benchcheck.py              every variant
  python3 -I tools/benchcheck.py --only 169   the variants whose name has it

Needs the ROM as make nhl94 does and NHL 95 PC's disc or files beside build/nhl94 (skipped, and said so, without them).
Exit status 1 when any variant fails.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = '.exe' if os.name == 'nt' else ''
NHL94 = os.path.join(ROOT, 'build', 'nhl94' + EXE)
ROM = os.path.join(ROOT, 'NHL 94 (UE) [!].gen')
GAME = os.path.join(ROOT, 'tools', 'oracle', 'scripts', 'full_game_30s.txt')

# to the opening faceoff and some play, then the pause menu's Instant Replay (it opens stopped: rendercheck's way in), its
# camera moved down the benches' side of the rink and back, so the 4:3 picture has them too
ENTER = ['2880:', '2900:START', '2906:', '2990:DOWN', '2996:', '3014:C', '3020:']
CAM = ' '.join('%d=%d,%d' % (20 + 8 * i, x, y) for i, (x, y) in enumerate(
    [(-64, y) for y in range(-208, 265, 32)] + [(-32, y) for y in range(264, -209, -32)]))
FRAMES = 3040 + 20 + 8 * 32
EVERY = 4
LOOK = ['--pc-sprites', '--white-ice', '--real-ice', '--full-logos', '--shadows', '--pc-bench-floor']
PICTURES = [('seated', 0), ('cheer-a', 97), ('cheer-b', 98), ('look-back', 101), ('head-down', 102), ('bottle', 103),
            ('drink', 104)]
VARIANTS = [('%s-%s' % (screen, name), flags, fr) for screen, flags in (('43', []), ('169', ['--widescreen']))
            for name, fr in PICTURES]


def script(path):
    with open(GAME) as f:
        lines = f.read().split('\n')
    events = [e for e in lines[1].split(',') if e and int(e.split(':')[0]) < 2880] + ENTER
    with open(path, 'w') as f:
        f.write('# benchcheck: tools/oracle/scripts/full_game_30s.txt to frame 2880, then the Instant Replay\n')
        f.write(','.join(events) + '\n')


def run(flags, fr, d, s):
    env = dict(os.environ, PCBENCH_FRAME=str(fr), NHL94_TEST_BENCH='1', NHL94_SHOTS_FROM=str(10 ** 9), NHL94_TEST_REPLAYCAM=CAM)
    r = subprocess.run([NHL94, '--rom', ROM, '--headless', '--frames', str(FRAMES), '--input', s,
                        '--shots', d, '--every', str(EVERY)] + LOOK + flags, env=env, cwd=d,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if r.returncode:
        sys.exit('nhl94 failed (%d):\n%s' % (r.returncode, r.stderr[-2000:]))
    return [(int(m.group(1)), int(m.group(2)), int(m.group(3)))
            for m in re.finditer(r'TEST bench frame (\d+): painted (\d+) ice (\d+)', r.stderr)]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--only', default='')
    o = ap.parse_args()
    if not os.path.exists(ROM):
        sys.exit('benchcheck: no ROM at %s' % ROM)
    if not any(os.path.exists(os.path.join(ROOT, 'build', n)) for n in ('NHL95.iso', 'NHL95.PC', 'nhl95.iso')):
        print('benchcheck skipped: no NHL 95 PC disc or files beside build/nhl94')
        return
    failed = []
    with tempfile.TemporaryDirectory() as d:
        s = os.path.join(d, 'game.txt')
        script(s)
        for name, flags, fr in VARIANTS:
            if o.only and o.only not in name:
                continue
            bad = run(flags, fr, d, s)
            painted, ice = sum(b[1] for b in bad), sum(b[2] for b in bad)
            print('%-14s %s: %d frames with a fault, painted men %d px, ice %d px%s' % (
                name, 'FAIL' if bad else 'ok', len(bad), painted, ice,
                ' (first at frame %d)' % bad[0][0] if bad else ''))
            if bad:
                failed.append(name)
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
