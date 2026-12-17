"""Abdul's method: each jersey defined FLAT, one colour per part of its super template, then shaded by his rule
(generateJerseyPalette.js: light +36 / dark -36 on the colour's non-zero channels, moved inward at the ends)"""
import sub
from sub import *
sys_path=None
import sys
from flat import shades as rule_shades
SHI={'light':0,'medium':1,'dark':2}
def labels(j):
    """zone -> (part, shade 0/1/2) in the jersey's super template"""
    out={}
    for p,zs in j['lay'].items():
        base=p.split('.')[0]; idx,sh=d['M'][base]
        lab_={i:SHI[s] for i,s in zip(idx,sh)}
        for v in zs: out[v]=(p,lab_.get(v,1))
    return out
def flatdef(j):
    lb=labels(j); fd={}
    for p,zs in j['lay'].items():
        zs=[v for v in zs if W[v]]
        med=[v for v in zs if lb[v][1]==1]
        m=max(med or zs,key=lambda v:W[v])
        fd[p]=g3(j['col'][m])
    return fd,lb
def gcols(j):
    fd,lb=flatdef(j); c={}
    nsh={p:len({lb[v][1] for v in zs}) for p,zs in j['lay'].items()}
    for v in ZZ:
        p,s=lb[v]; sh=rule_shades(fd[p],3); c[v]=tuple(sh[s])
    for k,v in FIXV.items(): c[k]=g3(j['col'][v])
    c['K']=(0,0,0); return c
sub.gcols=gcols
