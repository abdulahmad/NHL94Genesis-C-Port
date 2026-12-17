"""Round 4: Abdul's way (EA-NHL-Tools NHL94-Sprite-Mod): a jersey is defined flat, one colour per part; a template says which parts
share a colour; shading is added on top as the template's slots allow (body 3, pants 2, helmet 2 first, then the rest)."""
from common import *
import collections
# Abdul's part map (NHL94-Sprite-Mod README-jersey-palette.md): zone -> (part, shade) ; shade 0 light, 1 medium, 2 dark
COMP={}
def put(v0,part,shades_):
    for k,s in enumerate(shades_): COMP[v0+k]=(part,s)
put(0x90,'forearm',[2,1,0]); put(0x93,'armStripe3',[0,1,2]); put(0x96,'armStripe2',[2,1,0]); put(0x99,'armStripe1',[0,1,2])
put(0x9C,'armUpper',[0,1,2]); put(0x9F,'yokeCorner',[1]); put(0xA0,'shoulderPatch',[1]); put(0xA1,'yoke3',[1]); put(0xA2,'yoke1',[1]); put(0xA3,'yoke2',[1])
put(0xA4,'goalieMask',[1]); put(0xA5,'jersey',[0,1,2]); put(0xA8,'waist1',[0,1,2]); put(0xAB,'waist2',[0,1,2]); put(0xAE,'waist3',[0,1,2])
put(0xB1,'pants',[2]); put(0xB2,'pantsStripe2',[1]); put(0xB3,'pantsStripe1',[1]); put(0xB4,'pants',[1])
put(0xB5,'socks',[0,1,2]); put(0xB8,'socksStripe1',[0,1,2]); put(0xBB,'socksStripe2',[0,1,2]); put(0xBE,'helmet',[2,1])
PARTSL=sorted({p for p,s in COMP.values()},key=lambda p:min(v for v in COMP if COMP[v][0]==p))
JZ=[v for v in range(0x90,0xC0) if W[v]]
PW={p:sum(W[v] for v in COMP if COMP[v][0]==p) for p in PARTSL}
IMPORTANT={'jersey':4,'helmet':4,'pants':3,'socks':2}
G=np.array([[r,g,b] for r in range(0,253,36) for g in range(0,253,36) for b in range(0,253,36)]); GL=lab(G)
_g={}
def g3(c):
    k=tuple(int(x) for x in np.asarray(c).round())
    if k not in _g: _g[k]=G[np.argmin(((GL-lab(np.asarray(c,float)))**2).sum(-1))]
    return _g[k]
def dE(a,b): return float(np.sqrt(((lab(np.asarray(a,float))-lab(np.asarray(b,float)))**2).sum()))
def flatdef(j):
    """part -> flat colour (3-bit): the part's lightest zone (the colour the PC paints most), black eyes etc. elsewhere"""
    c=j['col']; out={}
    for p in PARTSL:
        zs=sorted([v for v in COMP if COMP[v][0]==p],key=lambda v:(abs(COMP[v][1]-1),-W[v]))   # the medium shade = the flat colour
        out[p]=tuple(int(x) for x in g3(c[zs[0]]))
    return out
def groups_of(fd):
    """the jersey's colours, numbered: the body's 0, the pants' next, the helmet's next, then by area"""
    order=['jersey','pants','helmet']+sorted([p for p in PARTSL if p not in('jersey','pants','helmet')],key=lambda p:-PW[p])
    cols=[]; key={}
    for p in order:
        c=fd[p]; hit=next((k for k,x in enumerate(cols) if dE(x,c)<16),None)
        if hit is None: cols.append(c); hit=len(cols)-1
        key[p]=hit
    return tuple(key[p] for p in PARTSL),cols
def shades(c,n):
    """Abdul's rule (generateJerseyPalette.js): medium = the flat colour, light +36, dark -36 on its non-zero channels (all three
    for a grey); see the edges note below (white 252/216/180, black 72/36/0). Returns [light, medium, dark];
    2 shades: [medium, dark]; flat: [medium]."""
    m=np.array(c,int); grey=(m==m[0]).all(); mask=np.ones(3,bool) if grey else m>0
    # Edges (Abdul 2026-12-12: values near 0 or 252 must not change the colour): the medium stays the flat colour, each shade
    # moves the non-zero channels 36 and stops at the edge, a channel never drops to 0 (so orange (252,72,0) is light
    # (252,108,0), dark (216,36,0); gold (252,216,0) light (252,252,0); purple (36,0,144) dark (36,0,108)). Only when a shade
    # would equal the medium (every channel at the edge: white, black, pure 252 colours) does the medium step inward as before.
    floor=np.where(mask,36 if not grey else 0,0)
    up=lambda v: np.minimum(v+36*mask,252); dn=lambda v: np.maximum(v-36*mask,floor)
    if n==3 and (up(m)==m).all(): m=np.clip(m-36*mask,0,252)
    if n>=2 and (dn(m)==m).all(): m=np.clip(m+36*mask,0,252)
    hi=tuple(int(x) for x in up(m)); lo=tuple(int(x) for x in dn(m)); md=tuple(int(x) for x in m)
    return [hi,md,lo] if n==3 else ([md,lo] if n==2 else [tuple(int(x) for x in c)])
BUDGET=9          # 16 - transparent, shadow, black, white, grey, skin light, skin dark
def allocate(tkey):
    """shades for each colour group of a template: body 3, pants 2, helmet 2, the rest flat, then more shades by area while slots last"""
    gs=sorted(set(tkey)); area={g:sum(PW[p] for p,k in zip(PARTSL,tkey) if k==g) for g in gs}
    has=lambda part:tkey[PARTSL.index(part)]
    want={g:1 for g in gs}
    want[has('jersey')]=3
    for p in ('pants','helmet'):
        if want[has(p)]<2: want[has(p)]=2
    while sum(want.values())>BUDGET:            # too many: the smallest groups lose shades first (never below 1), then body last
        cand=[g for g in gs if want[g]>1 and g!=has('jersey')] or [g for g in gs if want[g]>1]
        if not cand: break
        g=min(cand,key=lambda g:area[g]); want[g]-=1
    for g in sorted(gs,key=lambda g:-area[g]):  # spare slots: more shading for the biggest groups
        while want[g]<3 and sum(want.values())<BUDGET: want[g]+=1
    return want
def render(fd, tkey):
    """zone colours for a jersey (flat definition fd) drawn with template tkey: each group the colour of its first part (body,
    pants, helmet, then by area) in the jersey, shaded by the template's allocation"""
    want=allocate(tkey); lut={}
    order=['jersey','pants','helmet']+sorted([p for p in PARTSL if p not in('jersey','pants','helmet')],key=lambda p:-PW[p])
    gcol={}
    for p in order:
        g=tkey[PARTSL.index(p)]
        if g not in gcol: gcol[g]=fd[p]
    for v in JZ:
        p,s=COMP[v]; g=tkey[PARTSL.index(p)]; n=want[g]; sh=shades(gcol[g],n)
        lut[v]=sh[s] if n==3 else (sh[0] if n==1 else (sh[1] if s==2 else sh[0]))
    return lut
def own_render(fd): return render(fd,groups_of(fd)[0])
def err(fd,tkey,ref=None):
    a=ref or own_render(fd); b=render(fd,tkey); tot=0; ws=0
    for v in JZ:
        wv=W[v]*IMPORTANT.get(COMP[v][0],1); tot+=wv*dE(a[v],b[v]); ws+=wv
    return tot/ws
