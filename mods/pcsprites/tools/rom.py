"""Step 4: the ROM data in PCS_OUT (NHL94Genesis output/pcs) from the work files: gen7.py, box.py and anthem7.py in one
Python (they use gen7's templates), then geom.py, lut7.py and folut6.py. Same environment as gen7.py
(PCS_SET, PCS_NBASE, PCS_TABHIGH, MAXP, PCS_CHOICES, ...): see README.md.
  python3 rom.py"""
import os, sys, subprocess, runpy
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
g = runpy.run_path(os.path.join(HERE, 'gen7.py'), run_name='__main__')
for s in ('box.py', 'benchup.py', 'anthem7.py', 'fo7.py'):
    exec(compile(open(os.path.join(HERE, s)).read(), os.path.join(HERE, s), 'exec'), g)
for s in ('geom.py', 'lut7.py', 'folut6.py'):
    r = subprocess.run([sys.executable, os.path.join(HERE, s)])
    if r.returncode: sys.exit(f'{s} failed')
print('ROM data in', os.environ.get('PCS_OUT') or __import__('paths').OUT)
