# Abdul 2026-12-07: a template must not put two shaded parts' items in one palette slot (OTT away: the forearm's dark
# shades shared slots with the pants, so a jersey with white forearms got half-dark forearms on that template).
# Split such slots by part, then merge back to the slot budget where it costs the template's own jerseys least.
import collections
SHADED={'forearm':(0x90,0x91,0x92),'armUpper':(0x9c,0x9d,0x9e),'jersey':(0xa5,0xa6,0xa7),'socks':(0xb5,0xb6,0xb7),
        'pants':(0xb1,0xb4),'helmet':(0xbe,0xbf)}
PART={v:p for p,vs in SHADED.items() for v in vs}
PART.update({'K':'boots','BL':'boots','SL':'skin','SM':'skin','SD':'skin','ST':'skin'})
LOCKED={'boots','skin'}          # the cartridge's fixed colours: never merged with anything
# Abdul 2026-12-07 10:58 PM: CGY away's template had the top yoke line (A2) in the pants' slot (its five jerseys all
# match there), so every fallback jersey drew its yoke line in pants colour (black). Yoke lines never share with pants.
YOKE=(0xa2,0xa3,0xa1,0x9f)
NEVER=[(set(YOKE),set(SHADED['pants']))]
# Abdul 10:50 PM: STL away's template kept a stripe's middle row apart from its outer rows (one member, the All-Stars,
# is black-white-black there), so fallback jerseys' stripes alternated row by row. A stripe's rows go together.
STRIPES=[(0xa8,0xa9,0xaa),(0xab,0xac,0xad),(0xae,0xaf,0xb0),(0x99,0x9a,0x9b),(0x96,0x97,0x98),(0x93,0x94,0x95),
         (0xb8,0xb9,0xba),(0xbb,0xbc,0xbd)]
def clash(g):
    return any(any(i in a for i in g) and any(i in b for i in g) for a,b in NEVER)
def purify(P,ITEMS,cols,IW,dEl,budget=None):
    """P: class per item; cols: list of the template's member jerseys' colours at its level (dict item->rgb)."""
    P=list(P); budget=budget or len(set(P))
    cls=collections.defaultdict(list)
    for it,k in zip(ITEMS,P): cls[k].append(it)
    groups=[]
    for k,its in cls.items():
        parts=collections.defaultdict(list); rest=[]
        for it in its: (parts[PART[it]] if it in PART else rest).append(it)
        if len(parts)<=1:
            if clash(its):           # yoke lines and pants: apart
                y=[i for i in its if i in YOKE]; groups.append(y); groups.append([i for i in its if i not in YOKE])
            else: groups.append(its)
            continue
        big=max(parts,key=lambda p:sum(IW[i] for i in parts[p]))
        parts[big]+=rest
        for g in parts.values():
            if clash(g):
                y=[i for i in g if i in YOKE]; groups.append(y); groups.append([i for i in g if i not in YOKE])
            else: groups.append(g)
    def cost(gs):
        t=0
        for c in cols:
            for g in gs:
                cands={c[i] for i in g}; t+=min(sum(IW[i]*dEl(q,c[i]) for i in g) for q in cands)
        return t
    def part_of_group(g):
        ps={PART[i] for i in g if i in PART}; return ps.pop() if len(ps)==1 else None
    while len(groups)>budget:
        best=None
        for a in range(len(groups)):
            for b in range(a+1,len(groups)):
                pa,pb=part_of_group(groups[a]),part_of_group(groups[b])
                if pa in LOCKED or pb in LOCKED: continue
                if pa and pb and pa!=pb: continue               # never put two shaded parts together again
                if clash(groups[a]+groups[b]): continue
                ng=[g for k,g in enumerate(groups) if k not in (a,b)]+[groups[a]+groups[b]]
                c=sum(min(sum(IW[i]*dEl(q,col[i]) for i in groups[a]+groups[b]) for q in {col[i] for i in groups[a]+groups[b]})
                      -min(sum(IW[i]*dEl(q,col[i]) for i in groups[a]) for q in {col[i] for i in groups[a]})
                      -min(sum(IW[i]*dEl(q,col[i]) for i in groups[b]) for q in {col[i] for i in groups[b]}) for col in cols)
                if best is None or c<best[0]: best=(c,a,b)
        _,a,b=best; groups=[g for k,g in enumerate(groups) if k not in (a,b)]+[groups[a]+groups[b]]
    ix={it:k for k,g in enumerate(groups) for it in g}
    for lo,mid,hi in STRIPES:           # a stripe's middle row joins its outer rows when those share a slot
        if lo in ix and hi in ix and mid in ix and ix[lo]==ix[hi]!=ix[mid]: ix[mid]=ix[lo]
    ids={}; return tuple(ids.setdefault(ix[it],len(ids)) for it in ITEMS)
