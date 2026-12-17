# penalty box men in the templates (exec'd at the end of gen5.py / gen6.py: needs TPL, OUT, tilebytes, ppv, np, struct)
# pcsbox.bin  : per template (TPL order) 14 tiles: side view (crowd frames 1Ah-1Fh) 2x4, then front view (39h-3Eh) 2x3;
#               crest pixels left clear (0)
# pcsboxc.bin : the front view's crest map, 6 tiles x 64 pixels: crest cell + 1 (0 = the template's pixel)
# pcscrowd.bin: a Crowd.anim-shaped frame table holding only the box men's frames, one piece each, tile word
#               $8000 + 0 (home side view), 8 (home front), 14 / 22 (visitors): PcsCrowdTile adds the box men's VRAM
_XB=ppv.load(paths.GAPS+'/XBOX.PPV')
_CVS=set(CV)
def _tiles(px,lut,crest=False):
    h,w=px.shape; out=b''; cm=b''
    for c in range(w//8):
        for r in range(h//8):
            blk=px[r*8:r*8+8,c*8:c*8+8]; idx=lut[blk].copy(); m=np.zeros((8,8),np.uint8)
            for y in range(8):
                for x in range(8):
                    v=int(blk[y,x])
                    if v==0xFF: idx[y,x]=0
                    elif crest and v in _CVS: idx[y,x]=0; m[y,x]=((v-0xC0)>>4)*5+(v&15)+1
            out+=tilebytes(idx); cm+=bytes(m.flatten())
    return out,cm
# the side view man holds his stick (as the PC's seated man 382 does: up in front of him, leaning back, colour 88h), one
# pixel a row where he is clear: rows 6-7 column 2, 8-11 column 3, 12-16 column 4 (the benches seat this man too)
_SV=_XB[26][0].copy()
for _y in range(6,17):
    _x=2+(_y>=8)+(_y>=12)
    if _SV[_y,_x]==0xFF: _SV[_y,_x]=0x88
# and wears the PC seated man's yoke (Abdul 2026-12-12: "none of the players have a yoke": this picture's few yoke pixels
# under the chin are hidden by the man in front): NHL 95 PC's seated man 382, two rows higher there (his face is our rows
# 6-7), shows the yoke (A1-A3) rising behind his head; those pixels go on our man wherever he has jersey, skin or nothing
_PM=PF[382]; _YK={0xA1,0xA2,0xA3}; _ON={0xA1,0xA2,0xA3,0xA5,0xA6,0xA7,0x91,0x9F,0xFF}
for _y in range(4,14):
    for _x in range(16):
        _v=int(_PM[_y-2,_x]) if _y-2<_PM.shape[0] and _x<_PM.shape[1] else 0xFF
        if _v in _YK and int(_SV[_y,_x]) in _ON|{0x87}:
            if int(_SV[_y,_x])==0x87 and not any(int(_PM[_y-2,_x+_d]) in _YK for _d in (-1,1) if 0<=_x+_d<_PM.shape[1]): continue
            _SV[_y,_x]=_v
# (Abdul 2026-12-12 on the first cut: a gap between the yoke and the neck, the yoke's outer edge missing, the stick not in his
# hand) the PC man's neck (87) fills the gap beside the yoke; where his yoke's A1 edge falls one column past our 16 the
# yoke's last pixel is that edge; the stick runs on one more pixel, into the glove
for _y in range(4,14):
    for _x in range(16):
        if int(_SV[_y,_x])==0xFF and int(_PM[_y-2,_x])==0x87 and _x+1<16 and int(_SV[_y,_x+1]) in _YK: _SV[_y,_x]=0x87
    if _PM.shape[1]>16 and int(_PM[_y-2,16])==0xA1 and int(_SV[_y,15]) in _YK: _SV[_y,15]=0xA1
if _SV[17,5]==0xFF: _SV[17,5]=0x88
_box=b''
for T in TPL:
    a,_=_tiles(_SV,T['lut']); b,cmap=_tiles(_XB[57][0],T['lut'],True)
    assert len(a)==8*32 and len(b)==6*32
    _box+=a+b
open(f'{OUT}/pcsbox.bin','wb').write(_box); open(f'{OUT}/pcsboxc.bin','wb').write(cmap)
_A=open(paths.G94+'/Crowd.anim','rb').read()
_fo=struct.unpack('>I',_A[4:8])[0]; _FT=_A[_fo:]
_off=lambda k: struct.unpack('>H',_FT[k*2:k*2+2])[0]
_nw=_off(1)//2; _nf=_nw-1          # offset words; frame 0 = none
def _frame(k): return [struct.unpack('>hhHH',_FT[q:q+8]) for q in range(_off(k),_off(k+1),8)]
_fr=[]
for k in range(_nf):
    p=_frame(k) if k else []
    if 0x1A<=k<=0x1F or 0x39<=k<=0x3E:
        side=k>=0x39; home=(k-(0x39 if side else 0x1A))>=3
        x0=min(x for x,y,t,a in p); y1=max(y+((a&3)+1)*8 for x,y,t,a in p)
        h=24 if side else 32
        tile=0x8000+(14 if not home else 0)+(8 if side else 0)
        p=[(x0,y1-h,tile,(0x4000 if home else 0x6000)|(6 if side else 7))]
        _fr.append(p)
    else: _fr.append([])          # (only the box men's frames are read from this table: PcsCrowdFr)
_b0=_nw*2; _data=b''; _offs=[]
for p in _fr: _offs.append(_b0+len(_data)); _data+=b''.join(struct.pack('>hhHH',*e) for e in p)
_offs.append(_b0+len(_data))
open(f'{OUT}/pcscrowd.bin','wb').write(b''.join(struct.pack('>H',o) for o in _offs)+_data)
print('box men: templates',len(TPL),'crest pixels',sum(1 for v in cmap if v),'crowd frames',_nf)
