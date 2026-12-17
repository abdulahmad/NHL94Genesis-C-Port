import paths
from common import *
import json, itertools, collections
J=load_jerseys()
PARTS = {0x9C: ('upper', 1), 0x9D: ('upper', .87), 0x9E: ('upper', .7),
         0x99: ('sA', 1), 0x9A: ('sA', .85), 0x9B: ('sA', .7), 0x96: ('sB', .63), 0x97: ('sB', .8), 0x98: ('sB', 1),
         0x93: ('sC', 1), 0x94: ('sC', .87), 0x95: ('sC', .7), 0x90: ('cuff', .7), 0x91: ('cuff', .86), 0x92: ('cuff', 1),
         0x9F: ('yoke', .9), 0xA0: ('yoke', .8), 0xA1: ('yoke', .88), 0xA2: ('yoke', 1), 0xA3: ('yoke', .8),
         0xA4: ('body', .9), 0xA5: ('body', 1), 0xA6: ('body', .87), 0xA7: ('body', .7),
         0xA8: ('wA', 1), 0xA9: ('wA', .86), 0xAA: ('wA', .7), 0xAB: ('wB', 1), 0xAC: ('wB', .83), 0xAD: ('wB', .7),
         0xAE: ('wC', 1), 0xAF: ('wC', .87), 0xB0: ('wC', .7),
         0xB1: ('pants', .75), 0xB4: ('pants', 1), 0xB2: ('ps2', 1), 0xB3: ('ps1', 1),
         0xB5: ('sock', 1), 0xB6: ('sock', .86), 0xB7: ('sock', .7), 0xB8: ('kA', 1), 0xB9: ('kA', .85), 0xBA: ('kA', .7),
         0xBB: ('kB', 1), 0xBC: ('kB', .8), 0xBD: ('kB', .8), 0xBE: ('helmet', .83), 0xBF: ('helmet', 1)}
K={v:k for v,(p,k) in PARTS.items()}
ZZ=[v for v in range(0x90,0xC0) if W[v]>0]
def lum(c): return 0.299*c[0]+0.587*c[1]+0.114*c[2]
def unshade(c,k):
    c=np.asarray(c,float)
    if lum(c)<60+52*max(0,k-.7)/.3: return np.clip(c-52*max(0,k-.7)/.3,0,255)
    return np.clip(c/k,0,255)
def bases(j): return {v:unshade(j['col'][v],K[v]) for v in ZZ}
d=json.load(open(paths.here('tdef.json')))
LAY={tn:{p:[v for v in d['M'][p][0] if v in ZZ] for p in comps} for tn,comps in d['T']}
_RC={}
def _setdir(name):
    # 'current' = the league the data is made for (PCS_LEAGUE, makeData.js: any set's folder), not always sets/current
    # (2025-26 sets failed: their extra national teams are not in sets/current; laptop run 2026-12-13)
    if name == 'current' and paths.LEAGUE and os.path.isdir(paths.LEAGUE): return os.path.basename(os.path.normpath(paths.LEAGUE))
    return name
def _romcrests(name):
    name = _setdir(name)
    if name in _RC: return _RC[name]
    R=paths.rosters(); d={}
    ini=open(f'{R}/sets/{name}/rosters.ini').read().split('\n')
    season=[l for l in ini if l.startswith('name')][0].split('=')[1].split()[0]
    for l in open(f'{R}/romcrests.txt'):
        p=l.split()
        if len(p)<4 or l.startswith('#') or p[0]!=season: continue
        for f in p[3:]:
            if f.startswith('crestpx='): d[(p[1],p[2])]=f[8:].split(',')
    _RC[name]=d; return d
# ---- other seasons' jerseys (Abdul 2026-12-13: "it probably should just find it from other leagues"): PCS_ANY_SEASON=1 adds,
# per team, the jerseys the other roster sets beside this one give it, as more alternates after its own: newest set first
# (rosters.ini order), only jerseys with both a PC jersey row and a Genesis palette (colours.csv), never a copy of one the team
# already has (every PC colour within OS_CLOSE), at most OS_ALTS alternates in all. Named with the set's season: "Away 2025-26"
# (pcsjname.bin, 14 characters: "Stadium 25-26" when the long one does not fit). The native port does the same
# (native/rosters.c other_seasons, ALTS 8, its own names up to 23 characters).
OS_CLOSE = 6; OS_ALTS = 8
EXTRA = {}            # (team, 'altN') -> dict(dir=the other set's folder, side=its own jersey name there, label=the selector's name)
def _ini(d, key):
    try:
        for l in open(os.path.join(d, 'rosters.ini'), encoding='latin1'):
            k, _, v = l.partition('=')
            if k.strip().lower() == key: return v.strip()
    except OSError: pass
    return ''
def _season(d):
    m = re.search(r'\d{4}-\d{2}', _ini(d, 'name'))
    return m.group(0) if m else os.path.basename(os.path.normpath(d))[:15]
def os_label(own, season):
    """the selector's name (14 characters at most, the ROM's field): 'Away 2025-26', else 'Away 25-26', else 'Alt 25-26' for
    Alternate (Abdul 2026-12-13), else the name's words that fit + ' 25-26'"""
    own = ''.join(ch for ch in own if 32 <= ord(ch) < 127).strip()
    full = re.fullmatch(r'(\d{2})(\d{2})-(\d{2})', season)
    forms = [season] + ([season[2:]] if full else [])
    for f in forms:
        if len(own) + 1 + len(f) <= 14: return f'{own} {f}'
    if own.split()[0] == 'Alternate': own = 'Alt' + own[len('Alternate'):]
    for f in forms:
        if len(own) + 1 + len(f) <= 14: return f'{own} {f}'
    f = forms[1] if full else season[:6]
    w = ''
    for word in own.split():
        if len((w + ' ' + word).strip()) + 1 + len(f) > 14: break
        w = (w + ' ' + word).strip()
    return f'{(w or own[:13 - len(f)]).strip()} {f}'
def _close(a, b): return all(abs(x - y) <= OS_CLOSE for p, q in zip(a, b) for x, y in zip(p, q))
def other_seasons(name, own, raw):
    me = name if os.path.isdir(name) else os.path.join(paths.rosters(), 'sets', name)
    root = os.path.dirname(os.path.normpath(me))
    sib = [os.path.join(root, d) for d in sorted(os.listdir(root)) if os.path.normpath(os.path.join(root, d)) != os.path.normpath(me)
           and os.path.exists(os.path.join(root, d, 'pcjerseys.csv'))]
    def order(d):
        try: return int(_ini(d, 'order'))
        except ValueError: return 0
    sib.sort(key=lambda d: (-order(d), os.path.basename(d)))
    teams = {j['team'] for j in own}
    alts = collections.Counter(j['team'] for j in own if j['name'].split(' ')[1].startswith('alt'))
    top = {t: max([int(j['name'].split(' ')[1][3:]) for j in own if j['team'] == t and j['name'].split(' ')[1].startswith('alt')] or [0]) for t in teams}
    have = {t: list(raw.get(t, [])) for t in teams}
    out = []
    for d in sib:
        season = _season(d); pals = {}
        if os.path.exists(os.path.join(d, 'colours.csv')):
            for r in csv.DictReader(open(os.path.join(d, 'colours.csv'), encoding='latin1')): pals[(r['team'], r['palette'])] = (r.get('name') or '').strip()
        rc = _romcrests(os.path.basename(d))
        rows = [r for r in csv.DictReader(open(os.path.join(d, 'pcjerseys.csv'))) if r['team'] in teams and (r['team'], r['jersey']) in pals]
        rank = lambda r: (0, 0) if r['jersey'] == 'home' else (0, 1) if r['jersey'] == 'away' else (1, int(r['jersey'][3:]) if r['jersey'][3:].isdigit() else 99)
        for r in sorted(rows, key=lambda r: (r['team'], rank(r))):
            t = r['team']
            if alts[t] >= OS_ALTS: continue
            cs = [[int(h[i:i+2],16) for i in (0,2,4)] for h in r['colours'].split()]
            if any(_close(cs, h) for h in have[t]): continue
            have[t].append([list(c) for c in cs])
            c2 = [list(c) for c in cs]
            if rc.get((t, r['jersey'])):
                for k, h in enumerate(rc[(t, r['jersey'])]):
                    c2[0x30+16*(k//5)+k%5] = list(c2[0xA5-0x90]) if h == '-' else [int(h[i:i+2],16) for i in (0,2,4)]
            top[t] += 1; alts[t] += 1; side = f'alt{top[t]}'
            nm = pals[(t, r['jersey'])] or ('Home' if r['jersey'] == 'home' else 'Away' if r['jersey'] == 'away' else 'Alternate')
            if nm == 'Hometown Remix': nm = 'Remix'
            EXTRA[(t, side)] = dict(dir=d, side=r['jersey'], label=os_label(nm, season))
            s = 0 if r['record'] == 'home' else 1; rec = RECS[s][0]
            out.append(dict(name=f'{t} {side}', team=t, side=s, rec=rec, col=colours(rec, c2), extra=True))
    if out: print("other seasons' jerseys:", len(out), 'from', ', '.join(os.path.basename(d) for d in sib))
    return out
def load_set(name, extras=None):
    name = _setdir(name)
    if name=='93-94':
        return [dict(name=f"{PCN[t]} {'home' if s==0 else 'away'}", team=PCN[t], side=s, rec=RECS[s][t], col=colours(RECS[s][t])) for s in (0,1) for t in range(28)]
    out=[]; seen=set(); raw={}
    for r in csv.DictReader(open(f'{paths.rosters()}/sets/{name}/pcjerseys.csv')):
        cs=[[int(h[i:i+2],16) for i in (0,2,4)] for h in r['colours'].split()]
        raw.setdefault(r['team'],[]).append([list(c) for c in cs])   # (as the file has it: other_seasons compares these)
        rc=_romcrests(name).get((r['team'],r['jersey']))
        if rc:                                   # Genesis-only crests (romcrests.txt) win over pcjerseys.csv's cells 0xC0-0xF3
            for k,h in enumerate(rc):
                cs[0x30+16*(k//5)+k%5]=list(cs[0xA5-0x90]) if h=='-' else [int(h[i:i+2],16) for i in (0,2,4)]
        key=tuple(map(tuple,cs[:48]))
        if key in seen: continue
        seen.add(key); s=0 if r['record']=='home' else 1; rec=RECS[s][0]
        out.append(dict(name=f"{r['team']} {r['jersey']}", team=r['team'], side=s, rec=rec, col=colours(rec,cs)))
    if extras is None: extras = os.environ.get('PCS_ANY_SEASON', '0') == '1'
    if extras: out += other_seasons(name, out, raw)
    return out
def dEl(a,b): return float(np.sqrt(((lab(np.asarray(a,float))-lab(np.asarray(b,float)))**2).sum()))
T_=14
def part_ok(B,zs):
    zs=[v for v in zs if v in B]
    return all(dEl(B[a],B[b])<T_ for a,b in itertools.combinations(zs,2))
def fits(j,L):
    B=bases(j); return [p for p,zs in L.items() if not part_ok(B,zs)]
def lch(c):
    L,a,b=lab(np.asarray(c,float)); return L,float(np.hypot(a,b)),float(np.degrees(np.arctan2(b,a))%360)
def same_family(c1,c2):
    L1,C1,h1=lch(c1); L2,C2,h2=lch(c2); dh=min(abs(h1-h2),360-abs(h1-h2))
    if C1>14 and C2>14: return dh<32 and abs(L1-L2)<45
    if C1<=14 and C2<=14: return abs(L1-L2)<45
    lo,hi=(c1,c2) if C1<C2 else (c2,c1); Lh=L2 if C2>C1 else L1; Ll=L1 if C2>C1 else L2
    return max(C1,C2)<26 and abs(L1-L2)<30
def part_ok(B,zs,j=None):
    cs=[j['col'][v] for v in zs if W[v]>0]
    return all(same_family(a,b) for a,b in itertools.combinations(cs,2))
def fits(j,L): return [p for p,zs in L.items() if not part_ok(None,zs,j)]
_sf=same_family
def same_family(c1,c2):
    L1,C1,h1=lch(c1); L2,C2,h2=lch(c2)
    if L1<22 and L2<22: return True
    if min(L1,L2)<22 and abs(L1-L2)<22: return True
    return _sf(c1,c2)
def split(j,zs):
    groups=[]
    for v in sorted(zs,key=lambda v:-W[v]):
        g=next((g for g in groups if all(same_family(j['col'][v],j['col'][u]) for u in g)),None)
        if g is None: groups.append([v])
        else: g.append(v)
    return groups
def classify(JS):
    """each jersey: its super template: the first of Abdul's 8 that is 1:1, else a new one = the closest of his with its mixed parts split"""
    new={}
    for j in JS:
        b={tn:fits(j,L) for tn,L in LAY.items()}; ok=[tn for tn in LAY if not b[tn]]
        if ok: j['sup']=ok[0]; j['lay']=LAY[ok[0]]; continue
        tn=min(LAY,key=lambda t:(sum(W[v] for p in b[t] for v in LAY[t][p]),list(LAY).index(t)))
        L={}
        for p,zs in LAY[tn].items():
            if p in b[tn]:
                for i,g in enumerate(split(j,zs)): L[f'{p}.{i+1}']=sorted(g)
            else: L[p]=zs
        key=(tn,tuple(sorted(tuple(z) for z in L.values())))
        new.setdefault(key,[]).append(j); j['sup']=key; j['lay']=L; j['from']=tn; j['split']={p:split(j,LAY[tn][p]) for p in b[tn]}
    return new
UNIV=set(LAY['universal'])
for tn,L in LAY.items():
    spec={v for p,zs in L.items() if p not in UNIV for v in zs}
    for p in list(L):
        if p in UNIV: L[p]=[v for v in L[p] if v not in spec]
        if not L[p]: del L[p]
for tn,L in LAY.items():
    cov={v for zs in L.values() for v in zs}
    for p,zs in LAY['universal'].items():
        rest=[v for v in zs if v not in cov]
        if rest and p not in L: L[p]=rest
        elif rest: L[p+'.x']=rest
