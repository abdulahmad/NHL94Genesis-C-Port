# per jersey: stock team palette slot -> nearest slot of the jersey's template palette (centre ice crest tiles)
import paths
import struct,os,math
O=paths.OUT
exec(open(paths.here('setcfg.py')).read())
def rgb(v): return ((v&15)//2*36,(v>>4&15)//2*36,(v>>8&15)//2*36)
def lab(c):
    def f(u):
        u/=255; return ((u+0.055)/1.055)**2.4 if u>0.04045 else u/12.92
    r,g,b=map(f,c); X=(0.4124*r+0.3576*g+0.1805*b)/0.9505; Y=0.2126*r+0.7152*g+0.0722*b; Z=(0.0193*r+0.1192*g+0.9505*b)/1.089
    h=lambda t: t**(1/3) if t>0.008856 else 7.787*t+16/116
    return (116*h(Y)-16,500*(h(X)-h(Y)),200*(h(Y)-h(Z)))
def d(a,b): return math.dist(lab(rgb(a)),lab(rgb(b)))
t=open(f'{O}/pcsteams.bin','rb').read(); out=b''; worst=[]
for n,team in enumerate(TEAMS):
    for s,side in enumerate(('home','away')):
        e=t[(n*2+s)*68:(n*2+s+1)*68]; sp=stockpal(team,side)
        for half in (0,34):
            pal=[struct.unpack('>H',e[half+2+i*2:half+4+i*2])[0] for i in range(16)]
            lut=[0]+[min(range(1,15),key=lambda q:(d(sp[k],pal[q]),q!=k)) if k!=15 else 15 for k in range(1,16)]
            worst.append((max(d(sp[k],pal[lut[k]]) for k in range(1,15)),team,side,half))
            out+=bytes(lut)
open(f'{O}/pcslut.bin','wb').write(out); print(len(out)); print(sorted(worst)[-6:])
