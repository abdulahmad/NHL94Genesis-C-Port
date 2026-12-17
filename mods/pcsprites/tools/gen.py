"""Experimental pcsprites ROM data: 94G frames drawn with NHL 95 PC pictures in the base-cart templates (93-94)."""
import sys, os, struct, pickle, collections
import paths; os.makedirs(paths.WORK,exist_ok=True); os.chdir(paths.WORK)
from fam import *
import numpy as np
G94=paths.G94
SD=open(G94+'/frameSprData.bin','rb').read(); ST=open(G94+'/Spritetiles.bin','rb').read()
w16=lambda o:struct.unpack('>H',SD[o:o+2])[0]
NF=845                                  # frames 1..844
MAXP=int(os.environ.get('MAXP','4'))
D=pickle.load(open(paths.work('pc95.pkl'),'rb'))
XY={k:(v[1],v[2]) for k,v in D['frames'].items()}
def pc_frame(fr):
    if fr<1 or fr>657 or 353<=fr<377 or fr in (381,382): return -1
    if fr<539: return fr-1
    if fr<563: return 538+(fr-539)//3*2+((fr-539)%3==1)
    return fr-9
def stock_pieces(f):
    a,b=w16(f*2),w16(f*2+2); out=[]
    for p in range((b-a)//8): out.append(struct.unpack('>hhHH',SD[a+p*8:a+p*8+8]))
    return out
def tilebytes(img):      # 8x8 uint8 indices -> 32 bytes
    return bytes(((int(img[r,c])<<4)|int(img[r,c+1])) for r in range(8) for c in range(0,8,2))
def cover(mask, lam):
    """tile mask (Ht x Wt bool) -> rectangles (tx,ty,w,h), column-major first-uncovered anchor"""
    Ht,Wt=mask.shape; cov=np.zeros_like(mask); rects=[]
    while True:
        left=np.argwhere(mask & ~cov)
        if len(left)==0: return rects
        ty,tx=min(left,key=lambda p:(p[1],p[0]))
        best=None
        for wd in range(1,5):
            for ht in range(1,5):
                if tx+wd>Wt or ty+ht>Ht: continue
                sub=cov[ty:ty+ht,tx:tx+wd]
                if sub.any(): continue
                m=mask[ty:ty+ht,tx:tx+wd]; n=int(m.sum()); e=wd*ht-n
                # a rect whose last row/col is empty is pointless
                if not m[-1,:].any() or not m[:,-1].any(): continue
                sc=n-lam*e
                if best is None or sc>best[0]: best=(sc,(tx,ty,wd,ht))
        r=best[1]; rects.append(r); cov[r[1]:r[1]+r[3],r[0]:r[0]+r[2]]=True
def layout(f, noshadow=False):
    """PC frame f -> (origin x, y of the tile grid relative to the anchor, rects) or None"""
    px=PF[f]; m=(px!=0xFF)
    if noshadow:
        for v in SH: m&=(px!=v)
    xo,yo=XY[f]; h,w=m.shape; best=None
    for sy in range(8):
        for sx in range(8):
            H=(h+sy+7)//8; W=(w+sx+7)//8
            g=np.zeros((H*8,W*8),bool); g[sy:sy+h,sx:sx+w]=m
            tm=g.reshape(H,8,W,8).any(axis=(1,3))
            for lam in (0.25,0.5,1.0,2.0,4.0):
                R=cover(tm,lam); nt=sum(r[2]*r[3] for r in R)
                if nt<=20 and len(R)<=MAXP:
                    k=(nt,len(R))
                    if best is None or k<best[0]: best=(k,(sx,sy,R))
    if best is None: return None
    sx,sy,R=best[1]
    return (-xo-sx,-yo-sy,sx,sy,R,noshadow)
if __name__=='__main__':
    L={}; bad=[]
    for fr in range(1,NF):
        p=pc_frame(fr)
        if p<0 or p not in PF: continue
        lo=layout(p) or layout(p,True)
        if lo is None: bad.append(fr); continue
        L[fr]=(p,lo)
    pickle.dump(L,open(os.environ.get('LAYOUT',paths.work('layout.pkl')),'wb'))
    n=[len(v[1][4]) for v in L.values()]; t=[sum(r[2]*r[3] for r in v[1][4]) for v in L.values()]
    print('PC frames laid out',len(L),'no fit',len(bad),bad[:20],'noshadow',sum(v[1][5] for v in L.values()))
    print('pieces mean %.2f max %d tiles mean %.1f max %d'%(np.mean(n),max(n),np.mean(t),max(t)))
