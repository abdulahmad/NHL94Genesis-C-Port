import paths
import os
# split the 7 base tables into one shared geometry table (tile word = piece number) + per-template tile lists
import struct,sys
O=paths.OUT
import os
NB=int(os.environ.get('PCS_NBASE','7'))
T=[open(f'{O}/pcstbl{k}.bin','rb').read() for k in range(NB)]
n=struct.unpack('>H',T[0][2:4])[0]//2   # entries
geo=bytearray(T[0]); lists=[[] for _ in T]
b0=n*2; end=struct.unpack('>H',T[0][(n-1)*2:(n-1)*2+2])[0]
for k,t in enumerate(T):
    assert t[:b0]==T[0][:b0]
    for p in range(b0,len(t),8):
        x,y,tile,attr=struct.unpack('>hhHH',t[p:p+8]); g=struct.unpack('>hhHH',T[0][p:p+8])
        assert (x,y,attr)==(g[0],g[1],g[3]),(k,p)
        lists[k].append(tile)
npc=len(lists[0]); assert npc<65536
offs=[struct.unpack('>H',T[0][i*2:i*2+2])[0] for i in range(n)]
# a piece with the same tiles as the piece before it in every template (the gloves on the ice: one glove 4 times, one stick
# twice) keeps the same tile word, so addframe2 sends its tiles once as for the cartridge's frames
for f in range(n-1):
    prev=None
    for k,p in enumerate(range(offs[f],offs[f+1],8)):
        if struct.unpack('>H',geo[p+4:p+6])[0]>=0xC000: prev=None; continue
        i=(p-b0)//8; same=tuple(l[i] for l in lists); sz=geo[p+7]
        if prev and prev[0]==same and prev[2]==sz: geo[p+4:p+6]=geo[prev[1]+4:prev[1]+6]
        else: geo[p+4:p+6]=struct.pack('>H',k*16)
        prev=(same,p,sz)
assert offs[0]==b0
open(f'{O}/pcsgeom.bin','wb').write(geo)
open(f'{O}/pcslst.bin','wb').write(b''.join(struct.pack('>H',v) for l in lists for v in l))
print('entries',n,'pieces',npc,'geom',len(geo),'lists',NB*npc*2)
