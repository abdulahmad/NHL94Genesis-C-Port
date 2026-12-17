"""Part 2 (the first jersey-template ROM build; gen7.py runs only its IW / assign part): templates, palettes, tile pool, per-template frame tables -> PCS_OUT"""
from gen import *
OUT=paths.OUT; os.makedirs(OUT,exist_ok=True)
L=pickle.load(open(paths.work('layout.pkl'),'rb'))
G=pickle.load(open('groups4.pkl','rb'))
R=pickle.load(open('fallback2_1.6.pkl','rb'))['93-94']
JS=load_set('93-94'); classify(JS); by={j['name']:j for j in JS}
IW=collections.Counter()
for f in PF.values():
    u,c=np.unique(f,return_counts=True)
    for v,n in zip(u,c):
        it=tiles.LUTI[v]
        if it not in (None,'S'): IW[it]+=int(n)
for p in (0xA5,0xA6,0xA7,0xB4,0xB1,0xBE,0xBF): IW[p]*=2
def assign(cJ,P):
    cls=collections.defaultdict(list)
    for it,k in zip(ITEMS,P): cls[k].append(it)
    out={}
    for k,its in cls.items():
        cands={cJ[i] for i in its}; best=min(cands,key=lambda q:sum(IW[i]*dEl(q,cJ[i]) for i in its))
        for i in its: out[i]=best
    return out
TEAMS='ANH BOS BUF CGY CHI DAL DET EDM FLA HFD LA MTL NJ NYI NYR OTW PHI PIT QUE SJ STL TB TOR VAN WSH WPG ASE ASW'.split()
E=R['E']; ch=R['chosen']
TPL=[]                                   # (names, P, lut)
def perm_of(P):
    # the cartridge's fixed palette slots: 1 dark grey (blade), 2 black, 6 skin, 7 skin dark, 15 shadow
    cls=dict(zip(ITEMS,P)); order=[]
    for it in tiles.PRI:
        if cls[it] not in order: order.append(cls[it])
    perm=[0]*16; perm[1]=15; used={15}
    for it,slot in (('K',2),('BL',1),('SM',6),('SD',7)):
        o=2+order.index(cls[it])
        if perm[o]==0 and slot not in used: perm[o]=slot; used.add(slot)
    free=[s for s in (3,4,5,8,9,10,11,12,13,14,1,6,7) if s not in used]
    for o in range(2,2+len(order)):
        if perm[o]==0: perm[o]=free.pop(0)
    return perm
for t in ch:
    names,lv=R['T'][t]; P=meet([part_of(at_level(by[n],lv)) for n in names])
    perm=perm_of(P); lut=np.array([perm[v] for v in tiles.index_lut(P)],np.uint8)
    TPL.append((names,lv,P,lut,perm))
OVR={}                                   # current-set overrides don't apply to 93-94
def gpal(c): return (int(round(c[2]/36))*2<<8)|(int(round(c[1]/36))*2<<4)|(int(round(c[0]/36))*2)
def stockpal(team,side):
    fn=f'{G94}/Pals/{team}{"h" if side=="home" else "v"}'
    fn=fn+'.pal' if os.path.exists(fn+'.pal') else fn+'94.pal'
    b=open(fn,'rb').read(); return [struct.unpack('>H',b[i*2:i*2+2])[0] for i in range(16)]
def g2rgb(v): return ((v&15)//2*36,(v>>4&15)//2*36,(v>>8&15)//2*36)
jt={}; pals={}
for team in TEAMS:
    for side in ('home','away'):
        j=by[f'{team} {side}']; i=R['names'].index(j['name'])
        ti=int(np.argmin(E[ch,i])); names,lv,P,lut,perm=TPL[ti]
        cc=at_level(j,lv) if j['name'] in names else at_level(j,level([j])[0])
        a=assign(cc,P); sp=stockpal(team,side)
        cls=dict(zip(ITEMS,P)); order=[]
        for it in tiles.PRI:
            if cls[it] not in order: order.append(cls[it])
        pal=list(sp)            # unused slots keep the cartridge's colours
        pal[15]=sp[15]
        for it in ITEMS: pal[perm[2+order.index(cls[it])]]=gpal(a[it])
        jt[(team,side)]=ti; pals[(team,side)]=pal
# stock index -> template index, per template (colour match over its jerseys)
REMAP=[]
for ti,(names,lv,P,lut,perm) in enumerate(TPL):
    users=[k for k,v in jt.items() if v==ti]; m=[0]*16
    for s in range(1,16):
        if s==15: m[s]=15; continue
        best=min([q for q in range(1,15)],key=lambda q:sum(dEl(g2rgb(stockpal(*k)[s]),g2rgb(pals[k][q])) for k in users))
        m[s]=best
    REMAP.append(m)
SZ=lambda s:(((s>>2)&3)+1,(s&3)+1)
pool=[]; pidx={}
def put(piece_bytes):
    if piece_bytes in pidx: return pidx[piece_bytes]
    # never let a piece cross a 128 KB boundary (VDP DMA)
    n=len(piece_bytes)//32
    if (len(pool)*32)//0x20000 != ((len(pool)+n)*32-1)//0x20000:
        while (len(pool)*32)%0x20000: pool.append(b'\0'*32)
    k=len(pool); pidx[piece_bytes]=k
    for i in range(n): pool.append(piece_bytes[i*32:i*32+32])
    return k
pool.append(b'\0'*32)
tables=[]
for ti,(names,lv,P,lut,perm) in enumerate(TPL):
    fr_entries=[]
    for fr in range(1,NF):
        if fr in L:
            p,(gx,gy,sx,sy,Rc,nosh)=L[fr]; px=PF[p]; idx=lut[px]
            if nosh: idx=np.where(idx==15,0,idx)
            h,w=idx.shape; H=max(r[1]+r[3] for r in Rc); W=max(r[0]+r[2] for r in Rc)
            g=np.zeros((H*8,W*8),np.uint8); g[sy:sy+h,sx:sx+w]=idx[:H*8-sy,:W*8-sx]
            hi=stock_pieces(fr)[0][3]&0x8000 if stock_pieces(fr) else 0
            ent=[]
            for (tx,ty,wd,ht) in Rc:
                b=b''.join(tilebytes(g[(ty+r)*8:(ty+r)*8+8,(tx+c)*8:(tx+c)*8+8]) for c in range(wd) for r in range(ht))
                ent.append((gx+tx*8,gy+ty*8,put(b),hi|0x4000|((wd-1)<<2)|(ht-1)))
        else:
            ent=[]
            for (x,y,tile,attr) in stock_pieces(fr):
                W_,H_=SZ(attr&0xff); raw=ST[tile*32:(tile+W_*H_)*32]
                if (attr>>13)&3==2:
                    m=REMAP[ti]; raw=bytes((m[b>>4]<<4)|m[b&15] for b in raw)
                ent.append((x,y,put(raw),attr))
        fr_entries.append(ent)
    # stock layout: word offsets for frames 0..NF (frame 0 = the table), then 8-byte entries
    off=[]; data=b''; base=(NF+1)*2
    for ent in [[]]+fr_entries:
        off.append(base+len(data)); data+=b''.join(struct.pack('>hhHH',*e) for e in ent)
    off.append(base+len(data))
    tbl=b''.join(struct.pack('>H',o) for o in off[:NF+1])+data
    tables.append(tbl)
print('pool tiles',len(pool),'= %.2f MB'%(len(pool)*32/2**20),'tables',[len(t) for t in tables])
open(f'{OUT}/pcspool.bin','wb').write(b''.join(pool))
for ti,t in enumerate(tables): open(f'{OUT}/pcstbl{ti}.bin','wb').write(t)
# per team: home/away template number + palette (32 bytes each)
with open(f'{OUT}/pcsteams.bin','wb') as f:
    for team in TEAMS:
        for side in ('home','away'):
            f.write(struct.pack('>H',jt[(team,side)])); f.write(b''.join(struct.pack('>H',v) for v in pals[(team,side)]))
print({f'{k[0]} {k[1]}':TPL[v][0][0] for k,v in jt.items()})
pickle.dump(dict(jt=jt,pals=pals,REMAP=REMAP,TPL=[(t[0],t[1],t[4]) for t in TPL]),open(f'{OUT}/meta.pkl','wb'))
