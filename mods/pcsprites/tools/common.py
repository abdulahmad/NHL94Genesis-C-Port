import paths
import pickle, numpy as np, csv, re, os, glob
D = pickle.load(open(paths.work('pc95.pkl'),'rb'))
PCN='BOS BUF CGY CHI DET EDM HFD LA DAL MTL NJ NYI NYR OTW PHI PIT QUE STL SJ TB TOR VAN WSH WPG ANH FLA ASW ASE'.split()
SHADOW=0x63
def fixed(side, recs):
    b=bytearray(recs)
    if not paths.PALFIX: return bytes(b)
    src=open(paths.PALFIX).read()
    for s,t,at,v in re.findall(r'\{ (\d), +(\d+), +(\d+), 0x([0-9A-F]{2}) \}', src):
        if int(s)==side: b[int(t)*448+int(at)]=int(v,16)
    return bytes(b)
RECS=[[fixed(s,B)[t*448:(t+1)*448] for t in range(28)] for s,B in ((0,D['home']),(1,D['away']))]
def rec_pal(rec):
    p=D['pal'].copy().astype(int)
    for c in range(64): p[0x80+c]=[(rec[c*3+k]&63)<<2|(rec[c*3+k]&63)>>4 for k in range(3)]
    return p
def colours(rec, modern=None):
    """256 x 3 colour per sprite value (pixel value v -> rgb), -1 for transparent/shadow"""
    p=rec_pal(rec); out=np.zeros((256,3),int)
    for v in range(256): out[v]=p[rec[192+v]]
    if modern is not None:
        for i,c in enumerate(modern):
            if rec[192+0x90+i]>=0x80: out[0x90+i]=c
    return out
def shadowv(rec): return {v for v in range(256) if rec[192+v]==SHADOW}
# skater frames: frames that use body colour 0xA5 and are not goalie (goalie uses 0x90.. too). keep all frames with any jersey value
FR={k:v for k,v in D['frames'].items()}
def load_jerseys():
    J=[]
    for s in (0,1):
        for t in range(28):
            if PCN[t] in('ASW','ASE'): continue
            J.append(dict(name=f"95PC {PCN[t]} {'home' if s==0 else 'away'}", src='95pc', team=PCN[t], side=s, rec=RECS[s][t], col=colours(RECS[s][t])))
    seen={}
    for f in sorted(glob.glob(paths.rosters()+'/sets/*/pcjerseys.csv')):
        st=f.split('/')[-2]
        for r in csv.DictReader(open(f)):
            cs=[[int(h[i:i+2],16) for i in (0,2,4)] for h in r['colours'].split()]
            key=tuple(map(tuple,cs))
            if key in seen: continue
            rec=RECS[0 if r['record']=='home' else 1][0]
            seen[key]=1
            J.append(dict(name=f"{r['team']} {r['jersey']}", src='modern:'+st, team=r['team'], side=0 if r['record']=='home' else 1, rec=rec, col=colours(rec, cs)))
    return J
def player_frames():
    out={}
    for k,(f,xo,yo) in FR.items():
        n=((f>=0x90)&(f<0xC0)).sum()
        if n>=10: out[k]=f
    return out
PF=player_frames()
W=np.zeros(256,int)
for f in PF.values():
    u,c=np.unique(f,return_counts=True); W[u]+=c
def snap(c): return np.clip(np.round(np.asarray(c)/36.0),0,7).astype(int)*36
SH={29,30,31}|shadowv(RECS[0][0])|{v for v in range(256) if RECS[0][0][192+v]==0x1C}
CREST=[v for v in range(0xC0,0xFF) if W[v]]
ZONES=[v for v in range(255) if W[v] and v not in SH and v<0xC0]
def lab(rgb):
    c=np.asarray(rgb,float)/255; c=np.where(c>0.04045,((c+0.055)/1.055)**2.4,c/12.92)
    M=np.array([[0.4124,0.3576,0.1805],[0.2126,0.7152,0.0722],[0.0193,0.1192,0.9505]])
    xyz=c@M.T/np.array([0.9505,1.0,1.089])
    f=np.where(xyz>0.008856,np.cbrt(xyz),7.787*xyz+16/116)
    return np.stack([116*f[...,1]-16,500*(f[...,0]-f[...,1]),200*(f[...,1]-f[...,2])],-1)
