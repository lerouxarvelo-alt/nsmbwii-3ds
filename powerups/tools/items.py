"""Build native course pickups using the 3DS item material and local Wii data."""
from gear import w,word,pair
import hashlib,struct
from pathlib import Path
import motion,etc
NAMES=['I_penguin','I_propeller']
ITEMS=['FrostPenguin','FrostPropeller']
SHA=['970ff364d124916f9ecee84656fda7bf3a151b17ca473b59ee6c90c194a13fdd','60d7207c64f22bbfe864a6345e6f5490f7ec6ed337eb8ac5ed542aa51b8d4aff']
FLOWER='34a46c34ca576326ba547e8171ca5fd82f49737f5c2fa00b15e266e85cf82074'
def load(source,i):
 b=(source/'Suits'/(NAMES[i]+'.brres')).read_bytes()
 assert hashlib.sha256(b).hexdigest()==SHA[i]
 w.load(b)
def block(x):return 1-abs(x%2-1)
def make(b,source,i):
 assert hashlib.sha256(b).hexdigest()==FLOWER
 load(source,i)
 model=next(iter(w.idx))
 v=bytearray();d=bytearray()
 for j in range(1+i):
  verts,tris=w.vertices(model,j)
  base=len(v)//36
  for _,p,n,col,uv in verts:
   u,t=uv
   coords=(block(u),min(.992,max(.008,t))) if i else (u*.5,t*.5)
   v.extend(struct.pack('<8f4B',*p,*n,*coords,*col))
  for x,y,z in tris:d.extend(struct.pack('<3H',base+x,base+z,base+y))
 im=w.cmpr('propeller_body')if i else w.rgb5a3('I_penguin_body')
 size=len(im)
 if not i:
  im=[row+row[::-1]for row in im+im[::-1]]
  size*=2
 tex=etc.texture([[im[y*size//64][x*size//128]for x in range(128)]for y in range(64)],1)
 out=bytearray(b[:0x4b80])
 pair(out,0x9a0,0x1403)
 for ref,data in ((0x9ac,d),(0x9e4,v),(0xc78,tex)):
  out.extend(bytes(-len(out)%128))
  pair(out,ref-4,len(data));pair(out,ref,len(out)-ref)
  out.extend(data)
 pair(out,12,len(out));pair(out,0x4b7c,len(out)-0x4b78)
 return out

def write(dst,source):
 with Path(dst).open('w') as f:
  def emit(v):print(v,file=f)
  emit('// Authored idle transform tracks from the supplied item BRRES files.')
  emit('namespace prize { struct Motion {float m[12];};')
  for i in range(2):
   load(source,i)
   if i:
    # Live vertices are now the in-memory stream itself. Always transform
    # the original position + normal, never the last displayed pose.
    mdl=next(iter(w.idx))
    verts,_=w.vertices(mdl,1)
    assert len(w.vertices(mdl,0)[0])==335 and len(verts)==142
    emit('static constexpr float bladeRest[142][6]={')
    for _,p,n,_,_ in verts:
     emit('  {'+','.join('%.9ef'%v for v in (*p,*n))+'},')
    emit('};')
   key='wait2' if i else 'wait'
   c=motion.Clip(w.data[w.idx[key]:],player=False)
   assert c.end==(60 if i else 84)
   for j,joint in enumerate(c.bones):
    ident='blade' if j else 'fly' if i else 'waddle'
    emit('static constexpr Motion '+ident+'[]={')
    for t in range(c.end):
     row=c.at(joint,t)
     rot=motion.matrix(motion.quaternion(row[3:6]))
     m=[]
     for k,r in enumerate(rot):
      m.extend(x*scale for x,scale in zip(r,row[:3]))
      m.append(row[6+k])
     emit('  {'+','.join('%.7ff'%v for v in m)+'},')
    emit('};')
  emit('}')
