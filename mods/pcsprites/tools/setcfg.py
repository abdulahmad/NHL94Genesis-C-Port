# which roster set the PC sprite data is made for: PCS_SET=93-94 (cartridge teams, stock palettes) or current (league)
import os,struct,json
SET=os.environ.get('PCS_SET','93-94')
import paths; G94=paths.G94
if SET=='93-94':
    TEAMS='ANH BOS BUF CGY CHI DAL DET EDM FLA HFD LA MTL NJ NYI NYR OTW PHI PIT QUE SJ STL TB TOR VAN WSH WPG ASE ASW'.split()
    def stockpal(team,side):
        fn=f'{G94}/Pals/{team}{"h" if side=="home" else "v"}'
        fn=fn+'.pal' if os.path.exists(fn+'.pal') else fn+'94.pal'
        b=open(fn,'rb').read(); return [struct.unpack('>H',b[i*2:i*2+2])[0] for i in range(16)]
else:
    LS=paths.LEAGUE
    TEAMS=[l.split(',')[0] for l in open(LS+'/teams.csv').read().splitlines()[1:] if l.strip()]
    _P=json.load(open(os.environ.get('PCS_LGPAL',paths.work('lgpal.json'))))
    assert len(_P)==len(TEAMS)
    def stockpal(team,side): return list(_P[TEAMS.index(team)][0 if side=='home' else 1])
