# face-off close-up tiles: ONE copy drawn in line 2 (home) and line 3 (visitors). Per home/visitor pair (and whether each uses
# its SSF2 or base template) a joint stock slot -> template slot table, best for both palettes; packed as a nibble remap table
import paths
import struct,os,math
exec(open(paths.here('lut6.py')).read().split("t=open(")[0])
t=open(f'{O}/pcsteams.bin','rb').read()
def pal(n,s,half): e=t[(n*2+s)*68+half:][:34]; return [struct.unpack('>H',e[2+i*2:4+i*2])[0] for i in range(16)]
out=bytearray(); FO=open(f'{O}/pcsfold.bin','rb').read()
for h in range(len(TEAMS)):
    for v in range(len(TEAMS)):
        sh=stockpal(TEAMS[h],'home'); sv=stockpal(TEAMS[v],'away')
        for hf in (0,34):
            for vf in (0,34):
                ph=pal(h,0,hf); pv=pal(v,1,vf)
                if os.environ.get('PCS_ALIGN','1')=='1':
                    # templates sit in the cartridge's slots (gen5): same slots, only 14 (stick brown) -> 7 when a team colour has it
                    fh=FO[((h*2)*2+(0 if hf==0 else 1))*16:][:16]; fv=FO[((v*2+1)*2+(0 if vf==0 else 1))*16:][:16]
                    lut=[]
                    for k in range(16):
                        a,b=fh[k],fv[k]
                        lut.append(a if a==b else min((a,b),key=lambda x:d(ph[x],ph[a])+d(pv[x],pv[b])))
                else:
                    lut=[0]+[min(range(1,15),key=lambda q:(d(sh[k],ph[q])+d(sv[k],pv[q]),q!=k)) for k in range(1,15)]+[15]
                out+=bytes((lut[2*i]<<4)|lut[2*i+1] for i in range(8))
open(f'{O}/pcsfolut.bin','wb').write(out); print(len(out))
