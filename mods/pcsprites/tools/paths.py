"""Where the pcsprites data scripts read and write. Every path comes from the environment; the defaults assume this
repository with the other repos beside it.

  PCS_ROSTERS   REQUIRED: a roster-sets folder: sets/<set>/ with pcjerseys.csv (the PC jersey colours per jersey),
                colours.csv (each jersey's Genesis palette), teams.csv and rosters.ini, plus romcrests.txt (Genesis-only
                crest cells). The PC jerseys of every set are read; PCS_SET=current uses sets/current.
  PCS_PALFIX    optional: a C file with fixes to NHL 95 PC's HOMEPALS/AWAYPALS records, lines '{ side, team, offset,
                0xVV }' (without it the disc's records are used as they are)
  PCS_WORK      working files (PC frames, groups, fallbacks, layouts, league palettes): output/pcs-work. Made from your
                own NHL 95 PC disc: never commit them (output/ is ignored)
  NHL94G_DIR    this repository (its Extracted/NHL94/Graphics, made by a build from your cartridge)
  NHL94_CPORT   the NHL 94 Genesis C port: mods/pc-sprite-gaps/XGAP.PPV and XBOX.PPV
  EA_NHL_TOOLS  the EA-NHL-Tools repo: NHL-exclusive-sprites-PC-colors/ppv_banks/X93G.PPV, X94G.PPV
  PCS_OUT       where the ROM data goes: output/pcs
  PCS_LEAGUE    the league folder the data is made for (PCS_SET=current): $PCS_ROSTERS/sets/current
"""
import os
HERE = os.path.dirname(os.path.abspath(__file__))
def _env(k, d): v = os.environ.get(k) or d; return os.path.abspath(v) if v else None
def _rom_root():
    for d in (os.path.join(HERE, '..', '..', '..', 'NHL94Genesis'),
              os.path.join(HERE, '..', '..', '..', 'nhl94genesis'),
              os.path.join(HERE, '..', '..', '..')):
        if os.path.isdir(os.path.join(os.path.abspath(d), 'Extracted', 'NHL94', 'Graphics')):
            return os.path.abspath(d)
        if os.path.isdir(os.path.join(os.path.abspath(d), 'output')):
            return os.path.abspath(d)
    return os.path.abspath(os.path.join(HERE, '..', '..', '..'))
NHL94G = _env('NHL94G_DIR', _rom_root())
ROSTERS = _env('PCS_ROSTERS', None)
PALFIX = _env('PCS_PALFIX', None)
WORK = _env('PCS_WORK', os.path.join(NHL94G, 'output', 'pcs-work'))
CPORT = _env('NHL94_CPORT', os.path.abspath(os.path.join(HERE, '..', '..', '..')))
TOOLS = _env('EA_NHL_TOOLS', os.path.join(NHL94G, '..', 'EA-NHL-Tools'))
OUT = _env('PCS_OUT', os.path.join(NHL94G, 'output', 'pcs'))
LEAGUE = _env('PCS_LEAGUE', os.path.join(ROSTERS, 'sets', 'current') if ROSTERS else None)
G94 = _env('G94', os.path.join(NHL94G, 'Extracted', 'NHL94', 'Graphics'))
PPV = os.path.join(TOOLS, 'NHL-exclusive-sprites-PC-colors', 'ppv_banks')
GAPS = os.path.join(CPORT, 'mods', 'pc-sprite-gaps')
def rosters():
    if not ROSTERS: raise SystemExit('set PCS_ROSTERS to a roster-sets folder (sets/<set>/pcjerseys.csv ...): see docs/PIPELINE.md')
    return ROSTERS
def work(name): os.makedirs(WORK, exist_ok=True); return os.path.join(WORK, name)
def here(name): return os.path.join(HERE, name)
