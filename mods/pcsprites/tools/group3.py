from fam import *
import os, paths
os.makedirs(paths.WORK,exist_ok=True); os.chdir(paths.WORK)
import sys
def agglo(JS,cap):
    """sub-templates: groups of jerseys that still fit 15 colours using at most `cap` steps (None: no worse than each jersey alone)"""
    P={id(j):[part_of(at_level(j,n)) for n in range(len(STEPS))] for j in JS}
    groups=[[j] for j in JS if j['lvl'] is not None]
    def glevel(g):
        own=max(j['lvl'] for j in g); lim=own if cap is None else max(cap,own)
        for n in range(lim+1):
            if cost(meet([P[id(j)][n] for j in g]))<=BUDGET: return n
        return None
    for g in groups: g_l=None
    changed=True
    while changed:
        changed=False; best=None
        for a in range(len(groups)):
            for b in range(a+1,len(groups)):
                n=glevel(groups[a]+groups[b])
                if n is None: continue
                c=cost(meet([P[id(j)][n] for j in groups[a]+groups[b]]))
                key=(n,c)
                if best is None or key<best[0]: best=(key,a,b)
        if best:
            _,a,b=best; groups[a]=groups[a]+groups[b]; del groups[b]; changed=True
    return [(g,glevel(g)) for g in groups]
if __name__=='__main__':
    R={}
    for S in ('93-94','current'):
        JS=load_set(S, extras=False); classify(JS)   # (other seasons' jerseys make no templates: they fall back to the league's)
        for j in JS: j['lvl']=level([j])[0]
        R[S]={}
        for cap in (None,4,8,9):
            gs=agglo(JS,cap); R[S][cap]=gs
            print(S,'cap',cap if cap is None else STEPS[cap],'->',len(gs),'sub-templates', '| levels',collections.Counter(STEPS[l] for g,l in gs).most_common()); sys.stdout.flush()
    pickle.dump({S:{c:[([j['name'] for j in g],l) for g,l in gs] for c,gs in R[S].items()} for S in R},open('groups4.pkl','wb'))
