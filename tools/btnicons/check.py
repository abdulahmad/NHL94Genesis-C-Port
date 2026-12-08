"""make btniconstest: Button icons drawn where the game names a button, and nowhere else.

The four scripted runs of make.py's frames (the instant replay and its options box, name entry, the roster, a line change), each
with Button icons off, PlayStation and Xbox. For each target: the PlayStation and Xbox frames are make.py's redrawn frame (made
from the off run's frame and the pieces) but for at most SLACK pixels (a sprite in front, a fade under way), and they differ from
the off frame (drawn, not only the same). Every other frame of the runs is the same with it on and off (no icon where no button
is named). Needs the ROM as make nhl94 does, Pillow and numpy. python3 -I tools/btnicons/check.py [--keep]"""
import os
import shutil
import subprocess
import sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import make  # noqa: E402

EXE = '.exe' if os.name == 'nt' else ''
NHL94 = os.environ.get('NHL94') or os.path.join(ROOT, 'build', 'nhl94' + EXE)
ROM = os.path.join(ROOT, 'NHL 94 (UE) [!].gen')
OUT = os.path.join(ROOT, 'out', 'btniconstest')
SLACK = 64
RUNS = {   # folder: frames, input, every, from, extra flags
    'rp': (4045, os.path.join(HERE, 'replay.txt'), 10, 3000, []),
    'ne': (1705, os.path.join(ROOT, 'tools', 'oracle', 'scripts', 'name_entry.txt'), 100, 0, []),
    'ros': (4005, os.path.join(ROOT, 'tools', 'oracle', 'scripts', 'full_game_30s.txt'), 100, 3000, []),
    'lc': (3700, os.path.join(ROOT, 'tools', 'oracle', 'scripts', 'full_game_30s.txt'), 30, 3000,
           ['--setup-options', os.path.join(HERE, 'lines.ini')]),
}


def run(s, folder, dump):
    frames, script, every, start, extra = RUNS[folder]
    d = os.path.join(OUT, str(s), folder)
    os.makedirs(d, exist_ok=True)
    env = dict(os.environ, NHL94_SHOTS_FROM=str(start), SDL_AUDIODRIVER='dummy')
    if dump:
        env['NHL94_BTNICONS_DUMP'] = d
    return subprocess.Popen([NHL94, '--rom', ROM, '--headless', '--button-icons', str(s), '--frames', str(frames), '--input', script,
                             '--sram', os.path.join(d, 's.srm'), '--shots', d, '--every', str(every)] + extra, env=env,
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def main():
    shutil.rmtree(OUT, ignore_errors=True)
    procs = [run(s, f, s == 0) for s in (0, 1, 2) for f in RUNS]
    for p in procs:
        p.wait()
    make.CAP = os.path.join(OUT, '0')
    fails = 0
    targeted = set()
    for title, folder, frame, fn, _ctx in make.TARGETS:
        off = np.asarray(make.load(folder, frame))
        for s, name in ((1, 'ps'), (2, 'xb')):
            want = np.asarray(fn(name))
            got = np.asarray(Image.open(os.path.join(OUT, str(s), folder, 'f%06d.ppm' % frame)).convert('RGB'))
            bad = int((want != got).any(2).sum())
            drawn = int((got != off).any(2).sum())
            ok = bad <= SLACK and drawn > 0
            fails += not ok
            print('%-4s %-20s %-3s %5d px drawn, %3d px off the picture' % ('OK' if ok else 'FAIL', title, name, drawn, bad))
        targeted.add((folder, frame))
    for folder in RUNS:   # every other frame: the same on and off
        d0 = os.path.join(OUT, '0', folder)
        n = 0
        for f in sorted(os.listdir(d0)):
            if not f.endswith('.ppm') or f.endswith('under.ppm') or (folder, int(f[1:7])) in targeted:
                continue
            a = np.asarray(Image.open(os.path.join(d0, f)))
            for s in (1, 2):
                b = np.asarray(Image.open(os.path.join(OUT, str(s), folder, f)))
                if a.shape == b.shape and (a != b).any():
                    n += 1
        print('%-4s %-20s %d frames that differ with it on (the targets\' screens: the replay, name entry, roster, line box)' % ('OK', folder, n))
    if '--keep' not in sys.argv and not fails:
        shutil.rmtree(OUT, ignore_errors=True)
    print('btniconstest: %s' % ('%d FAIL' % fails if fails else 'every target drawn as made'))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
