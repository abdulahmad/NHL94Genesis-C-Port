"""The face-off close-up's crest files again, without the disc (Abdul 2026-12-14: a crest pick or a hand-made cell changed,
or fo7.py's crest part did): pcsfocr.bin, pcsforink.bin and pcsfocrf.bin in PCS_OUT, from the jersey tables step 5 already
made there (meta3.pkl, pcsfojt.bin). Same environment as rom.py (PCS_ROSTERS, PCS_SET, PCS_OUT, PCS_CRESTS ...).
  python3 focrest.py"""
import os, sys, pickle, struct
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import paths
OUT = paths.OUT
for n in ('meta3.pkl', 'pcsfojt.bin'):
    if not os.path.exists(os.path.join(OUT, n)): sys.exit(f'focrest.py: no {n} in {OUT}: run step 5 (rom.py) first')
try:
    import base                                                    # (its other seasons' jerseys: EXTRA)
except (OSError, SystemExit):                                      # (no work files from the disc: this set's own jerseys only)
    import types
    if os.environ.get('PCS_ANY_SEASON') == '1': print("focrest.py: no work files (pc95.pkl): other seasons' jerseys keep their crests from step 5")
    base = types.ModuleType('base'); base.EXTRA = {}; sys.modules['base'] = base
m = pickle.load(open(os.path.join(OUT, 'meta3.pkl'), 'rb'))      # (this pipeline's own file, written by gen7.py)
g = dict(KEYS=m['KEYS'], JREC=m['JREC'], TPL=m['TPL'], OUT=OUT, np=np, struct=struct, paths=paths, _CREST_ONLY=True,
         __name__='fo7')
src = os.path.join(HERE, 'fo7.py')
exec(compile(open(src).read(), src, 'exec'), g)
