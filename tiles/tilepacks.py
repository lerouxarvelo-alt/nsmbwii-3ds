"""Bake user-supplied Wii Stage/Texture tiles as separate native Gold Unit archives."""
from pathlib import Path
from functools import lru_cache
from struct import pack as P,unpack_from as U,pack_into as W
import zlib,subprocess,os,hashlib,sys

import shlex
import shutil

ROOT = Path(__file__).resolve().parent
OUTPUT = Path(os.environ.get("NSMB_DUAL_OUT", ROOT.parent)) / "tiles"
SOURCE = Path(os.environ.get("NSMBW_STAGE", ROOT.parent / "private" / "Stage")) / "Texture"
GOLD = Path(os.environ.get("NSMB2_ROMFS", ROOT.parent / "native")) / "Unit"
sys.path.insert(0, str(ROOT.parent))
sys.path.insert(0, str(ROOT.parent / "course"))
from wii import load_wii

# Use separate, short file names. Slots 1,2,3 are M_,S1_,S2_ in Gold.
def names():
 return {p.stem:('M_','S1_','S2_')[int(p.stem[2])-1]+'WC%02d'%j
         for j,p in enumerate(sorted(SOURCE.glob('Pa[123]_*.arc')))}
NAMES=names()

def lz11(b):
 if b[0]!=0x11:raise ValueError('Expected Wii LZ11 texture')
 size=int.from_bytes(b[1:4],'little')
 if size!=524288:raise ValueError('Unexpected Wii tile dimensions')
 out=bytearray();p=4
 while len(out)<size:
  flags=b[p];p+=1
  for i in range(8):
   if len(out)>=size:break
   if flags&(128>>i):
    code=b[p]>>4
    if code==0:n=((b[p]&15)<<4)+(b[p+1]>>4)+17;p+=1
    elif code==1:n=((b[p]&15)<<12)+(b[p+1]<<4)+(b[p+2]>>4)+273;p+=2
    else:n=code+1
    d=((b[p]&15)<<8)+b[p+1]+1;p+=2
    if len(out)<d:raise ValueError('Bad LZ11 distance')
    if n>=d:out+=(out[-d:]*((n+d-1)//d))[:n]
    else:out+=out[-d:n-d]
   else:out.append(b[p]);p+=1
 if len(out)!=size:raise ValueError('Bad tile size')
 return out

@lru_cache(None)
def load(n):
    archive = load_wii(SOURCE / (n + ".arc"))
    result = {k.rsplit("/", 1)[-1]: value for k, value in archive.items()}
    if len(result) != len(archive):
        raise ValueError("Ambiguous texture members in " + n)
    return result


def sarc(files):
 # Gold uses LE archives and a hash-sorted file table. Keep the texture
 # payload and image offset 128-byte aligned.
 def hashname(n):
  h=0
  for c in n.encode('ascii'):h=(h*101+c)&0xffffffff
  return h
 def pad(b,m):b.extend(bytes(-len(b)%m))
 fat=bytearray(P('<4sHHI',b'SFAT',12,len(files),101))
 fn=bytearray(P('<4sI',b'SFNT',8))
 data=bytearray()
 for name,stream in sorted(files.items(),key=lambda kv:hashname(kv[0])):
  pad(fn,4);pad(data,128 if name.endswith('.ctpk')else 16)
  fat+=P('<4I',hashname(name),0x1000000+(len(fn)-8)//4,len(data),len(data)+len(stream))
  fn+=name.encode('ascii')+b'\0'
  data.extend(stream)
 h=bytearray(P('<4sHHIII',b'SARC',20,0xfeff,0,0,0x100))+fat+fn
 pad(h,128);W('<II',h,8,len(h)+len(data),len(h))
 return bytes(h+data)

def ctpk(n,art):
 if len(art)!=512*512:raise ValueError('ETC1A4 dimensions')
 name=(n+'.tga').encode('ascii')
 pos=(68+len(name)+4)&~3
 h=bytearray(128)
 W('<4sHH4I',h,0,b'CTPK',1,1,128,len(art),pos,pos+8)
 W('<4I2H4B3I',h,32,68,len(art),0,13,512,512,1,2,0,0,16,0x4fe33367,len(art))
 h[68:68+len(name)]=name
 W('<III',h,pos,zlib.crc32(name),0,0x0501010d)
 return h+art

@lru_cache(None)
def baker():
    cache = OUTPUT / "cache"
    cache.mkdir(exist_ok=True, parents=True)
    exe = cache / ("bake.exe" if os.name == "nt" else "bake")
    src = ROOT / "bake.cpp"
    if not exe.exists() or exe.stat().st_mtime < src.stat().st_mtime:
        tmp = exe.with_name(f"bake-{os.getpid()}{exe.suffix}")
        flags = compiler() + ["-std=c++17", "-O3", "-o", str(tmp), str(src)]
        subprocess.run(flags, check=True, env={**os.environ, "TMPDIR": str(cache)})
        tmp.replace(exe)
    return exe


def compiler():
    flags = shlex.split(os.environ.get("CXX", "clang++" if shutil.which("clang++") else "c++"))
    if sys.platform == "darwin" and os.environ.get("SDKROOT"):
        flags.extend(["-isysroot", os.environ["SDKROOT"]])
    return flags


@lru_cache(None)
def texture(n):
 raw=load(n)[n+'_tex.bin.LZ']
 cache=OUTPUT/'cache'
 cache.mkdir(exist_ok=True,parents=True)
 # These animation placeholders are opaque on disc. Wii swaps them out at
 # runtime. Strip the exact neutral matte only in the flower and grass cells.
 keyed=n in ('Pa1_nohara','Pa1_nohara2','Pa1_daishizen')
 key=hashlib.sha256((ROOT/'bake.cpp').read_bytes()+raw+(b'flower2' if keyed else b'')).hexdigest()[:20]
 path=cache/(n+'-'+key+'.etc')
 if path.exists()and path.stat().st_size==262144:return path.read_bytes()
 rgb=lz11(raw)
 if keyed:
  # Smaller flowers are premultiplied against a near-black fill. Estimate
  # coverage from the brightest channel, then restore the straight RGB.
  for k in (176,177,178):
   for row in range(8):
    pos=((k//32*8+row)*256+k%32*8)*32
    for offset in range(pos,pos+256,2):
     v=U('>H',rgb,offset)[0]
     r,g,b=(v>>j&31 for j in (10,5,0))
     peak=max(r,g,b)
     if peak<=5:
      W('>H',rgb,offset,0)
     elif peak<23:
      alpha=max(1,min(7,round(7*peak/(20 if g>2*max(r,b) else 27))))
      normalize=lambda c:min(15,round(c*105/(31*alpha)))
      W('>H',rgb,offset,(alpha<<12)|(normalize(r)<<8)|(normalize(g)<<4)|normalize(b))
  for k in (160,161,162,163,164,192,193,194):
   for row in range(8):
    pos=((k//32*8+row)*256+k%32*8)*32
    for offset in range(pos,pos+256,2):
     if rgb[offset]==0xb5 and rgb[offset+1]==0xad:rgb[offset]=rgb[offset+1]=0
 data=subprocess.run([str(baker())],input=rgb,stdout=subprocess.PIPE,check=True).stdout
 if len(data)!=262144:raise ValueError('Invalid ETC1A4 result')
 tmp=cache/(path.name+'.tmp'+str(os.getpid()));tmp.write_bytes(data);tmp.replace(path)
 return data

def copy_cell(dst,i,src,j):
 # 24x24 cell, three rows of three native 8x8 macrotiles.
 for k in range(3):
  dx=((i//21*3+k)*64+i%21*3)*64; sx=((j//21*3+k)*64+j%21*3)*64
  dst[dx:dx+192]=src[sx:sx+192]

def behavior(f,p):
 # Gold BgUnitCode: type/info/option (word 1), hit/slide/surface/depth (word 2).
 a,b=p>>16,p&0xffff
 mat={1:1,2:2,3:3,10:10,11:8,12:4,13:5,14:6,15:7}.get(a,0)<<8
 if f==0:
  if 1<=b<=32:return 1|((b-1)<<16),0x2000000
  if b==34:return 1|(32<<16),0x2000000
  if b==56:return 22,0
  if b==57:return 22,0
  if b==59:return 21,1
  return 0,0x2000000
 if f==1:
  if a==4:return 17|((b&3)<<16),1
  if a==5:return 17|((b&1)<<16),1
  return 0,mat|1
 if f==0x8000:
  if a==3:return 13|(4<<16),0x301
  return 0,mat|2
 if f in (0x20,0x40,0x8020):
  # Wii 0x0A is a flat under-slope filler, not an inclined surface.
  if b==10:return (0,0)if f==0x8020 else (0,1)
  return (12 if f==0x40 else 11)|(b<<16),(1 if f==0x40 else (0x22 if f==0x8020 else mat|1))
 if f==0x400:return 14|((b+1 if 2<=b<=10 else 1)<<16),0
 if f==0x800:return 8|({3:4,7:5,11:7}.get(b,4)<<16),0
 if f in (0x1001,0x1000):
  t={0:3,1:4,2:5,3:6,4:2,5:1,6:0}.get(b,5)
  return 15|(t<<16),1
 if f==0x80000:return 20,1
 if f==0x80400:return 14|(1<<16),0
 if f==0x2000001:return 0,0x101
 if f==0x100001:return 34,1
 return 0,0

EXTRAS=(2,3,*range(4,16),56,95)
def extra_id(n,i):
 return 0x1000+len(load(n)[n+'_hd.bin'])//4+EXTRAS.index(i)

def lava_id(n,surface=True):
 return extra_id(n,EXTRAS[-1])+1+int(not surface)
def ice_id(n):
 return lava_id(n)+2
def ice_cube_id(n):
 if not n.startswith('Pa1_'):raise ValueError(n)
 return shared_id(n,55)+1+2*int(n in ('Pa1_setsugen','Pa1_korichika'))
def command_id(n):return ice_cube_id(n)+1
def pow_id(n):return ice_cube_id(n)+2
def switch_id(n,active):
 if n not in ('Pa1_setsugen','Pa1_korichika'):raise ValueError(n)
 return shared_id(n,55)+1+int(active)
# The Wii slot-zero archive selects the silver, dark and one-way colours.
# Keep existing shared objects at their original IDs, then append two
# triplets after all optional item commands. The same terrain archive can
# appear with several slot-zero themes in different areas.
SHARED_THEMES = ('Pa0_jyotyu_chika', 'Pa0_jyotyu_yougan')
SHARED_CELLS = (54, 56, 57)
SHARED_START = 308

def shared_id(n,i,common=None):
 if i not in (53,54,55):raise ValueError(i)
 if common in SHARED_THEMES and os.getenv('TWIN_TILE_VARIANTS')=='1':
  start=command_id(n)+1+int(os.getenv('TWIN_POW_BLOCKS')=='1')
  return start+3*SHARED_THEMES.index(common)+i-53
 return ice_id(n)+1+i-53
@lru_cache(None)
def lava_art():
 # Small bounded lava pools use damage tiles. No area-wide plane is added.
 # A seamless two-tile wave and body, baked with the regular ETC encoder.
 from math import sin,cos,pi
 rgb=bytearray(524288)
 for cell in range(3):
  for j in range(24):
   for i in range(24):
    x=(24*cell+i)*pi/24
    y=j
    h=j-1.25-0.89*sin(2*x)-0.64*cos(3*x) if cell<2 else j+22
    if h<0:continue
    wobble=sin(x*2+.8*y)+cos(4*x-.55*y)+sin(x*7+.22*y)
    red=253 if h<9 else 224+14*wobble
    green=251 if h<1.7 else (183+18*wobble if h<5 else 43+85*max(0,13-h)/8+17*wobble)
    blue=176 if h<1.7 else (26 if h<5 else 6+3*wobble)
    q=lambda v:max(0,min(31,round(v*31/255)))
    c=32768|q(red)<<10|q(green)<<5|q(blue)
    x0=cell*32+i+4;y0=j+4
    W('>H',rgb,2*((y0//4*256+x0//4)*16+(y0%4)*4+x0%4),c)
 return subprocess.run([str(baker())],input=rgb,stdout=subprocess.PIPE,check=True).stdout

def clear_cell(art,k):
 # A private collision cell. All visible geometry comes from its own
 # model and animation files. Do not bind a tile from another object.
 for j in range(3):
  start=((k//21*3+j)*64+k%21*3)*64
  art[start:start+192]=bytes(192)

def make(n):
 native=NAMES[n]
 slot=int(n[2])
 d=load(n)
 art=bytearray(texture(n))
 obj=bytearray();hd=bytearray();chk=bytearray(441*8)
 flags=d['d_bgchk_'+n+'.bin']
 if len(flags)!=2048:raise ValueError(n+' invalid collision table')
 for k in range(256):
  f,p=U('>II',flags,8*k)
  W('<II',chk,k*8,*behavior(f,p))
 def add(source,i,special=False):
  spec=load(source)
  ptr,w,h=U('>HBB',spec[source+'_hd.bin'],4*i)
  raw=spec[source+'.bin']
  hd.extend(P('<HBBH',len(obj),w,h,0))
  while True:
   c=raw[ptr];ptr+=1;obj.append(c)
   if c==0xff:break
   if c>=0x80:continue
   value=U('<H',raw,ptr)[0];ptr+=2
   if not special:
    if value and value>>8!=slot:raise ValueError(f'{n} unexpected cross-reference {value}')
    t=(value&255)|((value&0xff00)<<1)
   else:
    if value==1:t=1
    else:
     t=256+value if value<48 else 320+((value-176)//16)*2+value%16
     f,p=U('>II',spec['d_bgchk_'+source+'.bin'],8*value)
     W('<II',chk,t*8,*behavior(f,p))
     if i in (56,95):copy_cell(art,t,texture(source),value)
     t|=512
   obj.extend(P('<H',t))
 for i in range(len(d[n+'_hd.bin'])//4):add(n,i)
 if slot==1:
  for i in EXTRAS:add('Pa0_jyotyu',i,True)
  def custom(rows):
   hd.extend(P('<HBBH',len(obj),len(rows[0]),len(rows),0))
   for row in rows:
    for flag,cell in row:obj.extend(P('<BH',flag,512+cell))
    obj.append(254)
   obj.append(255)
  for j in range(3):
   copy_cell(art,350+j,lava_art(),j)
   W('<II',chk,8*(350+j),15|(8<<16),1)
  custom([[(1,350),(1,351)]])
  custom([[(0,352)]])
  for j,cell in enumerate((0,2,1,16,18,17,80,34,81)):
   copy_cell(art,360+j,texture('Pa2_kori'),cell)
   W('<II',chk,8*(360+j),0,0x101)
  custom([[(0,360),(1,361),(0,362)],[(2,363),(3,364),(2,365)],[(0,366),(1,367),(0,368)]])
  # Silver, dark and one-way blocks retain their original Wii visuals.
  for j,cell in enumerate((54,56,57)):
   copy_cell(art,370+j,texture('Pa0_jyotyu'),cell)
   W('<II',chk,8*(370+j),0,2 if j==2 else 1)
   custom([[(0,370+j)]])
  if n in ('Pa1_setsugen','Pa1_korichika'):
   # Original dashed-off contour, tinted red for the persistent switch.
   for j,cell in enumerate((59,55)):
    copy_cell(art,373+j,texture('Pa0_jyotyu'),cell)
    W('<II',chk,8*(373+j),0,j)
    custom([[(0,373+j)]])
   for row in range(3):
    pos=((373//21*3+row)*64+373%21*3)*64
    for k in range(pos,pos+192,16):
     r=art[k+15]
     art[k+13]=art[k+14]=((r>>5)<<4)|((r&15)>>2)
  # Wii Pa2_kori object 27 is a single freestanding ice cube.
  # Append it after optional switch cells to keep all prior IDs stable.
  copy_cell(art,375,texture('Pa2_kori'),8)
  W('<II',chk,8*375,0,0x101)
  custom([[(0,375)]])
  for state in (0,1):
   clear_cell(art,376+state)
   W('<II',chk,8*(376+state),0,0x101)
   # Only the inactive tile has a placeable object.
  custom([[(0,376)]])
  if os.getenv("TWIN_POW_BLOCKS")=="1":
   clear_cell(art,378)
   W('<II',chk,8*378,0,0x101)
   custom([[(0,378)]])
  if os.getenv('TWIN_TILE_VARIANTS')=='1':
   from terrain_variants import reserve
   reserve(n,art,chk,obj,SHARED_START,SHARED_START+6)
   for group,source in enumerate(SHARED_THEMES):
    artwork=texture(source)
    for j,cell in enumerate(SHARED_CELLS):
     if len(hd)//6+0x1000!=shared_id(n,53+j,source):
      raise ValueError('Unexpected shared terrain object order')
     dst=SHARED_START+group*3+j
     copy_cell(art,dst,artwork,cell)
     W('<II',chk,8*dst,0,2 if j==2 else 1)
     custom([[(0,dst)]])
 varied=False
 if slot==1 and os.getenv('TWIN_TILE_VARIANTS')=='1':
  from terrain_variants import install, SETS
  varied=n in SETS
  install(n,obj,hd,art,chk)
 if slot==1 and os.getenv('TWIN_SECRETS')=='1':
  from course.secrets.alpha import install
  install(art,chk,obj,n,texture,varied=varied)
 return sarc({'BG_unt/'+native+'.bin':obj,'BG_unt/'+native+'_hd.bin':hd,
              'BG_unt/'+native+'_add.bin':bytes(1024),
              'BG_chk/d_bgchk_'+native+'.bin':chk,'BG_tex/'+native+'.ctpk':ctpk(native,art)})

def build_units(destination_romfs, *, surface_header=None):
 dst=Path(destination_romfs)/'Unit'
 if not NAMES:raise FileNotFoundError('Set NSMBW_STAGE to a folder containing Texture/Pa1_*.arc')
 if not (GOLD/'J_Kihon.sarc').is_file():raise FileNotFoundError('Set NSMB2_ROMFS to the source RomFS with Unit/J_Kihon.sarc')
 if dst.resolve()==GOLD.resolve():raise ValueError('Refusing native game asset directory')
 dst.mkdir(exist_ok=True,parents=True)
 if surface_header is not None and os.getenv('TWIN_TILE_VARIANTS')=='1' and os.getenv('TWIN_SECRETS')=='1':
  # Reuse the exact Unit alias map the stage converter sees. Never infer a
  # tileset from its material or a room name at runtime.
  from terrain_variants import SETS
  from course.secrets.alpha import SOIL_RUNS
  indices={int(NAMES[n][4:]) for n in SETS}
  if not all(NAMES[n].startswith("M_WC") for n in SETS):raise ValueError('Invalid terrain slot')
  flags=','.join('1' if n in indices else '0' for n in range(100))
  checks=''.join('static_assert(surface_runs::fade(%d)==%d,"Fade run mismatch");\n'%(18+i,b) for i,b in enumerate(SOIL_RUNS))
  Path(surface_header).parent.mkdir(parents=True,exist_ok=True)
  Path(surface_header).write_text('#pragma once\nnamespace surface_runs {\nstatic constexpr unsigned char enabled[]={' + flags + '};\n}\n' + checks)
 made=[]
 for n,v in NAMES.items():
  if (GOLD/(v+'.sarc')).exists():raise ValueError('Name collision: '+v)
  blob=make(n)
  f=dst/(v+'.sarc')
  if not f.exists() or f.read_bytes()!=blob:
   tmp=dst/(v+'.new'+str(os.getpid()));tmp.write_bytes(blob);tmp.replace(f)
  made.append(f.name)
 return made
if __name__=='__main__':
 print('Generated',len(build_units(OUTPUT/'trial'/'romfs',surface_header=OUTPUT/'trial'/'SurfaceNames.hpp')),'private Gold Unit archives')
