"""Export the locally supplied map geometry and render 3DS-ready overhead maps."""
from projection import OUT, CAMERAS, W3B, camera, nodes
from maps import ROOT, SOURCE, load, mesh, u, get
import sys, re, math
import grassland
from model import Model,ID,multiply
from applyanim import posed
from pose import trs
import subprocess,zlib,os
from struct import pack
from enum import IntEnum
from host import compile_cpp, TMP, CACHE
TMP.mkdir(parents=True,exist_ok=True)
# Draw the animated vessel from the packed player texture when enabled.
# Separate cache names keep a previously baked ship out of dynamic maps.
def dynamic_ship(world):
 return world in (4,6,8) and os.environ.get('TWIN_MAP_PROPS') == '1'

def scene_file(world,variant=''):
 suffix = '-props' if dynamic_ship(world) else ''
 if grassland.active(world):suffix+='-meadow'
 return TMP / f'W{world}{variant}{suffix}-v4.scene'

def raster():
 return compile_cpp(ROOT/'raster.cpp',ROOT/'grassland/light.inc')
def png(out,width,height,rgb):
 def chunk(t,b):return pack('>I',len(b))+t+b+pack('>I',zlib.crc32(t+b))
 assert len(rgb)==width*height*3
 z=zlib.compress(b''.join(b'\0'+rgb[j*3*width:(j+1)*3*width]for j in range(height)),6)
 out.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',pack('>IIBBBBB',width,height,8,2,0,0,0))+chunk(b'IDAT',z)+chunk(b'IEND',b''))
# The loader supplies these map actors independently of the main model.
# A pipe starts at its authored socket and ends at a named path control point.
PIPE_ENDS = {
 'DokanRoute00':'K174','DokanRoute01':'K042','DokanRoute02':'K04b',
 'DokanRoute03':'K093','DokanRoute05':'K094',
}
SAND_TOPS = {'sandpillar1':'F112','sandpillar2':'F113'}
ATMOSPHERE, DETAIL, SAND_SPRAY, FIRE_JET = (1<<i for i in range(27,31))

# On-disk identifiers shared with raster.cpp. Star, Carpet and Arch are
# assigned by the rasterizer after depth testing.
Surface=IntEnum('Surface',
 'Matte Hill Grass Dune Mushroom Metal Stone Leaf Cliff Bloom Trail Pyramid '
 'Star Carpet Arch Snow Beach Pipe Sky Pine Vista Snowcap CloudBank CloudSheet Orchard Hedge Rail CutBank Paving Enamel Fruit Unmarked Unlit',start=0)

def surface(name,tex):
 """Raster material selector. Use source names so archive order stays irrelevant."""
 low=name.lower()
 if low.startswith('mtyama'):return Surface.Hill
 if low in ('mtgrass','mtgrassa'):return Surface.Grass
 if low in ('mtdesert','mtgroundsand'):return Surface.Dune
 if low.startswith(('mtkinoko','mtkonoko')):return Surface.Mushroom
 if low in ('mtdokan','mttoridemetal','mtcannonmetal','mtcastle_door','mtpeachcastle_door'):return Surface.Metal
 if low.startswith(('mtpeachcastle','mtcastle','mttoride','mtghost','mtcannon')):return Surface.Stone
 if low in ('mtkusa','mtkusafruits','mttree_ha','mtyashia','mtkusa_cap','mttreea'):return Surface.Leaf
 if low in ('mtgake','mtgakefar','mtcliff','mtgakerim','mtgakesand','mtgakenormaledge'):return Surface.Cliff
 if low.startswith(('mtflower','mtfruit')):return Surface.Bloom
 if tex and 'road' in tex[0].lower():return Surface.Trail
 if low=='mtpyramid':return Surface.Pyramid
 if low in ('mtsnow','mtgroundwhite','mtsakusnow'):return Surface.Snow
 if low in ('mtsanda','mtsandb','mtsand'):return Surface.Beach
 if low=='mtdokanroute':return Surface.Pipe
 if low.startswith(('mtcloud','mtkumo')) and low!='mtcloudw7':return Surface.Sky
 if low in ('mttreegreen','mttreepurple','mttreeblue','mttree_miki','mtkusamuraa','mtbushheavy','mtbushlight'):return Surface.Pine
 if low in ('mt_wallback','mtbackground'):return Surface.Vista
 if low in ('mtsnowcap','mtsnowcaptop'):return Surface.Snowcap
 return Surface.Matte

def landmarks(world, cam, points):
 """Yield (archive, camera, transform, pipe length) for each static landmark."""
 for key,mat in points.items():
  if key.startswith('cob'):
   yield re.sub(r'\d+$','',key),cam,mat,None
  elif world==2 and key.startswith('sandpillar'):
   # The pillar's effect node is 210 units above its root in the upright pose.
   # Scale the two traversable pillars to the authored jump landings.
   if key in SAND_TOPS:
    height=points[SAND_TOPS[key]][7]-mat[7]
    mat=multiply(mat,trs((1,height/210,1,0,0,0,0,0,0)))
   yield 'cobSandpillar',cam,mat,None
  elif world==8 and key.startswith('hashira'):
   yield 'cobfirepillar',cam,mat,None
  elif world==6 and key in PIPE_ENDS:
   target=points[PIPE_ENDS[key]]
   dx,dz=target[3]-mat[3],target[11]-mat[11]
   turn=math.degrees(math.atan2(-dz,dx))
   mat=multiply(mat,trs((1,1,1,0,turn,0,0,0,0)))
   yield 'cobDokanRoute',cam,mat,math.hypot(dx,dz)

def extend_pipe(model, length):
 # The movable end joint keeps the pipe lip circular as the barrel extends.
 index=next(k for k,(name,_) in model.bones.items() if name=='joint2')
 model.bones[index]='joint2',trs((1,1,1,0,0,0,length,0,0))

def door_tint(model):
 # The metallic door uses a 16x16 reflection intensity map. Its RGB bias is
 # in the TEV register pair E2/E3, immediately after the first 32 bytes of
 # the material display list. Without it the closed door renders black.
 for name,offset in Model(model).group[8]:
  if name not in ('mtPeachCastle_Door','mtCastle_Door'):continue
  p = offset + u(mesh.data,offset+60) + 32
  if get(p,'H')[0]!=0x61e2 or get(p+5,'H')[0]!=0x61e3:
   raise ValueError('Unexpected map door TEV setup')
  return u(mesh.data,p+1)&255,(u(mesh.data,p+6)>>12)&255,u(mesh.data,p+6)&255
 raise ValueError('Map castle is missing its door material')


def door_map(sample,tint):
 from struct import unpack_from,pack_into
 w,h,fmt,n=unpack_from('<4I',sample)
 if (w,h,fmt,n)!=(16,16,4,512):
  raise ValueError('Expected RGB565 castle door reflection')
 out=bytearray(sample)
 for i in range(24,24+n,2):
  value=unpack_from('>H',sample,i)[0]
  r=min(31,(value>>11)+round(tint[0]*31/255))
  g=min(63,((value>>5)&63)+round(tint[1]*63/255))
  b=min(31,(value&31)+round(tint[2]*31/255))
  pack_into('>H',out,i,(r<<11)|(g<<5)|b)
 return bytes(out)


class Scene:
 def __init__(self,w,variant=''):
  self.variant=variant
  self.island=None
  self.pulse=(0.,0.)
  self.w=w;self.tex={};self.calls=[];self.ntris=0
 def textures(self,items,arc):
  d=mesh.data
  pals={n:p for g,n,p in items if g.startswith('Palettes')}
  for g,n,p in items:
   if not g.startswith('Textures'):continue
   ww,hh,fmt=get(p+28,'HHI')
   start=p+u(d,p+16);raw=d[start:p+u(d,p+4)]
   pal=b'';kind=0
   if n in pals:
    q=pals[n];kind=u(d,q+24)
    st=q+u(d,q+16);pal=d[st:q+u(d,q+4)]
   self.tex[arc,n]=pack('<6I',ww,hh,fmt,len(raw),kind,len(pal))+raw+pal
   if self.w==1 and n=='door_env' and arc in ('cobPeachCastle','cobCastle'):
    model=next(idx for g0,n0,idx in items if g0.startswith('3D') and n0==arc)
    self.tex[arc,n]=door_map(self.tex[arc,n],door_tint(model))
 def material(self,m,tex,xlu):
  flags=1 if xlu else 0
  low=m.lower()
  if 'courseobj' in low or 'lambert' in low:return
  if 'kage' in low:flags|=2
  if low in ('mtwater','mtyogan_neo','mtdoku'):flags|=4
  if 'water_nami' in low:flags|=8
  if low in ('mtcloudw7','mtcloud') and self.w in (6,7):flags|=256
  if low=='mtyogan_neo':flags|=512
  if low=='mtdoku':flags|=1024
  if low.startswith('mtfa0') and self.w==2:flags|=2048
  if tex and tex[0][0].startswith('ice_'):flags|=4096
  if low=='mtrockwallb' or self.w==8 and low=='mtw8_cliff':flags|=8192
  if low=='mtredcarpet':flags|=16384
  if low=='mtfuti' and self.w==9:flags|=32768
  if low=='mtcloud' and self.w==6:flags|=65536
  if low in ('mtclouda','mtcloudb')and self.w==4:flags|=131072
  if low.startswith(('mtrw','mtrf')) or 'road' in low or 'route' in low:flags|=16
  if 'moya' in low or 'fog' in low:return
  if self.variant=='off':
   if low in ('mtonredblock','mtonwireframe','mtoffredblock'):return
  elif 'offred' in low or 'offwire' in low:return
  if low in ('mtcloud','mtcloudfar'):
   if self.w==1:flags|=ATMOSPHERE
   elif self.w not in (6,7):return
  if low in ('mtsky','mtskyhigh','w1_sky','mtskya','mtskyb','mtsora'):return
  if low=='mtwater' and self.w==8:return
  if low=='mtaurora':flags|=DETAIL|1
  if low.startswith('mat_cobsandpillar'):flags|=SAND_SPRAY
  if low.startswith('mat_firepillar'):flags|=FIRE_JET|DETAIL
  if low.startswith('mtkumo'):
   if self.w==8:flags|=ATMOSPHERE|1
   else:return
  if self.w==5 and low=='mttree_ha':flags|=ATMOSPHERE
  if low=='mtwater' and self.w in (1,4,6):flags|=DETAIL
  if self.w==6 and low=='mtmountainnear':flags|=4194304
  if self.w==7 and low.startswith('mtbg'):flags|=8388608
  if self.w==9 and low=='mtyuka':flags|=16777216
  if self.w==4 and low=='mtsanda':flags|=33554432
  if low=='mttreea'and self.w==4:flags|=262144
  if low=='mtgakeice'and self.w==3:flags|=524288
  if self.w==6 and low in ('mtground','mtgakenormalside','mtdokan','mtdokanblock','mtmountainnear','mtgakenormaledge','mtcliff','mtgakewhiteedge','mtgakewhiteside','mtgroundwhite','mtkaigan'):flags|=1048576
  if self.w==2 and low in ('mtsandtide','mtfa00','mtfa01','mtfa02','mtfa03','mtfa04','mtfa05'):flags|=2097152
  if not tex or tex[0][0].startswith('lm_'):return None,0,flags
  idx=1 if tex[0][0].lower().startswith('texmask') and len(tex)>1 else 0
  if low=='mtyogan_neo':idx=2
  if 'water_nami'in low:idx=next((k for k,q in enumerate(tex)if 'nami' in q[0]),0)
  return tex[idx],idx,flags
 def add_model(self,m,arc,cam,outer=ID):
  for mid,poly,bone,xlu in m.calls():
   name,t=m.material(mid)
   info=self.material(name,t,xlu)
   if not info:continue
   tex,index,flags=info
   if tex:
    tx,ws,wt=tex
    texture=(arc,tx)
    if texture not in self.tex:
     print('missing',texture);continue
   else:texture=None;ws=wt=0
   if arc.startswith('cob'):flags|=32
   if arc.startswith('cobKinoko') and self.w==7:flags|=67108864
   if self.w==3:flags|=64 if cam==W3B else 128
   v,tri=m.transformed(poly,outer)
   if not tri:continue
   rest=None
   if self.island and arc=='CS_W1':
    rest=self.island.surface(name,m,poly,v)
    if hasattr(self,'open_road'):rest=self.island.waiting(name,self.open_road,v) or rest
    if rest in ('Unmarked','Unlit'):flags|=1
   verts=b''.join(pack('<8f4B',*pos,*nrm,*(uv1 if index==1 or flags&512 else uv),*color)for pos,nrm,color,uv,uv1 in v)
   idx=b''.join(pack('<3I',*i)for i in tri)
   material=Surface[rest] if rest else surface(name,tex)
   body=pack('<5I4f',ws,wt,flags|(1<<31),len(v),len(tri),cam.scale,cam.originX,cam.originY,cam.degrees)
   body+=pack('<I',material)
   if flags&DETAIL:
    detail={8:'wmy_cobgradation02',9:'W9_rainbow'}.get(self.w,'water01')
    body+=pack('<I',list(self.tex).index((arc,detail)))
   self.calls.append((texture,body+verts+idx,name))
   self.ntris+=len(tri)
 def pose(self,name,offset,items):
  return posed(name,offset,items,self.variant)
 def run(self):
  w=self.w
  if grassland.active(w):self.island=grassland.Island(self.pulse)
  arc='CS_W%d'%w;items=load(arc)
  self.textures(items,arc)
  anchors=[];moves={}
  for g,n,m in items:
   if not g.startswith('3D'):continue
   cc=camera(w,n)
   # The three overlapping states are mutually exclusive route blockers.
   if n=='CS_W5_Ibara':continue
   obj=self.pose(n,m,items)
   if n=='CS_W7':moves={k:mat for k,mat in obj.bones.values() if k.startswith('MoveCloud')}
   self.add_model(obj,arc,cc,moves.get(n[6:],ID))
   anchors.extend(landmarks(w,cc,nodes(m)))
  if w==4:
   palm='CS_W4_Palm';items=load(palm);self.textures(items,palm)
   for g,n,m in items:
    if g.startswith('3D'):self.add_model(posed(n,m,items),palm,CAMERAS[w])
  for arc,cc,mat,extension in anchors:
   if self.island:mat=self.island.place(arc,mat)
   if arc=='cobKoopaShip':
    if dynamic_ship(w):continue
    # Ship anchors carry the in-game 90-degree turn as a name suffix.
    mat=multiply(mat,(0,0,1,0,0,1,0,35,-1,0,0,0))
   if not (SOURCE/(arc+'.arc')).exists():continue
   items=load(arc);self.textures(items,arc)
   for g,n,m in items:
    if not g.startswith('3D') or n.endswith('_SV'):continue
    model=posed(n,m,items)
    if extension is not None:extend_pipe(model,extension)
    self.add_model(model,arc,cc,mat)
  textures={q:i for i,q in enumerate(self.tex)}
  c=CAMERAS[w]
  prefix=pack('<5I',w,c.width,c.height,len(textures),len(self.calls))
  extra={1:'W2Sky',2:'W2SandTide',3:'B_yuki_moya',4:'W3a_water01',6:'W6Cloud',8:'B_koopa_out_kumo',9:'W9_Universe'}
  sky=textures.get(('CS_W%d'%w,extra.get(w,'')),-1)
  # Pack the optional perspective distance or second sky sampler above
  # the base index. Other regions continue to use the old scene records.
  if w==1:sky|=round(c.distance)<<16
  if self.island:sky|=1<<30
  if w==9:sky|=(textures['CS_W9','W9_MoyaB']+1)<<16
  body=bytearray(prefix+pack('<i',sky))
  for v in self.tex.values():body.extend(v)
  for k,d,n in self.calls:
   body.extend(pack('<i',textures.get(k,-1))+d)
  p=scene_file(w,self.variant)
  p.write_bytes(body)
  print('W%d packed %d triangles, %d textures, %d bytes'%(w,self.ntris,len(textures),len(body)),flush=True)
  return p

def render_plate(scene,cam,stem):
 """Return the standard RGB plate, write 2x color and motion/depth sidecars."""
 stem.parent.mkdir(parents=True,exist_ok=True)
 raw=subprocess.check_output([str(raster()),str(scene),str(stem)])
 if cam==CAMERAS[1] and grassland.active(1):
  sky=stem.with_name(stem.name+'Sky')
  png(sky.with_suffix('.png'),*grassland.SKY_SIZE,sky.with_suffix('.rgb').read_bytes())
  from grassland import weather
  weather.clouds(stem)
 cut=cam.width*cam.height*3
 png(stem.with_name(stem.name+'@2x.png'),cam.width*2,cam.height*2,raw[cut:])
 return raw[:cut]

def run(w,cached=False):
 p=scene_file(w);c=CAMERAS[w]
 if not cached or not p.exists():p=Scene(w).run()
 if w==1 and os.environ.get('TWIN_HINT_THEATER')=='1':
  from peach import badge
  badge(OUT/'Peach.png')
 if w==1 and os.environ.get('TWIN_MAP_ARRIVAL')=='1':
  from arrival.arrival_art import bake
  bake(OUT)
 stem=OUT/f'W{w}'
 png(stem.with_suffix('.png'),c.width,c.height,render_plate(p,c,stem))
if __name__=='__main__':
 cache='--cached' in sys.argv
 ids=[int(v)for v in sys.argv[1:]if v.isdigit()]
 for w in ids or range(1,10):
  if '--pack' in sys.argv:Scene(w).run()
  else:run(w,cache)
