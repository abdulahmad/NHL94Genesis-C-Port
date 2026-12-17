import os
"""Experiment 2 data: frames from PC pictures + PC-style gap pictures (XGAP, X94G, X93G fights/bleeding) + PC shot
blocks; 7 base templates linear (PcsPool) + SSF2 templates one per 512 KB bank."""
import sys, os, struct, pickle, collections, json
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); import paths
from gen import *
import ppv
OUT=paths.OUT; os.makedirs(OUT,exist_ok=True)
NEXTRA=int(os.environ.get('PCS_EXTRA','12'))
PB=paths.PPV+'/'
X93=ppv.load(PB+'X93G.PPV'); X94=ppv.load(PB+'X94G.PPV'); XG=ppv.load(paths.GAPS+'/XGAP.PPV')
REUSE={757:(773,0),789:(773,0),745:(777,0),753:(785,0),788:(756,0),786:(754,1),787:(755,1),816:(802,1)}
NONPLAYER=set(range(384,407))|set(range(563,577))
NFX=913                       # frames 1..912: 845-856 NHLPA 93 bleeding (fight mod), 857-912 NHL 95 PC shot blocks
def mirror(p):
    px,xo,yo=p; return (px[:,::-1].copy(), px.shape[1]-1-xo, yo)
# NHLPA 93's blood (its fights and bleeding, X93G): PC 76 and 78, which the teams' templates have no red for (they went to
# the stick's colour: Abdul 2026-12-14). They are the reds of palette line 1 (slots 13 and 12, as in NHLPA 93 and the
# cartridge's own line 1), so the blood is pieces of its own in line 1, laid out with the rest in the player's 20 chars
BLOOD={0x4C:13,0x4E:12}
MAXPB=6                       # most pieces with the blood's (VRoffs: 8 bytes)
def x93key(k): return 'x93b' if np.isin(X93[k][0],list(BLOOD)).any() else 'x93'
# The ice spray and the Stanley Cup (Abdul 2026-12-15: the spray was in the jersey's colours). The cartridge draws them as
# pieces of their own in palette line 0, the rink's (frameSprData: the scrape stops 145-160, the goalie's glove saves
# 535-538, the Cup 217-224); NHL 95 PC paints them in its fixed greys (spray 20-22, Cup 16-22), never a team colour. So
# those pixels leave the template's pieces and become line 0 pieces in the cartridge's own spray / Cup colours (white,
# ice blue, light grey; the Cup's greys), laid out with the rest in the player's 20 chars like the blood. The goalie's
# ready frames (539-562) get the same where the PC picture has a spray; a frame that doesn't fit keeps one layer.
ICE={0x16:1,0x15:2,0x14:3}    # PC 231 / 195 / 162 grey -> line 0 white, ice blue (216,252,252), light grey (216)
CUP={0x10:14,0x11:7,0x12:6,0x13:6,0x14:5,0x15:3,0x16:1}
RINKL={'ice':ICE,'cup':CUP}
def rinkkey(fr,px):
    if 217<=fr<=224 and np.isin(px,list(CUP)).any(): return 'cup'
    if (145<=fr<=160 or 535<=fr<=562) and np.isin(px,list(ICE)).sum()>=6: return 'ice'
    return None
def layer_of(key):
    """the frame's own-palette layer: (PC value -> slot, palette line bits) or None"""
    if key[0]=='x93b': return BLOOD,0x2000
    if key[0]=='pcr': return RINKL[key[2]],0x0000
    return None
def source(fr):
    """-> ('pic', key, (px,xo,yo)) or ('stock',)"""
    if fr in NONPLAYER: return ('stock',)
    if 845<=fr<=856: return ('pic',(x93key(633+fr-845),633+fr-845),X93[633+fr-845])
    if 857<=fr<=912: k=1072+fr-857; return ('pic',('pc',k),(PF[k],)+XY[k])
    if 353<=fr<=376 and fr in X93: return ('pic',(x93key(fr),fr),X93[fr])
    if fr in REUSE:
        s,m=REUSE[fr]
        if s in XG: return ('pic',('xg',s,m),mirror(XG[s]) if m else XG[s])
    if fr in XG: return ('pic',('xg',fr,0),XG[fr])
    if fr in X94: return ('pic',('x94',fr),X94[fr])   # X94G before pc_frame (94G 290 -> PC 926, not PC 289)
    p=pc_frame(fr)
    if p>=0 and p in PF:
        rk=None if os.environ.get('PCS_RINKLAYER','1')=='0' else rinkkey(fr,PF[p])
        return ('pic',('pcr',p,rk) if rk else ('pc',p),(PF[p],)+XY[p])
    return ('stock',)
def layout_blood(px,xo,yo,noshadow=False,layer=BLOOD):
    """a layout for the picture with its blood (or its rink-coloured layer) in pieces of its own: (.., Rc, noshadow, Rb),
    all within 20 chars"""
    b=np.isin(px,list(layer)); m=(px!=0xFF)&~b
    if noshadow:
        for v in SH: m&=(px!=v)
    h,w=m.shape; best=None
    for sy in range(8):
        for sx in range(8):
            H=(h+sy+7)//8; W=(w+sx+7)//8
            g=np.zeros((H*8,W*8),bool); g[sy:sy+h,sx:sx+w]=m
            gb=np.zeros((H*8,W*8),bool); gb[sy:sy+h,sx:sx+w]=b
            tm=g.reshape(H,8,W,8).any(axis=(1,3)); tb=gb.reshape(H,8,W,8).any(axis=(1,3))
            for lam in (0.25,0.5,1.0,2.0,4.0):
                Rc=cover(tm,lam)
                for lb in (0.25,0.5,1.0,2.0,4.0):
                    Rb=cover(tb,lb)
                    nt=sum(r[2]*r[3] for r in Rc+Rb)
                    if nt<=20 and len(Rc)+len(Rb)<=MAXPB:
                        k=(nt,len(Rc)+len(Rb))
                        if best is None or k<best[0]: best=(k,(sx,sy,Rc,Rb))
    if best is None: return None
    sx,sy,Rc,Rb=best[1]
    return (-xo-sx,-yo-sy,sx,sy,Rc,noshadow,Rb)
def layout_px(px,xo,yo,noshadow=False):
    m=(px!=0xFF)
    if noshadow:
        for v in SH: m&=(px!=v)
    h,w=m.shape; best=None
    for sy in range(8):
        for sx in range(8):
            H=(h+sy+7)//8; W=(w+sx+7)//8
            g=np.zeros((H*8,W*8),bool); g[sy:sy+h,sx:sx+w]=m
            tm=g.reshape(H,8,W,8).any(axis=(1,3))
            for lam in (0.25,0.5,1.0,2.0,4.0):
                Rc=cover(tm,lam); nt=sum(r[2]*r[3] for r in Rc)
                if nt<=20 and len(Rc)<=MAXP:
                    k=(nt,len(Rc))
                    if best is None or k<best[0]: best=(k,(sx,sy,Rc))
    if best is None: return None
    sx,sy,Rc=best[1]
    return (-xo-sx,-yo-sy,sx,sy,Rc,noshadow)
LC=os.environ.get("LC",paths.work("layout3_%s.pkl"%MAXP))
LAY=pickle.load(open(LC,'rb')) if os.path.exists(LC) else {}
SRC={}
for fr in range(1,NFX):
    s=source(fr); SRC[fr]=s
    if s[0]=='pic' and s[1] not in LAY:
        px,xo,yo=s[2]; ly=layer_of(s[1])
        lay=(lambda *a: layout_blood(*a,layer=ly[0])) if ly else layout_px
        LAY[s[1]]=lay(px,xo,yo) or lay(px,xo,yo,True)
    if s[0]=='pic' and s[1][0]=='pcr' and LAY[s[1]] is None:   # no room for the layer: the picture as one layer
        print('frame',fr,'rink layer does not fit: one layer'); s=SRC[fr]=('pic',('pc',s[1][1]),s[2])
        if s[1] not in LAY: LAY[s[1]]=layout_px(*s[2]) or layout_px(*s[2],True)
pickle.dump(LAY,open(LC,'wb'))
cnt=collections.Counter(s[1][0] if s[0]=='pic' else 'stock' for s in SRC.values())
nofit=[fr for fr,s in SRC.items() if s[0]=='pic' and LAY[s[1]] is None]
print('sources',dict(cnt),'no fit',nofit)
# ---- templates
os.makedirs(paths.WORK,exist_ok=True); os.chdir(paths.WORK); SET=os.environ.get('PCS_SET','93-94')
G=pickle.load(open('groups4.pkl','rb'))
R=pickle.load(open('fallback2_1.6.pkl','rb'))[SET]
JS=load_set(SET); classify(JS); by={j['name']:j for j in JS}
exec(open(paths.here('gen2.py')).read().split("TEAMS=")[0].split("by={j['name']:j for j in JS}")[1])   # IW, assign
exec(open(paths.here('setcfg.py')).read())   # SET, TEAMS, stockpal
_stockpal=stockpal
COLS=[R['names'].index(f'{t} {sd}') for t in TEAMS for sd in ('home','away')]
E=R['E']; EY=R.get('EY',E); NBASE=int(os.environ.get('PCS_NBASE','7')); base=list(R['chosen'])[:NBASE]
CHO=json.load(open(os.environ['PCS_CHOICES']))['choices'] if os.environ.get('PCS_CHOICES') else {}
_CJ=json.load(open(os.environ['PCS_CHOICES'])) if os.environ.get('PCS_CHOICES') else {}
# the league's own picks (Studio's Cartridge jerseys tab, PCS_ROSTERS/pcsprites.csv: team,jersey,base_template,ssf2_template):
# a jersey's fallback on a plain cartridge (base_template) and with the SSF2 banks (ssf2_template: any of the base AND the
# SSF2 templates, Abdul 2026-12-09); they win over PCS_CHOICES. A pick that is not one of the ROM's templates is ignored.
CHO2={}
_psv=os.path.join(os.environ.get('PCS_ROSTERS',''),'pcsprites.csv')
if os.environ.get('PCS_ROSTERS') and os.path.exists(_psv):
    import csv as _csv
    for _r in _csv.DictReader(open(_psv,encoding='latin1')):
        _n=(_r.get('team') or '').strip()+' '+(_r.get('jersey') or '').strip()
        if (_r.get('base_template') or '').strip(): CHO[_n]=_r['base_template'].strip()
        if (_r.get('ssf2_template') or '').strip(): CHO2[_n]=_r['ssf2_template'].strip()
    print('pcsprites.csv picks:',len(CHO),'base,',len(CHO2),'ssf2')
def _pick(names,want):
    w=want.lower(); return next((k for k,n in enumerate(names) if n.lower()==w),None)
if _CJ.get('base'): base=[[n[0] for n,_ in R['T']].index(b) for b in _CJ['base']]   # Abdul's 2-base picker (current set)
extra=[]
while len(extra)<NEXTRA:
    best=None
    for t in range(len(R['T'])):
        if t in base or t in extra: continue
        e=E[base+extra+[t]][:,COLS].min(0); k=(round(float(e.max()),1),float(e.mean()))
        if best is None or k<best[0]: best=(k,t)
    if best is None: break
    extra.append(best[1]); print('ssf2 +',R['T'][best[1]][0],'worst %.1f mean %.2f'%best[0])
def hungarian(C):
    n=len(C); INF=float('inf'); u=[0]*(n+1); v=[0]*(n+1); p=[0]*(n+1); way=[0]*(n+1)
    for i in range(1,n+1):
        p[0]=i; j0=0; minv=[INF]*(n+1); used=[False]*(n+1)
        while True:
            used[j0]=True; i0=p[j0]; d=INF; j1=0
            for j in range(1,n+1):
                if not used[j]:
                    cur=C[i0-1][j-1]-u[i0]-v[j]
                    if cur<minv[j]: minv[j]=cur; way[j]=j0
                    if minv[j]<d: d=minv[j]; j1=j
            for j in range(n+1):
                if used[j]: u[p[j]]+=d; v[j]-=d
                else: minv[j]-=d
            j0=j1
            if p[j0]==0: break
        while True:
            j1=way[j0]; p[j0]=p[j1]; j0=j1
            if j0==0: break
    r=[0]*n
    for j in range(1,n+1): r[p[j]-1]=j-1
    return r
# Abdul 2026-12-07 8:58 AM: same colours, but each template's colours sit in the cartridge's slots (stick in 14, body
# 11-13, pants 3-5, trim 8-10) so stock-ordered art (face-off close-up, benches, box doors) needs no recolour table.
ROLE={0xA5:12,0xA6:11,0xA7:13,0xB1:3,0xB4:4,0xBE:5,0xBF:5}
def role_share(it_list,k):
    tot=sum(W[v] for v in it_list if isinstance(v,int)) or 1
    if k in (3,4,5,11,12,13): return sum(W[v] for v in it_list if isinstance(v,int) and ROLE.get(v)==k)/tot
    if k in (8,9,10): return sum(W[v] for v in it_list if isinstance(v,int) and v not in ROLE)/tot
    return 0.0
SLOTCOST={1:30,6:60,7:60,14:100}
def perm_of(P,names=None,lv=None,teamsides=None):
    cls=dict(zip(ITEMS,P)); order=[]
    for it in tiles.PRI:
        if cls[it] not in order: order.append(cls[it])
    perm=[0]*16; perm[1]=15; used={15}
    for it,slot in (('K',2),('BL',1),('SM',6),('SD',7)):
        o=2+order.index(cls[it])
        if perm[o]==0 and slot not in used: perm[o]=slot; used.add(slot)
    free=[s for s in (3,4,5,8,9,10,11,12,13,14,1,6,7) if s not in used]
    todo=[o for o in range(2,2+len(order)) if perm[o]==0]
    if os.environ.get('PCS_ALIGN','1')!='1' or names is None:
        for o in todo: perm[o]=free.pop(0)
        return perm,order,cls
    members=[o_ for o_ in range(len(order))]
    its={c:[it for it in ITEMS if cls[it]==c] for c in order}
    cols=[]
    for n in names:
        j=by[n]; a=assign(at_level(j,lv),P); cols.append((n,{c:a[its[c][0]] for c in order}))
    def stockof(n):
        t,sd=n.split(' '); return stockpal(t,sd)
    N=max(len(todo),len(free)); C=[[1e3]*N for _ in range(N)]
    for i,o in enumerate(todo):
        c=order[o-2]
        for jx,k in enumerate(free):
            dc=sum(dEl(g2rgb(stockof(n)[k]),tuple(int(x) for x in cc[c])) for n,cc in cols)/len(cols)
            C[i][jx]=float(os.environ.get('PCS_RW','80'))*(1-role_share(its[c],k))+dc+SLOTCOST.get(k,0)
    for i in range(len(todo),N):
        for jx,k in enumerate(free): C[i][jx]=0
    asg=hungarian(C)
    for i,o in enumerate(todo): perm[o]=free[asg[i]]
    return perm,order,cls
stockpal=_stockpal
def g2rgb(v): return ((v&15)//2*36,(v>>4&15)//2*36,(v>>8&15)//2*36)
# Abdul 2026-12-07 10:15 AM (option A): a template whose helmet mid shade shares a class with pants/stripes (not the
# body mid) while the light shade is elsewhere gives other teams two-colour helmets: split it out if a slot is free
def helmfix(P):
    P=list(P); iBF=ITEMS.index(0xBF); iBE=ITEMS.index(0xBE); iA6=ITEMS.index(0xA6)
    if P[iBE]!=P[iBF] and P[iBE]!=P[iA6] and len(set(P))<14 and sum(1 for q in P if q==P[iBE])>1: P[iBE]=max(P)+1
    return P
exec(open(paths.here('purify.py')).read())
TPL=[]
for t in base+extra:
    names,lv=R['T'][t]
    _keep=[names[0]]                         # Abdul 12-07 6 PM shades fitted per jersey: a stale group may no longer share 15 colours;
    for n in names[1:]:                      # members that no longer fit leave (they take their best other template)
        if len(set(meet([part_of(at_level(by[m],lv)) for m in _keep+[n]])))<=14: _keep.append(n)
    if len(_keep)<len(names): print('template',names[0],'drops',[n for n in names if n not in _keep])
    names=_keep; R['T'][t]=(names,lv)
    P=helmfix(purify(meet([part_of(at_level(by[n],lv)) for n in names]),ITEMS,[at_level(by[n],lv) for n in names],IW,dEl))   # Abdul 12-07: no slot shared by two shaded parts
    perm,order,cls=perm_of(P,names,lv)
    lut=np.array([perm[v] for v in tiles.index_lut(P)],np.uint8)
    print('template',names[0],'perm',perm[2:2+len(order)],'14 team' if 14 in perm[2:2+len(order)] else '14 stick'); TPL.append(dict(t=t,names=names,lv=lv,P=P,perm=perm,order=order,cls=cls,lut=lut))
# Each jersey's pick is checked on the template AS BUILT (Abdul 2026-12-14, Edmonton's away socks). fallback2's E/EY are
# measured on the templates' classes before purify/helmfix above, which can put parts into one slot (TBL away: the yoke,
# the bottom waist line and the socks share a slot). The yoke rule then moved EDM away onto TBL away for its blue yoke,
# and the shared slot painted its white socks blue on the ice. So a pick whose built template paints one of the big
# parts (body, pants, socks, helmet) in another colour family is dropped for the best EY template that shows them all
# right; every other pick stays as it was (Abdul checked them row by row on the anthem skater).
_fb={**globals()}
exec(open(paths.here('fallback2.py')).read().split("IW=collections.Counter()",1)[1].split("def err(",1)[0].join(["IW=collections.Counter()",""]), _fb)
BIG=(0xA5,0xB4,0xB5,0xBF); BIG_OFF=float(os.environ.get('PCS_BIG_OFF','25'))
_own={}; _bad={}
def big_wrong(k,i):
    """the big parts jersey R['names'][i] shows in a wrong colour on TPL[k] with the template's final classes"""
    if (k,i) not in _bad:
        n=R['names'][i]; T=TPL[k]
        if n in T['names']: _bad[(k,i)]=[]
        else:
            if n not in _own: _own[n]=at_level(by[n],level([by[n]])[0])
            cJ=_own[n]; IWf=_fb['IW']; cls=collections.defaultdict(list)
            for it,q in zip(ITEMS,T['P']): cls[q].append(it)
            got={}
            for q,its in cls.items():
                best=min({cJ[x] for x in its},key=lambda c:sum(IWf[x]*dEl(c,cJ[x]) for x in its))
                for x in its: got[x]=best
            _bad[(k,i)]=[v for v in BIG if v in cJ and v in got and dEl(got[v],cJ[v])>BIG_OFF]
    return _bad[(k,i)]
def pick_ok(ks,i,k0):
    """k0 unless it paints a big part wrong and another of ks doesn't: then the lowest EY of those"""
    if not big_wrong(k0,i): return k0
    ok=[k for k in ks if not big_wrong(k,i)]
    if not ok: return k0
    return min(ok,key=lambda k:EY[(base+extra)[k],i])
def gpal(c): return (int(round(c[2]/36))*2<<8)|(int(round(c[1]/36))*2<<4)|(int(round(c[0]/36))*2)
stockpal=_stockpal
def g2rgb(v): return ((v&15)//2*36,(v>>4&15)//2*36,(v>>8&15)//2*36)
CV=[v for v in range(0xC0,0xF5) if (v&15)<5]
def jersey_pal(j,T,team,side,crest=None):
    # a jersey on another jersey's template takes that template's level too (flat stripes = its team colours' flats)
    cc=at_level(j,T['lv']) if (j['name'] in T['names'] or os.environ.get('PCS_GREYS','1')=='1') else at_level(j,level([j])[0])
    a=assign(cc,T['P']); pal=list(stockpal(team,side))
    used={0,15}
    for it in ITEMS: pal[T['perm'][2+T['order'].index(T['cls'][it])]]=gpal(a[it]); used.add(T['perm'][2+T['order'].index(T['cls'][it])])
    # spare slots: the crest colours shown worst (cells x distance to the nearest entry)
    want=collections.Counter(gpal(j['col'][v]) for v in CV)
    if 14 not in used and os.environ.get('PCS_ALIGN','1')=='1': used.add(14)   # keeps the cartridge's stick/wood brown
    spare=[q for q in range(1,15) if q not in used]
    for q in spare:
        have=[pal[u] for u in range(1,15) if u in used]
        gain={c:n*min(dEl(g2rgb(c),g2rgb(h)) for h in have) for c,n in want.items()}
        c=max(gain,key=gain.get)
        if gain[c]<=0: break
        pal[q]=c; used.add(q)
    clut=[0]+[min(sorted(used-{0,15}),key=lambda q:dEl(g2rgb(gpal(j['col'][v])),g2rgb(pal[q]))) for v in CV]
    return pal,clut+[0]*(32-len(clut))
# Abdul 2026-12-07 8:13 AM (LA away stripes should be white-grey-white): two greys of different lightness are two team
# colours (white and silver), not one shaded family. Only the palettes use this; the templates' part classes stay as grouped.
import fam as _F, sub2 as _S2
_lab=lambda c: lab(np.asarray(c,float))
def _same(a,c):
    if dEl(a,c)>=28: return False
    if max(a)-min(a)<24 and max(c)-min(c)<24 and abs(float(_lab(a)[0])-float(_lab(c)[0]))>=15: return False
    return True
def _families(j):
    fd,lb=_S2.flatdef_pc(j); cols=[]; famof={}
    for p in sorted(fd,key=lambda p:-sum(W[v] for v in j['lay'][p])):
        c=fd[p]; hit=next((i for i,(rep,_) in enumerate(cols) if _same(rep,c)),None)
        if hit is None: cols.append((c,p)); hit=len(cols)-1
        famof[p]=hit
    return {p:g3(cols[famof[p]][0]) for p in fd},lb,famof
_tf=_F.team_flat
def _team_flat(j):
    t=_tf(j); fd,lb,fam=_F.families(j)
    for p in t:      # a grey/white team colour stays the shade the PC paints it (white stays white)
        if p in fd and max(fd[p])-min(fd[p])<24: t[p]=fd[p]
    return t
if os.environ.get('PCS_GREYS','1')=='1': _F.families=_F.fitwrap(_families); _F.team_flat=_team_flat

# Abdul 9:15 AM: pants/helmet looked corrupt where a cartridge slot holds no pants/body colour in the template (a spare
# with a crest colour, or a trim class). Per template: stock slot -> the template slot of the same role (pcsfold.bin).
BODYV={0xA5,0xA6,0xA7}; PANTV={0xB1,0xB4,0xBE,0xBF}
def fold_of(T):
    cls,perm,order=T['cls'],T['perm'],T['order']
    sl=lambda it: perm[2+order.index(cls[it])]
    at={}
    for it in ITEMS: at.setdefault(sl(it),set()).add(it)
    stripes=collections.Counter()
    for it in ITEMS:
        if isinstance(it,int) and it not in BODYV|PANTV: stripes[sl(it)]+=W[it]
    main=max(stripes,key=stripes.get) if stripes else sl(0xA6)
    f=list(range(16))
    for k in (3,4,5):
        if not (at.get(k,set())&PANTV): f[k]={3:sl(0xB1),4:sl(0xB4),5:sl(0xB4)}[k]
    for k in (11,12,13):
        if not (at.get(k,set())&BODYV): f[k]={11:sl(0xA6),12:sl(0xA5),13:sl(0xA7)}[k]
    for k in (8,9,10):
        if not any(isinstance(it,int) and it not in BODYV|PANTV for it in at.get(k,set())): f[k]=main
    if 14 in at: f[14]=sl('ST')
    return f
for T in TPL: T['fold']=fold_of(T)
JREC={}
for team in TEAMS:
    for side in ('home','away'):
        j=by[f'{team} {side}']; i=R['names'].index(j['name'])
        bi=min(range(len(base)),key=lambda k:EY[base[k],i]); bi=pick_ok(list(range(len(base))),i,bi)
        if j['name'] in CHO and _pick([TPL[k]['names'][0] for k in range(len(base))],CHO[j['name']]) is not None: bi=_pick([TPL[k]['names'][0] for k in range(len(base))],CHO[j['name']])   # Abdul's picker choice
        ei=min(range(len(base)+len(extra)),key=lambda k:EY[(base+extra)[k],i]); ei=pick_ok(list(range(len(base)+len(extra))),i,ei)
        if j['name'] in CHO2 and _pick([TPL[k]['names'][0] for k in range(len(base)+len(extra))],CHO2[j['name']]) is not None: ei=_pick([TPL[k]['names'][0] for k in range(len(base)+len(extra))],CHO2[j['name']])
        pb,cb=jersey_pal(j,TPL[bi],team,side); pf,cf=jersey_pal(j,TPL[ei],team,side)
        JREC[(team,side)]=dict(base=bi,full=ei if ei>=len(base) else -1,pb=pb,pf=pf,cb=cb,cf=cf,
            eb=float(E[base[bi],i]),ef=float(E[(base+extra)[ei],i]))
# Abdul 2026-12-08 6:13 AM: the ROM's jersey selector. Each team's alternates after all home/away jerseys, each on the
# template Abdul picked for it (else the nearest), its palette from the team's home palette for the slots it leaves alone
ALTS={}
for team in TEAMS:
    ALTS[team]=sorted([j['name'].split(' ')[1] for j in JS if j['name'].startswith(team+' alt')],key=lambda a:int(a[3:]))
    for alt in ALTS[team]:
        j=by[f'{team} {alt}']; i=R['names'].index(j['name'])
        bi=min(range(len(base)),key=lambda k:EY[base[k],i]); bi=pick_ok(list(range(len(base))),i,bi)
        if j['name'] in CHO and _pick([TPL[k]['names'][0] for k in range(len(base))],CHO[j['name']]) is not None: bi=_pick([TPL[k]['names'][0] for k in range(len(base))],CHO[j['name']])   # Abdul's picker choice
        ei=min(range(len(base)+len(extra)),key=lambda k:EY[(base+extra)[k],i]); ei=pick_ok(list(range(len(base)+len(extra))),i,ei)
        if j['name'] in CHO2 and _pick([TPL[k]['names'][0] for k in range(len(base)+len(extra))],CHO2[j['name']]) is not None: ei=_pick([TPL[k]['names'][0] for k in range(len(base)+len(extra))],CHO2[j['name']])
        pb,cb=jersey_pal(j,TPL[bi],team,'home'); pf,cf=jersey_pal(j,TPL[ei],team,'home')
        JREC[(team,alt)]=dict(base=bi,full=ei if ei>=len(base) else -1,pb=pb,pf=pf,cb=cb,cf=cf,
            eb=float(E[base[bi],i]),ef=float(E[(base+extra)[ei],i]))
KEYS=[(t,s) for t in TEAMS for s in ('home','away')]+[(t,a) for t in TEAMS for a in ALTS[t]]
for k,T in enumerate(TPL):
    users=[(kk,v['pb'] if v['base']==k else v['pf']) for kk,v in JREC.items() if kk[1] in ('home','away') and (v['base']==k or v['full']==k)]
    m=[0]*16
    for s in range(1,16):
        if s==15: m[s]=15; continue
        m[s]=min(range(1,15),key=lambda q:sum(dEl(g2rgb(stockpal(*kk)[s]),g2rgb(p[q])) for kk,p in users)) if users else s
    T['remap']=m
SZ=lambda s:(((s>>2)&3)+1,(s&3)+1)
class Pool:
    def __init__(s,start): s.t=[b'\0'*32]*start; s.ix={}
    def put(s,b):
        if b in s.ix: return s.ix[b]
        n=len(b)//32
        if (len(s.t)*32)//0x20000 != ((len(s.t)+n)*32-1)//0x20000:
            while (len(s.t)*32)%0x20000: s.t.append(b'\0'*32)
        k=len(s.t); s.ix[b]=k; s.t+= [b[i*32:i*32+32] for i in range(n)]; return k
PCACHE={}
CREST={}; CMAPS=[]
def crest_of(fr):
    if fr in CREST: return CREST[fr]
    r=None; s_=SRC[fr]
    if s_[0]=='pic' and LAY[s_[1]] is not None:
        px,xo,yo=s_[2]; gx,gy,sx,sy,Rc,nosh=LAY[s_[1]][:6]; Rc=Rc+(LAY[s_[1]][6] if len(LAY[s_[1]])>6 else [])
        m=np.isin(px,CV)
        if m.any() and sum(q[2]*q[3] for q in Rc)<20:
            ys,xs=np.nonzero(m); r0,c0=ys.min(),xs.min()
            cm=bytearray(64)
            for y_,x_ in zip(ys,xs):
                if y_-r0<8 and x_-c0<8: v=int(px[y_,x_]); cm[(y_-r0)*8+(x_-c0)]=((v-0xC0)>>4)*5+(v&15)+1
            cm=bytes(cm)
            if cm not in CMAPS: CMAPS.append(cm)
            r=(gx+sx+int(c0),gy+sy+int(r0),CMAPS.index(cm))
    CREST[fr]=r; return r
# NHLPA 93's gloves on the ice (SPFgloves 353, the fight mod's glovestruct): its own frame has 6 pieces in 5 tiles (one
# glove tile 4 times, one 4x1 stick tile twice, flipped), and glovestruct has room for just those 5 chars. So the PC-colour
# picture (X93G, same place) is cut into that glove and that stick and laid out as 93's frame: (x, y, piece, flips)
GLOVES93=[(-33,-9,0,0),(-37,0,0,0x800),(47,-1,0,0x800),(32,5,0,0),(-45,6,1,0),(13,0,1,0x800)]
def gloves_entries(T,pool):
    px,xo,yo=SRC[353][2]; idx=T['lut'][px]
    cut=lambda x,y,w:idx[y+yo:y+yo+8,x+xo:x+xo+w*8]   # (the unflipped glove at -33,-9 and stick at -45,6)
    pieces=[(pool.put(tilebytes(cut(-33,-9,1))),0),(pool.put(b''.join(tilebytes(cut(-45,6,4)[:,c*8:c*8+8]) for c in range(4))),0xC)]
    return [(x,y,pieces[k][0],0x4000|f|pieces[k][1]) for x,y,k,f in GLOVES93]
def frame_entries(T,pool,fr):
    s=SRC[fr]
    if fr==353 and s[0]=='pic': return gloves_entries(T,pool)
    if s[0]=='pic' and LAY[s[1]] is not None:
        px,xo,yo=s[2]; gx,gy,sx,sy,Rc,nosh=LAY[s[1]][:6]; Rb=LAY[s[1]][6] if len(LAY[s[1]])>6 else []; idx=T['lut'][px]
        if nosh: idx=np.where(idx==15,0,idx)
        bl=np.zeros(idx.shape,np.uint8); lmap,lpal=layer_of(s[1]) or (BLOOD,0x2000)
        for v,q in lmap.items(): bl[px==v]=q
        if Rb: idx=np.where(bl>0,0,idx)
        h,w=idx.shape; H=max(r[1]+r[3] for r in Rc+Rb); W_=max(r[0]+r[2] for r in Rc+Rb)
        g=np.zeros((max(H*8,h+sy),max(W_*8,w+sx)),np.uint8); g[sy:sy+h,sx:sx+w]=idx
        sp=stock_pieces(fr) if fr<845 else []
        hi=(sp[0][3]&0x8000) if sp else 0
        out=[]
        cr=crest_of(fr)
        if cr: out.append((cr[0],cr[1],0xC000|cr[2],hi|0x4000))
        if Rb:
            gb=np.zeros(g.shape,np.uint8); gb[sy:sy+h,sx:sx+w]=bl
            for (tx,ty,wd,ht) in Rb:
                b=b''.join(tilebytes(gb[(ty+r)*8:(ty+r)*8+8,(tx+c)*8:(tx+c)*8+8]) for c in range(wd) for r in range(ht))
                out.append((gx+tx*8,gy+ty*8,pool.put(b),hi|lpal|((wd-1)<<2)|(ht-1)))
        for (tx,ty,wd,ht) in Rc:
            b=b''.join(tilebytes(g[(ty+r)*8:(ty+r)*8+8,(tx+c)*8:(tx+c)*8+8]) for c in range(wd) for r in range(ht))
            out.append((gx+tx*8,gy+ty*8,pool.put(b),hi|0x4000|((wd-1)<<2)|(ht-1)))
        return out
    out=[]
    for (x,y,tile,attr) in (stock_pieces(fr) if fr<845 else []):
        W_,H_=SZ(attr&0xff); raw=ST[tile*32:(tile+W_*H_)*32]
        if (attr>>13)&3==2 and fr not in NONPLAYER:
            m=T['remap']; raw=bytes((m[b>>4]<<4)|m[b&15] for b in raw)
        out.append((x,y,pool.put(raw),attr))
    return out
def table(T,pool):
    fe=[frame_entries(T,pool,fr) for fr in range(1,NFX)]
    off=[]; data=b''; b0=(NFX+1)*2
    for ent in [[]]+fe:
        off.append(b0+len(data)); data+=b''.join(struct.pack('>hhHH',*e) for e in ent)
    off.append(b0+len(data))
    return b''.join(struct.pack('>H',o) for o in off[:NFX+1])+data
# base: linear pool
bp=Pool(1); btab=[table(T,bp) for T in TPL[:len(base)]]
print('base pool %.3f MB (limit 1.875)'%(len(bp.t)*32/2**20),'tables',len(btab[0]))
open(f'{OUT}/pcspool.bin','wb').write(b''.join(bp.t)); open(f'{OUT}/pcsnum.inc','w').write(f'PcsNumBase\tequ\t{len(base)}\t\t\t\t\t;base templates (made by the data scripts)\nPcsNumTeams\tequ\t{len(TEAMS)}\t\t\t\t\t;teams in the jersey tables\nPcsTabHigh\tequ\t{int(os.environ.get("PCS_TABHIGH","0"))}\t\t\t\t\t;1 = the jersey tables past 2 MB with the pool (a league cartridge)\n')
for k,t in enumerate(btab): open(f'{OUT}/pcstbl{k}.bin','wb').write(t)
# ssf2 banks: "PCSB", bank word, table offset word (8), table, tiles (indices from the bank's start)
banks=[]
for n,T in enumerate(TPL[len(base):]):
    bank=8+n
    # table size is fixed by the layout: build once with a dummy pool to get its length
    tl=len(table(T,Pool(1)))
    start=(8+tl+31)//32
    p=Pool(start); tb=table(T,p)
    blob=bytearray(b''.join(p.t)); blob[0:8]=b'PCSB'+struct.pack('>HH',bank,8); blob[8:8+len(tb)]=tb
    assert len(blob)<=0x80000, (n,len(blob))
    blob+=b'\xff'*(0x80000-len(blob)); banks.append(bytes(blob))
    print('bank',bank,T['names'][0],'%.0f KB used'%((len(p.t))*32/1024))
open(f'{OUT}/pcsbanks.bin','wb').write(b''.join(banks))
# teams: per jersey 68 bytes: full template (word, -1 none), its 16 colours; base template word, its 16 colours
with open(f'{OUT}/pcsteams.bin','wb') as f:
    for team,side in KEYS:
            r=JREC[(team,side)]
            f.write(struct.pack('>h',r['full'])); f.write(b''.join(struct.pack('>H',v) for v in r['pf']))
            f.write(struct.pack('>h',r['base'])); f.write(b''.join(struct.pack('>H',v) for v in r['pb']))
with open(f'{OUT}/pcsfold.bin','wb') as f:
    for team,side in KEYS:
            r=JREC[(team,side)]; f.write(bytes(TPL[r['full'] if r['full']>=0 else r['base']]['fold'])); f.write(bytes(TPL[r['base']]['fold']))
for T in TPL: print('fold',T['names'][0],[ (k,v) for k,v in enumerate(T['fold']) if k!=v])
with open(f'{OUT}/pcsclut.bin','wb') as f:
    for team,side in KEYS:
            r=JREC[(team,side)]; f.write(bytes(r['cf'])); f.write(bytes(r['cb']))
open(f'{OUT}/pcscrest.bin','wb').write(b''.join(CMAPS))
print('crest frames',sum(1 for v in CREST.values() if v),'maps',len(CMAPS))
# template list: base k -> 0, ssf2 -> bank
with open(f'{OUT}/pcstpl.bin','wb') as f:
    for k,T in enumerate(TPL): f.write(struct.pack('>H',0 if k<len(base) else 8+k-len(base)))
# the selector: per team its first alternate's jersey number and how many; per jersey its name (length byte + 15)
NM={}
LS=paths.LEAGUE
for l in open(LS+'/colours.csv').read().splitlines()[1:]:
    c=l.split(',')
    if len(c)>=4: NM[(c[0],c[1])]=c[3].strip()
with open(f'{OUT}/pcsalts.bin','wb') as f:
    for team in TEAMS: f.write(struct.pack('>HH',KEYS.index((team,ALTS[team][0])) if ALTS[team] else 0,len(ALTS[team])))
import base as _base
def jname(team,side):
    if (team,side) in _base.EXTRA: return _base.EXTRA[(team,side)]['label']   # (another season's: "Away 2025-26", base.other_seasons)
    if side=='home': return 'Home'
    if side=='away': return 'Away'
    n=NM.get((team,side),'')
    if n=='Hometown Remix': n='Remix'          # Abdul 12-08: the short name
    if not n:                                 # Alternate, Alternate 2 ... counting only the unnamed ones
        k=sum(1 for a in ALTS[team][:ALTS[team].index(side)] if not NM.get((team,a),'') and (team,a) not in _base.EXTRA)
        n='Alternate' if k==0 else f'Alternate {k+1}'
    n=''.join(ch for ch in n if 32<=ord(ch)<127)[:14].rstrip()
    return n
with open(f'{OUT}/pcsjname.bin','wb') as f:
    for team,side in KEYS:
        n=jname(team,side).encode(); f.write(bytes([len(n)])+n+b' '*(15-len(n)))
json.dump([' '.join(k)+' = '+jname(*k) for k in KEYS],open(f'{OUT}/pcsjkeys.json','w'),indent=0)
pickle.dump(dict(KEYS=KEYS,JREC=JREC,TPL=[dict(names=T['names'],lv=T['lv'],perm=T['perm']) for T in TPL],nbase=len(base)),open(f'{OUT}/meta3.pkl','wb'))
import subprocess; subprocess.run(['python3',paths.here('names.py'),OUT])   # pcsnames.inc (boot screen)
for kk,v in sorted(JREC.items()): print(kk, 'base',TPL[v['base']]['names'][0],'%.1f'%v['eb'],'full',TPL[v['full']]['names'][0] if v['full']>=0 else '-','%.1f'%v['ef'])
