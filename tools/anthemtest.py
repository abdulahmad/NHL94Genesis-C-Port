#!/usr/bin/env python3
"""The winner's anthem (native/voiceclips.c, the Game page's "Winner's anthem" row), from the outside: make anthemtest.

Needs the real folder mods/voice-clips (its anthems/) and the 2025-26 Opening Night roster set. Each run is headless on that set,
an exhibition of 30 second periods: Start past the menus and the two intermissions and nothing else pressed, the home team given a
goal at vblank 800 (HOLDTEST score), so the home team wins 1-0 in regulation. Then:

  a. Canada (home) v United States: Canada's anthem plays after the final horn, and ends (its whole length);
  b. United States (home) v Canada: the United States' anthem;
  c. a club game (Florida v Edmonton) and a national team v a club team (Canada v Toronto): no anthem;
  d. B pressed while it plays: it fades out at once;
  e. --winner-anthem only changes the sound: the golden lines (the game's RAM, picture and the game's own sound) are those of the
     same run without it, and without it (or with --no-winner-anthem, or with no folder) the --wav capture is byte for byte
     the same as with it off.

    tools/anthemtest.py
"""
import hashlib
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = '.exe' if os.name == 'nt' else ''
NHL94 = os.environ.get('NHL94_BIN') or os.path.join(ROOT, 'build', 'nhl94' + EXE)
ROM = os.path.join(ROOT, 'NHL 94 (UE) [!].gen')
OUT = os.path.join(ROOT, 'out', 'anthemtest')
SET = os.path.join(ROOT, 'mods', 'rosters-modern', 'sets', 'opening')
CLIPS = os.path.join(ROOT, 'mods', 'voice-clips')
# Start through the title and setup, Start+A+C for 30 second periods, Start past the matchups and the two intermissions
INPUT = '1200:START,1206:,1320:START,1326:,1800:START+A+C,1812:,2400:START,2406:,4000:START,4006:,5700:START,5706:'
FRAMES = 7800
fails = 0


def check(ok, what):
    global fails
    print('  %s %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        fails += 1


def team_index(abbr):
    rows = open(os.path.join(SET, 'teams.csv'), encoding='utf-8').read().splitlines()[1:]
    return [r.split(',')[0] for r in rows].index(abbr)


def run(tag, home, away, extra, inp=INPUT, clips=CLIPS):
    setup = os.path.join(OUT, 'setup_%s.ini' % tag)
    with open(setup, 'w') as f:
        f.write('play_mode=0\nplayers=1\nteam1=%d\nteam2=%d\nperiod_length=1\ngoalies=0\nuser_records=1\npenalties=0\nline_changes=1\n'
                % (team_index(home), team_index(away)))
    with open(os.path.join(OUT, 'in_%s.txt' % tag), 'w') as f:
        f.write(inp + '\n')
    wav, gold = os.path.join(OUT, tag + '.wav'), os.path.join(OUT, tag + '.gold')
    env = dict(os.environ, HOLDTEST='score:800', VOICE_LOG='1', SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    cmd = [NHL94, '--rom', ROM, '--headless', '--frames', str(FRAMES), '--rosters', SET, '--setup-options', setup,
           '--input', os.path.join(OUT, 'in_%s.txt' % tag), '--voice-clips', clips, '--wav', wav, '--golden', gold] + extra
    p = subprocess.run(cmd, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=1200)
    log = [l for l in p.stdout.splitlines() if 'anthem:' in l]
    return log, hashlib.sha256(open(wav, 'rb').read()).hexdigest(), hashlib.sha256(open(gold, 'rb').read()).hexdigest()


def said(log, what):
    return any(what in l for l in log)


def main():
    if not os.path.exists(os.path.join(CLIPS, 'anthems', 'anthems.csv')):
        print('anthemtest: skip, no mods/voice-clips/anthems')
        return 0
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(os.path.join(OUT, 'empty'), exist_ok=True)
    print('a. Canada wins at home')
    can, can_wav, can_gold = run('can', 'CAN', 'USA', ['--winner-anthem'])
    check(said(can, 'CAN won') and said(can, 'anthem: CAN plays') and said(can, 'anthem: CAN ends') and not said(can, 'skipped'),
          'its anthem after the horn, to its end (%s)' % '; '.join(l.split('anthem: ')[1] for l in can))
    m = [int(re.search(r'frame (\d+)', l).group(1)) for l in can if 'plays' in l or 'ends' in l]
    check(len(m) == 2 and 10.5 * 60 < m[1] - m[0] < 12.5 * 60, 'it plays its whole 11.5 s (%s frames)' % (m[1] - m[0] if len(m) == 2 else '?'))
    print('b. the United States win at home')
    usa, _, _ = run('usa', 'USA', 'CAN', ['--winner-anthem'])
    check(said(usa, 'USA won') and said(usa, 'anthem: USA plays'), "the United States' anthem")
    print('c. club teams')
    club, _, _ = run('club', 'FLA', 'EDM', ['--winner-anthem'])
    check(said(club, "the game's end") and said(club, 'none (a club team)') and not said(club, 'plays'), 'Florida v Edmonton: none')
    mixed, _, _ = run('mixed', 'CAN', 'TOR', ['--winner-anthem'])
    check(said(mixed, "the game's end") and said(mixed, 'none (a club team)') and not said(mixed, 'plays'), 'Canada v Toronto: none')
    print('d. skipped with B')
    first = [int(re.search(r'frame (\d+)', l).group(1)) for l in can if 'plays' in l]
    at = (first[0] + 120) if first else 6900
    skip, _, _ = run('skip', 'CAN', 'USA', ['--winner-anthem'], INPUT + ',%d:B,%d:' % (at, at + 6))
    e = [int(re.search(r'frame (\d+)', l).group(1)) for l in skip if 'ends' in l]
    check(said(skip, 'skipped') and e and e[0] - at < 60, 'B fades it out within a second (ends at frame %s, B at %d)' % (e[0] if e else '?', at))
    print('e. only the sound changes; off is the game as it was')
    _, off_wav, off_gold = run('off', 'CAN', 'USA', [])
    _, no_wav, no_gold = run('no', 'CAN', 'USA', ['--no-winner-anthem'])
    _, nf_wav, nf_gold = run('nofolder', 'CAN', 'USA', ['--winner-anthem'], clips=os.path.join(OUT, 'empty'))
    _, nfo_wav, _ = run('nofolder_off', 'CAN', 'USA', [], clips=os.path.join(OUT, 'empty'))
    check(can_gold == off_gold == no_gold == nf_gold, 'the golden lines with it on, off and with no folder are the same')
    check(can_wav != off_wav, 'with it on the capture has the anthem')
    check(off_wav == no_wav, '--no-winner-anthem: the capture as with it off')
    check(nf_wav == nfo_wav, 'no folder: the capture as with it off')
    print('anthemtest: %s' % ('all passed' if not fails else '%d failed' % fails))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
