#!/usr/bin/env python3
"""Presence check: with an option on, the cartridge's own version is gone wherever the option applies, in every mode.

rendercheck.py proves a spot of the rink looks the same wherever the camera puts it; it cannot see an option that is missing
everywhere alike (the reverse angle without the PC's sprites printed 0 pixels). This runs each mode with the option on and asks
the game itself what of the cartridge's picture the option replaces still shows.

PC sprites (needs the NHL 95 PC disc beside build/nhl94): NHL94_TEST_OLDSPR makes each shot report the pixels of the
cartridge's men the PC's pictures replace (the sprite table entries pcspr hides) and how many of them still show the
cartridge's colour, the 16:9 sides too. A man the PC draws over leaves about a tenth by chance (a white pixel on white ice);
the cartridge's man left in the picture leaves nearly all (the pause menu's sides showed him: 165 of 182, Abdul 2026-12-04).
A frame whose men the hook drew are in no sprite table fails too (the reverse angle playing: none matched, all the cartridge's).

Modes: play, the pause menu (paused at several moments of play: the rink side on), the instant replay stopped, its reverse
angle stopped and playing; each in 4:3 and 16:9. Prints a table, modes down and 4:3 / 16:9 across; any FAIL exits 1.
"""
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NHL94 = os.path.join(ROOT, 'build', 'nhl94')
ROM = os.path.join(ROOT, 'NHL 94 (UE) [!].gen')
GAME = os.path.join(ROOT, 'tools', 'oracle', 'scripts', 'full_game_30s.txt')
OUT = os.path.join(ROOT, 'out', 'presencecheck')
LOOK = ['--white-ice', '--real-ice', '--full-logos', '--shadows']

ENTER = ['2880:', '2900:START', '2906:', '2990:DOWN', '2996:', '3014:C', '3020:']   # (rendercheck.py's: the Instant Replay, stopped)
REVERSE = ['3052:START', '3058:', '3066:C', '3072:']
PAUSES = list(range(2704, 2880, 16))   # (the game's play: paused at each, the pause menu then up)


def events():
    with open(GAME) as f:
        return [e for e in f.read().split('\n')[1].split(',') if e]


def modes():
    """-> [(name, input events, first shot frame, last frame)]"""
    ev = events()
    play = [e for e in ev if int(e.split(':')[0]) < 2880]
    out = [('play', play, 2600, 2880)]
    for n in PAUSES:
        out.append(('pause@%d' % n, [e for e in ev if int(e.split(':')[0]) < n] + ['%d:' % n, '%d:START' % (n + 4), '%d:' % (n + 10)],
                    n + 50, n + 60))
    out.append(('replay', play + ENTER, 3030, 3050))
    out.append(('reverse', play + ENTER + REVERSE, 3090, 3110))
    out.append(('reverse-play', play + ENTER + REVERSE + ['3080:C', '3086:'], 3090, 3400))
    return out


def run(name, ev, first, last, wide):
    d = os.path.join(OUT, '%s-%s' % (name, '169' if wide else '43'))
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    s = d + '.txt'
    with open(s, 'w') as f:
        f.write('# presencecheck: %s\n%s\n' % (name, ','.join(ev)))
    env = dict(os.environ, NHL94_TEST_OLDSPR='1', NHL94_SHOTS_FROM=str(first))
    r = subprocess.run([NHL94, '--rom', ROM, '--headless', '--frames', str(last), '--input', s, '--shots', d, '--every', '1']
                       + LOOK + ['--pc-sprites'] + (['--widescreen'] if wide else []), env=env, cwd=d,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if r.returncode:
        return name, wide, None, 'nhl94 failed (%d): %s' % (r.returncode, r.stderr[-500:])
    bad = []
    for m in re.finditer(r'TEST oldspr \S*f(\d+)\.ppm: unmatched', r.stderr):   # (no PC man found in the sprite table: all the cartridge's)
        bad.append((int(m.group(1)), -1, -1))
    for m in re.finditer(r'TEST oldspr \S*f(\d+)\.ppm: (\d+) of (\d+)', r.stderr):
        f, old, all_ = int(m.group(1)), int(m.group(2)), int(m.group(3))
        if old > 24 and old * 3 > all_:
            bad.append((f, old, all_))
    if not bad:
        shutil.rmtree(d, ignore_errors=True)
    return name, wide, bad, None


def main():
    if not os.path.exists(ROM):
        sys.exit('presencecheck: no ROM at %s' % ROM)
    if not any(os.path.exists(os.path.join(ROOT, 'build', n)) for n in ('NHL95.iso', 'NHL95.PC', 'nhl95.iso')):
        print('presencecheck: skipped, no NHL 95 PC disc or files beside build/nhl94')
        return
    os.makedirs(OUT, exist_ok=True)
    only = sys.argv[1] if len(sys.argv) > 1 else ''
    jobs = [(m, w) for m in modes() if only in m[0] for w in (0, 1)]
    with ThreadPoolExecutor(os.cpu_count() or 4) as ex:
        res = list(ex.map(lambda j: run(*j[0], j[1]), jobs))
    table, failed = {}, []
    for name, wide, bad, err in res:
        cell = 'ERROR' if err else 'ok' if not bad else 'FAIL'
        table.setdefault(name, {})[wide] = cell
        if err or bad:
            failed.append(name)
            print('%s %s: %s' % (name, '16:9' if wide else '4:3', err or ', '.join(
                'frame %d %d of %d' % b for b in bad[:6]) + (' ...' if len(bad) > 6 else '')))
    print('%-14s %-6s %-6s   (PC sprites: the cartridge\'s men gone)' % ('mode', '4:3', '16:9'))
    for m in modes():
        if m[0] in table:
            print('%-14s %-6s %-6s' % (m[0], table[m[0]].get(0, '-'), table[m[0]].get(1, '-')))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
