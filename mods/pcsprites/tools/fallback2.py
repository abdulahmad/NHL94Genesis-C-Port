"""Base cart without SSF2: choose the base templates (within the ROM room) so that every jersey without its own template
falls back to the base template that shows it best, and the worst fallback is as good as it can be."""
from fam import *
import os, paths
os.makedirs(paths.WORK,exist_ok=True); os.chdir(paths.WORK)
import pickle, sys
BUDGET_MB=float(sys.argv[1]) if len(sys.argv)>1 else 1.6
G=pickle.load(open('groups4.pkl','rb'))
IW=collections.Counter()
for f in PF.values():
    u,c=np.unique(f,return_counts=True)
    for v,n in zip(u,c):
        it=tiles.LUTI[v]
        if it not in (None,'S'): IW[it]+=int(n)
for p in (0xA5,0xA6,0xA7,0xB4,0xB1,0xBE,0xBF): IW[p]*=2          # body, pants, helmet count double
# The yoke (Abdul 2026-12-14). A jersey's yoke is about 7% of a player, so the plain error barely sees it. In his order:
# the yoke in its own colour, then no yoke (the original jersey's look; only a little worse), then a yoke in the wrong
# colour or one that shows only its top line (that looks corrupt; the worst). The yoke is judged by its two inner lines
# (A2 the top line, A3 the yoke under it); its outer edge (A1) only breaks near-ties (he: "the outer yoke missing is not as
# big of a penalty"). The penalty (EY = E + yoke_pen) only decides which of the ROM's templates each jersey wears
# (gen7.py); the templates themselves are still chosen by E, so the other jerseys keep theirs (choosing the set by EY moved
# dozens of jerseys without a yoke onto worse templates). Checked row by row with him on the anthem skater.
YOKE_IN=(0xA2,0xA3); YOKE_OUT=(0xA1,); YOKE_RIGHT=20.0; YOKE_LOST=8.0; YOKE_WRONG=30.0; YOKE_EDGE=4.0
def yoke_shown(c,y): return y in c and 0xA6 in c and dEl(c[y],c[0xA6])>20
def yoke_state(cJ,got):
    """none / right / wrong / partial (one inner line shown, the other the body's colour)"""
    s=[yoke_shown(got,y) for y in YOKE_IN]
    if not any(s): return 'none'
    if not all(s): return 'partial'
    return 'right' if max(dEl(got[y],cJ[y]) for y in YOKE_IN)<=YOKE_RIGHT else 'wrong'
def has_yoke(cJ): return all(yoke_shown(cJ,y) for y in YOKE_IN)
def yoke_pen(cJ,got):
    st=yoke_state(cJ,got)
    if not has_yoke(cJ):                   # a jersey without one: no yoke line in a colour the jersey doesn't have there
        return YOKE_WRONG if any(yoke_shown(got,y) and dEl(got[y],cJ[y])>YOKE_RIGHT for y in YOKE_IN) else 0.0
    if st=='none': return YOKE_LOST
    if st!='right': return YOKE_WRONG
    return YOKE_EDGE if any(y in got and dEl(got[y],cJ[y])>YOKE_RIGHT for y in YOKE_OUT) else 0.0
def err(cJ,P,j=None):
    cls=collections.defaultdict(list)
    for it,k in zip(ITEMS,P): cls[k].append(it)
    tot=0; worst=0; got={}
    for k,its in cls.items():
        cands={cJ[i] for i in its}
        best=min(cands,key=lambda q:sum(IW[i]*dEl(q,cJ[i]) for i in its))
        for i in its: e=dEl(best,cJ[i]); tot+=IW[i]*e; got[i]=best
    if j is not None:                      # broken-up parts: zones that were one colour now two families
        for p,zs in j['lay'].items():
            zs=[v for v in zs if W[v]]
            if len(zs)>1 and all(same_family(cJ[a],cJ[b]) for a in zs for b in zs) and not all(same_family(got[a],got[b]) for a in zs for b in zs):
                tot+=40*sum(IW[v] for v in zs)
    return tot/sum(IW[i] for i in ITEMS),yoke_pen(cJ,got)
res={}
for S in ('93-94','current'):
    JS=load_set(S); classify(JS); by={j['name']:j for j in JS}
    T=[]
    for names,lv in G[S][4]:
        grp=[by[n] for n in names]; P=meet([part_of(at_level(j,lv)) for j in grp])
        T.append(dict(names=names,lv=lv,P=P,tiles=set(tiles.tiles_of(tiles.index_lut(P))),generic=all(by[n]['sup']=='universal' for n in names)))
    own={j['name']:at_level(j,level([j])[0]) for j in JS}
    EE=np.array([[(0.0,0.0) if j['name'] in t['names'] else err(own[j['name']],t['P'],j) for j in JS] for t in T])
    E=EE[:,:,0]; EY=E+EE[:,:,1]   # (EY: with the yoke rule, for each jersey's pick)
    chosen=[]; seen=set()
    OWN=[i for i,j in enumerate(JS) if not j.get('extra')]   # (the choice is made for the league's own jerseys; other seasons' only fall back)
    def score(ch):
        e=E[ch][:,OWN].min(0); return (np.round(e.max(),1), e.mean())
    while True:
        best=None
        for ti in range(len(T)):
            if ti in chosen or not T[ti]['generic']: continue
            size=len(seen|T[ti]['tiles'])*32/2**20
            if size>BUDGET_MB: continue
            sc=score(chosen+[ti])
            if best is None or sc<best[0]: best=(sc,ti,size)
        if not best: break
        chosen.append(best[1]); seen|=T[best[1]]['tiles']
        print(S,len(chosen),'templates %.2f MB'%best[2],'worst fallback dE %.1f mean %.2f'%best[0], T[best[1]]['names']); sys.stdout.flush()
    e=E[chosen].min(0); pick=E[chosen].argmin(0)
    worst=sorted(range(len(JS)),key=lambda i:-e[i])[:8]
    print(' worst:',[(JS[i]['name'],round(float(e[i]),1),T[chosen[pick[i]]]['names'][0]) for i in worst])
    res[S]=dict(T=[(t['names'],t['lv']) for t in T],chosen=chosen,E=E,EY=EY,names=[j['name'] for j in JS])
pickle.dump(res,open(f'fallback2_{BUDGET_MB}.pkl','wb'))
