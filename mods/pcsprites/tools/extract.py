import pycdlib, io, sys, pickle, numpy as np
iso=pycdlib.PyCdlib(); iso.open(sys.argv[1])
def get(n):
    b=io.BytesIO(); iso.get_file_from_iso_fp(b, iso_path='/'+n+';1'); return b.getvalue()
names=[f.split(';')[0] for _,_,fs in iso.walk(iso_path='/') for f in fs]
def refpack(d):
    i=0; hdr=d[0]<<8|d[1]; i=2
    if hdr&0x100: i+=3
    size=d[i]<<16|d[i+1]<<8|d[i+2]; i+=3
    out=bytearray()
    while i<len(d):
        b0=d[i]
        if b0<0x80:
            b1=d[i+1]; i+=2; lit=b0&3; out+=d[i:i+lit]; i+=lit
            ln=((b0>>2)&7)+3; off=((b0&0x60)<<3)+b1+1
        elif b0<0xC0:
            b1,b2=d[i+1],d[i+2]; i+=3; lit=b1>>6; out+=d[i:i+lit]; i+=lit
            ln=(b0&0x3f)+4; off=((b1&0x3f)<<8)+b2+1
        elif b0<0xE0:
            b1,b2,b3=d[i+1],d[i+2],d[i+3]; i+=4; lit=b0&3; out+=d[i:i+lit]; i+=lit
            ln=((b0&0x0c)<<6)+b3+5; off=((b0&0x10)<<12)+(b1<<8)+b2+1
        elif b0<0xFC:
            lit=((b0&0x1f)<<2)+4; i+=1; out+=d[i:i+lit]; i+=lit; continue
        else:
            lit=b0&3; i+=1; out+=d[i:i+lit]; break
        for _ in range(ln): out.append(out[-off])
    return bytes(out)
rp=refpack(get('RINKPAL.QFS'))
pal=None
cnt=int.from_bytes(rp[8:12],'little')
for k in range(cnt):
    if rp[16+8*k:20+8*k]==b'!pal':
        o=int.from_bytes(rp[20+8*k:24+8*k],'little'); pal=np.array([[ (rp[o+16+c*3+j]&63)<<2|(rp[o+16+c*3+j]&63)>>4 for j in range(3)] for c in range(256)],np.uint8)
frames={}
for n in names:
    if not (n.endswith('.PPV') and n[0].isdigit()): continue
    b=get(n)
    if b[:4]!=b'SHPI': continue
    for i in range(int.from_bytes(b[8:12],'little')):
        tag=b[16+8*i:20+8*i]
        if tag[:1]==b'!': continue
        try: num=int(tag.decode())
        except: continue
        o=int.from_bytes(b[20+8*i:24+8*i],'little')
        w=int.from_bytes(b[o+4:o+6],'little',signed=True); h=int.from_bytes(b[o+6:o+8],'little',signed=True)
        xo=int.from_bytes(b[o+8:o+10],'little',signed=True); yo=int.from_bytes(b[o+10:o+12],'little',signed=True)
        px=bytearray(); j=o+16
        while len(px)<w*h and j<len(b):
            c=b[j]; j+=1
            if c==0: break
            if c>=128: px+=b[j:j+256-c]; j+=256-c
            else: px+=bytes([b[j]])*c; j+=1
        if len(px)>=w*h: frames[num]=(np.frombuffer(bytes(px[:w*h]),np.uint8).reshape(h,w),xo,yo)
pickle.dump(dict(pal=pal,frames=frames,home=get('HOMEPALS.BIN'),away=get('AWAYPALS.BIN')),open(sys.argv[2],'wb'))
print(len(frames), pal is not None, min(frames), max(frames))
