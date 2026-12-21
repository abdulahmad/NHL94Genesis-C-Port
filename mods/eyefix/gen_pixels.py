#!/usr/bin/env python3
"""mods/eyefix/host/eyefix_pixels.inc from the ROM's list (NHL94Genesis mods/eyefix/pixels.txt: tile tx ty from to).

  python3 -I mods/eyefix/gen_pixels.py ../NHL94Genesis/mods/eyefix/pixels.txt
"""
import os
import sys

src = sys.argv[1] if len(sys.argv) > 1 else os.path.join('..', 'NHL94Genesis', 'mods', 'eyefix', 'pixels.txt')
rows = [l.split() for l in open(src) if l.strip() and not l.startswith('#')]
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'host', 'eyefix_pixels.inc')
with open(out, 'w', newline='\n') as f:
    f.write('/* mods/eyefix/host/eyefix_pixels.inc: made by mods/eyefix/gen_pixels.py from the ROM\'s mods/eyefix/pixels.txt.\n')
    f.write(' * { tile, tx, ty, from, to }: %d tile pixels. */\n' % len(rows))
    for r in rows:
        f.write('{ %s, %s, %s, %s, %s },\n' % tuple(r))
print('%s: %d pixels' % (out, len(rows)))
