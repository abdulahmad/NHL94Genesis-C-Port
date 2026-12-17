"""Round 5b: (1) a jersey's flat colours are its TEAM colours: every part's colour is one of a few families (Toronto: navy, white),
each family one flat colour; (2) the PC's stray white pixels (0x01, 0x59) take the colour round them (the shadow, the blade) instead
of being cut out; the ice's dark blue by the blade (0x1C-0x1F) is the shadow's index."""
import sub2, tiles
from sub2 import *
def families(j):
    fd,lb=sub2.flatdef_pc(j)
    cols=[]; famof={}
    order=sorted(fd,key=lambda p:-sum(W[v] for v in j['lay'][p]))
    for p in order:
        c=fd[p]; hit=next((i for i,(rep,_) in enumerate(cols) if dEl(rep,c)<28),None)
        if hit is None: cols.append((c,p)); hit=len(cols)-1
        famof[p]=hit
    return {p:g3(cols[famof[p]][0]) for p in fd},lb,famof
def flatdef_pc(j):
    lb=labels(j); fd={}
    for p,zs in j['lay'].items():
        zs=[v for v in zs if W[v]]
        med=[v for v in zs if lb[v][1]==1]
        m=max(med or zs,key=lambda v:W[v]); fd[p]=tuple(int(x) for x in j['col'][m])
    return fd,lb
sub2.flatdef_pc=flatdef_pc
def gcols(j):
    fd,lb,_=families(j); c={}
    for v in ZZ:
        p,s=lb[v]; c[v]=tuple(rule_shades(fd[p],3)[s])
    for k,v in FIXV.items(): c[k]=g3(j['col'][v])
    c['K']=(0,0,0); return c
sub.gcols=gcols; sub2.gcols=gcols
# stray whites -> the most common colour number round them
def clean(f):
    f=f.copy(); ys,xs=np.where((f==0x1)|(f==0x59))
    for y,x in zip(ys,xs):
        nb=f[max(0,y-1):y+2,max(0,x-1):x+2].ravel(); nb=[v for v in nb if v not in (0x1,0x59)]
        opq=[v for v in nb if v!=0xFF]
        f[y,x]=max(set(opq),key=opq.count) if opq else 0xFF
    return f
for k in list(PF): PF[k]=clean(PF[k])
# the boot's dark blue (0x1C-0x1F, Abdul 2026-12-06 11:19 PM: "the skate boot ... you made transparent, should have made it black"):
# part of the skate, not the shadow. Only 0x52/0x58/0x63 are the ice shadow.
import common
for v in (0x1c,0x1d,0x1e,0x1f): common.SH.discard(v)
for v in (0x1c,0x1d,0x1e,0x1f): tiles.FIXMAP[v]='BL'
for v in range(256): tiles.LUTI[v]=tiles.item_of(v)
# Abdul 11:24 PM: (1) the helmet stays white: his map calls 0xBF the helmet's dark, but on the PC it is its lit side (0xBF the
# brighter, bigger area, 0xBE the shade); same for the pants (0xB4 lit, 0xB1 shade). So those two parts take light/dark as the PC paints them.
# (2) flat stripes of one team colour are ONE colour: flattening uses the team colour's own (its most-painted shade), not each part's.
_labels=sub2.labels
def labels(j):
    lb=_labels(j)
    for v in lb:
        if v in (0xBF,0xB4): lb[v]=(lb[v][0],0)
        if v in (0xBE,0xB1): lb[v]=(lb[v][0],2)
    return lb
sub2.labels=labels
def team_flat(j):
    """part -> its team colour's flat: the most-painted PC colour among the parts of that colour, 3-bit"""
    fd,lb,fam=families(j); best={}
    for p,zs in j['lay'].items():
        for v in zs:
            f=fam[p]
            if W[v]>best.get(f,(0,None))[0]: best[f]=(W[v],v)
    return {p:g3(j['col'][best[fam[p]][1]]) for p in j['lay']}
_ops=sub.ops_for
def ops_for(j):
    tf=team_flat(j); L=j['lay']
    def fl(p):
        def f(c):
            for v in L[p]: c[v]=tf[p]
        return f
    out=[]
    for name,f in _ops(j):
        if name=='stripes flat':
            stripes=sorted([p for p in L if p.split('.')[0] not in KEEP],key=lambda p:sum(W[v] for v in L[p]))
            f=[fl(p) for p in stripes]
        elif name=='socks/arm areas flat': f=[fl(p) for p in AREAS if p in L]
        elif name=='helmet flat': f=fl('helmet') if 'helmet' in L else f
        out.append((name,f))
    return out
sub.ops_for=ops_for
# (revised) the shade of every zone: of its team colour's three (Abdul's rule), the one nearest the PC's own colour there,
# so a white helmet stays white and navy pants stay medium/dark as the PC paints them
sub2.labels=_labels
def gcols(j):
    fd,lb,_=families(j); c={}
    for v in ZZ:
        p,s=lb[v]; sh=rule_shades(fd[p],3)
        c[v]=tuple(min(sh,key=lambda q:dEl(q,j['col'][v])))
    for k,v in FIXV.items(): c[k]=g3(j['col'][v])
    c['K']=(0,0,0); return c
sub.gcols=gcols; sub2.gcols=gcols
# (final) shade slots stay STRUCTURAL (the same for every team, so templates can be shared); the helmet and pants slots are
# the PC's: helmet 0xBF light / 0xBE medium, pants 0xB4 light / 0xB1 dark (Abdul: pants keep light and dark)
def labels(j):
    lb=_labels(j)
    for v,s in ((0xBF,0),(0xBE,1),(0xB4,0),(0xB1,2)):
        if v in lb: lb[v]=(lb[v][0],s)
    return lb
sub2.labels=labels
def gcols(j):
    fd,lb,_=families(j); c={}
    for v in ZZ:
        p,s=lb[v]; c[v]=tuple(rule_shades(fd[p],3)[s])
    for k,v in FIXV.items(): c[k]=g3(j['col'][v])
    c['K']=(0,0,0); return c
sub.gcols=gcols; sub2.gcols=gcols
def team_flat(j):
    """part -> its team colour flat: of that colour's shades, the one painted most in this jersey"""
    fd,lb,fam=families(j); c=gcols(j); wt={}
    for p,zs in j['lay'].items():
        for v in zs: wt.setdefault(fam[p],collections.Counter())[c[v]]+=W[v]
    return {p:wt[fam[p]].most_common(1)[0][0] for p in j['lay']}
# pants back to medium (0xB4) / dark (0xB1): the PC's own navy pants are exactly those two, and light/dark cost Toronto 2 more colours
def labels(j):
    lb=_labels(j)
    for v,s in ((0xBF,0),(0xBE,1)):
        if v in lb: lb[v]=(lb[v][0],s)
    return lb
sub2.labels=labels
# skin to 3-bit: nearest-in-Lab flipped the PC's light and mid (mid came out brighter); round each channel (half up) instead
def snap_up(c): return tuple(int(min(252,np.floor(x/36+0.5)*36)) for x in c)
_gc=gcols
def gcols(j):
    c=_gc(j)
    for k in ('SL','SM','SD','ST'): c[k]=snap_up(j['col'][FIXV[k]])
    return c
sub.gcols=gcols; sub2.gcols=gcols
# Abdul 2026-12-07 5:33 PM: a dark or coloured helmet takes its colour's MEDIUM and DARK (the dark the blackest), a white /
# light one its light and medium. Light = the PC's lit helmet colour (0xBF) at Lab L >= 75.
_lbh=labels
def labels(j):
    lb=_lbh(j)
    if 0xBF in lb and float(lab(np.asarray(j['col'][0xBF],float))[0])<75:
        for v,s in ((0xBF,1),(0xBE,2)):
            if v in lb: lb[v]=(lb[v][0],s)
    return lb
sub2.labels=labels
# ... and a black / dark grey helmet is exactly black (shade) + the darkest grey (lit side)
_gch=gcols
def gcols(j):
    c=_gch(j)
    q=np.asarray(j['col'][0xBF],float)
    if 0xBF in c and float(lab(q)[0])<75 and q.max()-q.min()<24:
        c[0xBE]=(0,0,0); c[0xBF]=(36,36,36)
    return c
sub.gcols=gcols; sub2.gcols=gcols
# Abdul 2026-12-07 5:33/5:40 PM: colours come out "elevated" (lighter than the PC's). A family's medium was its most-painted
# part's medium snapped to 3 bits, and the light/dark +-36 around it. Now the medium is the 3-bit colour whose rule shades
# (light/medium/dark, Abdul's generateJerseyPalette rule) fit ALL the family's PC colours best (each zone at its own shade,
# weighted by how much it is painted). PCS_FIT=0 = the old way.
def fitwrap(_fam0):
    def families(j):
        fd,lb,famof=_fam0(j)
        if os.environ.get('PCS_FIT','1')!='1': return fd,lb,famof
        zs={}
        for p,vs in j['lay'].items():
            for v in vs:
                if W[v]: zs.setdefault(famof[p],[]).append((v,lb[v][1]))
        best={}
        for f,lst in zs.items():
            rep=next(fd[p] for p in fd if famof[p]==f)
            cands=set()
            for v,s in lst+[(None,1)]:
                base=np.array(g3(j['col'][v]) if v is not None else rep,int)
                for d in (-36,0,36):
                    cands.add(tuple(int(x) for x in np.clip(base+d*(base>0 if not (base==base[0]).all() else 1),0,252)))
            for v,s in lst:                  # (per-channel nearest too: Lab-nearest 3-bit runs light on saturated colours)
                cands.add(tuple(int(min(252,round(x/36)*36)) for x in j['col'][v]))
            dom=np.array(j['col'][max(lst,key=lambda vs:W[vs[0]])[0]],float)   # a channel the family barely has (red's green)
            weak=[k for k in range(3) if dom[k]<18]               # stays 0: 36 there turns +-36 shading orange / purple. The test
            # is the family's most painted colour rounding to 0 (Abdul 2026-12-12): the old one (under 30% of the strongest channel
            # over all the family's shades) dropped orange's green, so Edmonton's E22000 / D24000 / FF4400 came out red (216,0,0)
            cands={tuple(0 if k in weak else c[k] for k in range(3)) for c in cands}
            def err(m):                      # RGB distance: what the eye compares side by side with the PC's colours
                sh=rule_shades(m,3); return sum(W[v]*float(np.linalg.norm(np.subtract(sh[s],j['col'][v]))) for v,s in lst)
            best[f]=min(cands,key=err)
        return {p:best.get(famof[p],fd[p]) for p in fd},lb,famof

    return families
families=fitwrap(families)
sub2.families=families
