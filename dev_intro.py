from pathlib import Path
import os,sys,math,struct,collections
from struct import pack,unpack_from
ROOT=Path(__file__).resolve().parent if '__file__' in globals() else Path.cwd()
ROOT=ROOT if (ROOT/'modules').is_dir() else ROOT.parent.parent
sys.path[:0]=[str(ROOT/n) for n in ('scenery','course','sprites','powerups/tools')]
import model,render,wii,wii_mesh as mesh,motion
from bosses.build import Skeleton
SRC=Path(os.environ['NSMBW_MOVIE'])
def opened(p):
    raw=wii.load_wii(p)['g3d/model.brres']
    mesh.load(raw)
    return raw,list(mesh.brres(raw))

for p in sorted(SRC.glob('*.arc')):
    if p.stem.startswith('movie'):continue
    raw,b=opened(p)
    a={n:o for g,n,o in b if raw[o:o+4]==b'MDL0'}
    cs={n:off for g,n,off in b if raw[off:off+4]==b'CHR0' and n.startswith('000_')}
    if not cs: continue
    for n,off in cs.items():
        try:
            clip=motion.Clip(raw[off:],player=False,limit=10000)
            tag=n[7:].rstrip('01') if 'KDB' in n else n[7:]
            if tag not in a and len(a)==1:tag=next(iter(a))
            sk=Skeleton(raw,a[tag])
            m=model.Model(a[tag])
            tex=[];allverts=0;tris=0
            for mat,poly,bone,xlu in m.calls():
                vs,tr=m.shape(poly)
                allverts+=len(vs);tris+=len(tr)
                matname,t=m.material(mat)
                tex.append((matname,[q[0] for q in t]))
            mats=sk.pose(clip,0)
            row=sk.joints[0]
            print(n,tag,len(m.bones),len(sk.weights),len(tex),allverts,tris,row[0],','.join('%.1f'%r[3] for r in mats[row[1]]))
            if p.stem in ('DEMO_field_op','MB','KDB','peach','Cake'):
                print(' ',tex[:22])
        except Exception as err:
            print('ERROR',n,type(err).__name__,str(err)[:128])
