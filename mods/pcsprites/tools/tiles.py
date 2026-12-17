from sub2 import *
FIXMAP={0x0:'K',0xf:'K',0x6d:'K',0x8c:'K',0x8b:'K',0x8:'BL',0x85:'SL',0x84:'SL',0x86:'SM',0x48:'SM',0x87:'SD',0x49:'SD',0x8a:'SD',0x88:'ST'}
PRI=['K','BL','SL','SM','SD','ST',0xA5,0xA6,0xA7,0xB4,0xB1,0xBF,0xBE,0xB5,0xB6,0xB7]+[v for v in ZZ if v not in (0xA5,0xA6,0xA7,0xB4,0xB1,0xBF,0xBE,0xB5,0xB6,0xB7)]
c0=colours(RECS[0][0])
def item_of(v):
    if v==0xFF or v in (0x1,0x59): return None
    if v in SH: return 'S'
    if v in FIXMAP: return FIXMAP[v]
    if 0x90<=v<0xC0: return v
    if v>=0xC0: return 0xA5            # the crest: its own sprite on top; under it the body
    return min(FIXV,key=lambda k:dEl(c0[FIXV[k]],c0[v]))
LUTI=np.zeros(256,object)
for v in range(256): LUTI[v]=item_of(v)
def index_lut(part):
    """sprite value -> palette index (0 transparent, 1 shadow, 2.. the classes in priority order)"""
    cls=dict(zip(ITEMS,part)); order=[]
    for it in PRI:
        if cls[it] not in order: order.append(cls[it])
    idx={c:2+i for i,c in enumerate(order)}
    lut=np.zeros(256,np.uint8)
    for v in range(256):
        it=LUTI[v]; lut[v]=0 if it is None else (1 if it=='S' else idx[cls[it]])
    return lut
def tiles_of(lut):
    out=[]
    for k in sorted(PF):
        f=lut[PF[k]]; h,w=f.shape; H=(h+7)//8*8; Wd=(w+7)//8*8
        g=np.zeros((H,Wd),np.uint8); g[:h,:w]=f
        for y in range(0,H,8):
            for x in range(0,Wd,8):
                t=g[y:y+8,x:x+8]
                if t.any(): out.append(t.tobytes())
    return out
