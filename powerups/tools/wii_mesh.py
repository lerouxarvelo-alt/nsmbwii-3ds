"""Read the local Wii MDL0 display lists and TEX0 fields used for suit conversion."""
from pathlib import Path
import struct,hashlib,json,sys,re
def u(b,k):return struct.unpack_from('>I',b,k)[0]
def s(b,k):return struct.unpack_from('>i',b,k)[0]
def H(b,k):return struct.unpack_from('>H',b,k)[0]
def string(b,k):
 assert 0<=k<len(b),k
 return b[k:b.index(b'\0',k)].decode('shift_jis')
def digest(b):return hashlib.sha256(b).hexdigest()
def group(b,base):
 size=u(b,base);count=u(b,base+4)
 assert size==8+16*(count+1) and base+size<=len(b),(hex(base),size,count)
 for i in range(count):
  k=base+24+i*16
  nm=base+s(b,k+8);ref=base+s(b,k+12)
  assert 0<=ref<len(b)
  yield string(b,nm),ref,nm
def brres(b):
 assert b[:6]==b'bres\xfe\xff'
 r=H(b,0xc)
 assert b[r:r+4]==b'root'
 for gn,g,_ in group(b,r+8):
  for nm,o,_ in group(b,g):
   yield gn,nm,o

def load(b):
 global data,idx
 data=b
 idx={n:o for g,n,o in brres(data)}
def get(k,fmt):return struct.unpack_from('>'+fmt,data,k)
def groups(m,j):
 d=idx[m] if isinstance(m,str) else m
 g=s(data,d+16+j*4)
 return {n:o for n,o,_ in group(data,d+g)} if g else {}
def B(n,j,k=0):return list(groups(n,j).values())[k]


def array(m,g,num):
 p=B(m,g,num)
 flags,typ,div,stride,n=get(p+20,'2I2BH')
 a=p+u(data,p+8)
 if g==4:
  assert typ==5 and div==4
  return [get(a+k*4,'4B')for k in range(n)]
 fmt= 'BbHhf'[typ]
 c=2 if g==5 else 3
 assert struct.calcsize('>'+fmt*c)==stride
 return [tuple(t/(1<<div) for t in get(a+k*stride,fmt*c)) for k in range(n)]
def vertices(m,poly,texcoord=0):
 p=B(m,10,poly)
 root=s(data,p+8)
 lo,hi,xf=get(p+12,'III')
 stride=lo&511
 attr=[lo>>9&3,lo>>11&3,lo>>13&3,lo>>15&3]+[hi>>(2*i)&3 for i in range(8)]
 assert texcoord in (0,1) and (not texcoord or attr[5])
 assert not any(attr[6:]) and not attr[3] and all(z in (0,2,3)for z in attr)
 indices=list(get(p+72,'6h'))
 indices[4]=indices[4+texcoord]
 arrays=[array(m,g,i) if i>=0 else [] for g,i in zip([2,3,4,0,5],indices)]
 fmt='>'+('B'*bin(stride).count('1'))+''.join(('B' if v==2 else 'H')for v in attr if v)
 size=struct.calcsize(fmt)
 a=p+36+u(data,p+44);end=a+u(data,p+40)
 reg={}
 out=[];tris=[];distinct={}
 while a<end:
  op=data[a];a+=1
  if not op:continue
  if op in (0x20,0x28,0x30,0x38):
   id_,v=get(a,'2H');a+=4
   if op==0x20:reg[(v&4095)//4]=id_
   continue
  assert op in (0x80,0x90,0x98,0xa0), (m,poly,hex(op),hex(a),fmt)
  n=H(data,a);a+=2
  strip=[]
  for j in range(n):
   row=struct.unpack_from(fmt,data,a);a+=size
   bone=reg[row[0]] if stride&1 else root
   base=bin(stride).count('1')
   attrs=iter(row[base:])
   ids=tuple(next(attrs) if v else -1 for v in attr[:6])
   ids=ids[:4]+(ids[4+texcoord],)
   key=(bone,*ids)
   if key not in distinct:
    distinct[key]=len(out)
    pos,nrm,col,_,uv=[arr[t] if t!=-1 else () for t,arr in zip(ids,arrays)]
    out.append((bone,pos,nrm,col or (255,)*4,uv))
   strip.append(distinct[key])
  for j in range(2,n):
   x,y,z=strip[j-2:j+1]
   if op==0x98:tri=(x,y,z) if (j%2==0) else (y,x,z)
   elif op==0x90:
    if j%3!=2:continue
    tri=x,y,z
   elif op==0xa0:tri=(strip[0],y,z)
   elif op==0x80:
    if j%4<2:continue
    tri=(strip[j-j%4],y,z)
   if len(set(tri))==3:tris.append(tri)
 return out,tris
def bbox(pts):return [tuple(round(fn(a),3) for a in zip(*pts))for fn in (min,max)]

def cmpr(name):
 """Decode a Wii RGB565 CMPR image at its original resolution."""
 p=idx[name]
 w,h,fmt=get(p+28,'HHI')
 assert fmt==14 and not ((w|h)&7)
 a=p+u(data,p+16)
 def rgb(z):
  r,g,b=z>>11,z>>5&63,z&31
  return (r*8+(r>>2),g*4+(g>>4),b*8+(b>>2))
 out=[[None]*w for j in range(h)]
 for ty in range(0,h,8):
  for tx in range(0,w,8):
   for dx,dy in ((0,0),(4,0),(0,4),(4,4)):
    i,j,*s=get(a,'2H4B');a+=8
    c,d=rgb(i),rgb(j)
    def mix(t):return tuple((x*t+y*(8-t))>>3 for x,y in zip(c,d))
    pal=(c,d,mix(5),mix(3)) if i>j else (c,d,mix(4),mix(4))
    for y,r in enumerate(s):
     for x in range(4):out[ty+dy+y][tx+dx+x]=pal[r>>(6-2*x)&3]
 return out


def rgb5a3(name):
 p=idx[name]
 w,h,fmt=get(p+28,'HHI')
 assert fmt==5 and not ((w|h)&3)
 a=p+u(data,p+16)
 out=[[None]*w for j in range(h)]
 for ty in range(0,h,4):
  for tx in range(0,w,4):
   for i in range(16):
    c=H(data,a);a+=2
    if c&32768:
     rgb=tuple(t*8+(t>>2)for t in [(c>>k)&31 for k in (10,5,0)])
    else:
     rgb=tuple(((c>>k)&15)*17 for k in (8,4,0))
    out[ty+i//4][tx+i%4]=rgb
 return out
