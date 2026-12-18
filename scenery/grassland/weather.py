"""Projected cloud banks and the W1 wind rig."""
from . import CLOUD_SIZE, BREEZE
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'routes'))
from patches import rgba_png

def clouds(stem):
    raw=stem.with_name(stem.name+'Cloud.rgba').read_bytes()
    stem.with_name(stem.name+'Cloud.png').write_bytes(rgba_png(*CLOUD_SIZE,raw))

def sheet():
    """Read all 15 original cloud quads. Keep the horizontal wind offset
    separate from each anchored centre, expressed in sixteenths of a pixel."""
    from projection import load,parts,nodes
    from model import Model
    items=load('CS_W1')
    name,source=parts(1,items)[0]
    origin=nodes(source)['cloud'][3]
    m=Model(source)
    result=[]
    for mid,poly,bone,xlu in m.calls():
        if m.material(mid)[0]!='mtCloud':continue
        v,tri=m.transformed(poly)
        if len(v)%4 or len(tri)*2!=len(v):raise ValueError("Invalid World 1 clouds")
        for i in range(0,len(v),4):
            x,y,z=zip(*(vertex[0] for vertex in v[i:i+4]))
            mean=lambda a:sum(a)*.25
            scale=1./(1.-(.8859*mean(z)+.46384*mean(y))/2245.)
            base=188.+.3*(mean(x)-origin)
            def top(j):
                sy=.46384*z[j]-.8859*y[j]
                k=1.-(.8859*z[j]+.46384*y[j])/2245.
                return 169.+.296*((sy+83.77)/k-83.77)
            row=[top(j) for j in range(4)]
            result.append([round(16*base),round(16*mean(row)),round(1024*scale),
                           round(.3*scale*(max(x)-min(x))),round(max(row)-min(row))])
    if len(result)!=BREEZE:raise ValueError('Unexpected amount of W1 cloud geometry')
    return sorted(result,key=lambda item:item[2])
