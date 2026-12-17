"""The league's own cartridge jersey palettes (home, away) of every team, for PCS_SET=current: read from a romleague
output folder (league.inc + league.bin, the expansion mod's LEAGUE_DIR; league.bin starts at $100000): LgTeamList ->
team record -> Palettedata. Writes PCS_WORK/lgpal.json (setcfg.py reads it as PCS_LGPAL).
  python3 lgpal.py LEAGUE_DIR"""
import paths
import struct,re,sys,json,os
def lg(inc):
    d={}
    for l in open(inc):
        m=re.match(r'(\w+)\s+equ\s+\$?([0-9A-Fa-f]+)',l)
        if m: d[m.group(1)]=int(m.group(2),16) if '$' in l else int(m.group(2))
    return d
def pals(dirn):
    L=lg(os.path.join(dirn,'league.inc')); b=bytes(0x100000)+open(os.path.join(dirn,'league.bin'),'rb').read(); out=[]
    for t in range(L['LgTeams']):
        a=struct.unpack('>I',b[L['LgTeamList']+t*4:][:4])[0]; o=struct.unpack('>H',b[a+2:a+4])[0]
        p=a+o; out.append([[struct.unpack('>H',b[p+s*32+i*2:][:2])[0] for i in range(16)] for s in (0,1)])
    return out
if __name__=='__main__':
    P=pals(sys.argv[1]); print(len(P),'teams')
    json.dump(P,open(paths.work('lgpal.json'),'w'))
