from base import *
import collections, pickle
G=np.array([[r,g,b] for r in range(0,253,36) for g in range(0,253,36) for b in range(0,253,36)]); GL=lab(G); _g={}
def g3(c):
    k=tuple(int(x) for x in c)
    if k not in _g: _g[k]=tuple(int(x) for x in G[np.argmin(((GL-lab(np.asarray(c,float)))**2).sum(-1))])
    return _g[k]
FIXV={'K':0x0,'BL':0x8,'SL':0x85,'SM':0x86,'SD':0x87,'ST':0x88}
ITEMS=list(ZZ)+list(FIXV)
KEEP={'jersey','goalieMask','pants','helmet','socks','armUpper','forearm'}
AREAS=['socks','armUpper','forearm']
def gcols(j):
    c={v:g3(j['col'][v]) for v in ZZ}
    for k,v in FIXV.items(): c[k]=g3(j['col'][v])
    c['K']=(0,0,0); return c
def _lightneutral(q): return min(q)>=180 and max(q)-min(q)<40
def flat(c,zs,keep=None):
    zs=[v for v in zs if v in c]
    if not zs: return
    m=keep if keep is not None else max(zs,key=lambda v:W[v])
    col=c[m]
    # Abdul 2026-12-07: a white part flattened to its mid shade came out light grey (TOR's white stripes on
    # STL away). A light neutral part with pure white in it stays white.
    if _lightneutral(col) and any(c[v]==(252,252,252) for v in zs): col=(252,252,252)
    for v in zs: c[v]=col
def nearer(a,b,c): return a if dEl(c,a)<=dEl(c,b) else b
# the reduction steps, in Abdul's order (2026-12-06 10:40 PM)
def ops_for(j):
    L=j['lay']; stripes=sorted([p for p in L if p.split('.')[0] not in KEEP],key=lambda p:sum(W[v] for v in L[p]))
    ops=[('neck+stick = skin dark',lambda c:c.__setitem__('ST',c['SD'])),
         ('blade = boot black',lambda c:c.__setitem__('BL',c['K'])),
         ('skin light+mid = mid',lambda c:c.__setitem__('SL',c['SM']))]
    ops.append(('stripes flat',[ (lambda p: (lambda c:flat(c,L[p])))(p) for p in stripes]))
    ops.append(('socks/arm areas flat',[ (lambda p:(lambda c:flat(c,L[p])))(p) for p in AREAS if p in L]))
    ops.append(('body 3 -> 2',lambda c:c.__setitem__(0xA7,c[0xA6])))
    ops.append(('helmet flat',lambda c:flat(c,[0xBE,0xBF])))
    ops.append(('pants flat',lambda c:flat(c,[0xB1,0xB4],keep=0xB4)))
    ops.append(('all skin mid (last resort)',lambda c:[c.__setitem__(k,c['SM']) for k in ('SL','SD','ST')]))
    return ops
STEPS=['full','neck+stick = skin dark','blade = boot black','skin light+mid = mid','stripes flat','socks/arm areas flat','body 3 -> 2','helmet flat','pants flat','all skin mid (last resort)']
def at_level(j,n):
    """j's colours after the first n steps; a step that is a list (stripes one by one) counts as one step here"""
    c=gcols(j)
    for name,f in ops_for(j)[:n]:
        for g in (f if isinstance(f,list) else [f]): g(c)
    return c
def part_of(c):
    ids={}; return tuple(ids.setdefault(c[i],len(ids)) for i in ITEMS)
def meet(ps):
    ids={}; return tuple(ids.setdefault(t,len(ids)) for t in zip(*ps))
def cost(p): return len(set(p))+1     # + the shadow (index 0 transparent not counted: 15 to use)
BUDGET=15
def level(js):
    for n in range(len(STEPS)):
        p=meet([part_of(at_level(j,n)) for j in js])
        if cost(p)<=BUDGET: return n,cost(p)
    return None,cost(p)
