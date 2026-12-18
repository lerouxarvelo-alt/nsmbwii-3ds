"""Project map-node matrices from the private world map archives to pixel coordinates."""
from maps import load, routes, get, groups
import json, re, math
from dataclasses import dataclass
from typing import Tuple
from host import CACHE
OUT=CACHE/'out'
OUT.mkdir(parents=True,exist_ok=True)
@dataclass(frozen=True)
class Camera:
 width:int
 height:int
 scale:float
 originX:float
 originY:float
 degrees:float=41
 distance:float=0
 def point(self,xyz):
  x,y,z=xyz
  c,s=math.cos(math.radians(self.degrees)),math.sin(math.radians(self.degrees))
  # A continuous scroll in X. Compress the far shore in depth around
  # the same optical axis used by the terrain and the event renderer.
  k=max(.68,1-(c*z+s*y)/self.distance) if self.distance else 1
  return self.originX+x*self.scale,self.originY+(s*z-c*y)*self.scale/k
 def pixel(self,xyz):
  return [round(v)for v in self.point(xyz)]
CAMERAS={
 1:Camera(1024,256,.3,188,169,28.5,1850),
 2:Camera(512,768,.29,256,704),
 3:Camera(1024,320,.28,24,232),
 4:Camera(512,512,.207,147,476),
 5:Camera(1024,256,.25,70,155),
 6:Camera(512,1024,.250,186,938),
 7:Camera(1024,320,.274,183,269),
 8:Camera(512,1024,.332,161,950),
 9:Camera(400,240,.213,142.49,195)
}
W3B=Camera(1024,320,.29,824,190)
def camera(w,name):
 return W3B if name=='CS_W3b' else CAMERAS[w]
def parts(w,items=None):
 if items is None:items=load('CS_W%d'%w)
 return [(n,o) for g,n,o in items if g.startswith('3DModels')and re.fullmatch('CS_W[1-9][ab]?',n)]
def nodes(m):
 return {name:get(o+112,'12f') for name,o in groups(m,1).items()}
def xyz(mat):
 return mat[3::4]
def meta(w):
 import csv
 cam=CAMERAS[w]
 out=dict(width=cam.width,height=cam.height,points={},landmarks={},parts={})
 csvs=routes()
 items=load('CS_W%d'%w)
 for n,m in parts(w,items):
  cc=camera(w,n)
  d=nodes(m)
  if n=='CS_W8':
   # The 8-7 stop is attached to the fifth rising stone. Its bind matrix
   # is below the lava. Route traversal always targets the raised platform.
   from applyanim import posed
   d['W807']=next(mat for bone,mat in posed(n,m,items).bones.values() if bone=='W807')
  cs=csvs['W%d/point%s.csv'%(w,n[3:])].decode('shift_jis')
  pts={r[1]for r in csv.reader(cs.splitlines()) if len(r)>1}
  keys={k for k in d if re.fullmatch(r'[KWFR][A-Za-z0-9]{3}',k) or k in pts}
  print('Map',n,'nodes',len(keys),'missing official points',sorted(pts-set(d)))
  sub={}
  for k in sorted(d):
   place=cc.pixel(xyz(d[k]))
   if k.startswith('cob'):out['landmarks'][k]=place
   if k not in keys:continue
   idx=k
   if idx in out['points']:idx='b_'+idx
   out['points'][idx]=place
   sub[k]=place
   if k in pts and not (0<=place[0]<cam.width and 0<=place[1]<cam.height):raise ValueError((n,k,place))
  out['parts'][n]=sub
 return out
if __name__=='__main__':
 for w in range(1,10):
  obj=meta(w)
  (OUT/('W%d.json'%w)).write_text(json.dumps(obj,indent=1)+'\n')
