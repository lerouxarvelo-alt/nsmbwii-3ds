"""Tile CMPR-derived pixels for PICA ETC1. Standard library only."""
from functools import lru_cache
from struct import pack
STEPS=((2,8),(5,17),(9,29),(13,42),(18,60),(24,80),(33,106),(47,183))
MOVES=tuple((a,b,-a,-b) for a,b in STEPS)
def clamp(x):return 0 if x<0 else 255 if x>255 else x
@lru_cache(maxsize=32768)
def half(pixels):
 sums=tuple(sum(c)for c in zip(*pixels))
 # Fit an individual-mode base to the mean and nearby shifts. Try both
 # luminance polarities and all eight PICA modifier tables.
 best=1<<60
 done=set()
 for shift in (0,6,-6):
  base=tuple(max(0,min(15,(s+68+8*shift)//136)) for s in sums)
  if base in done:continue
  done.add(base)
  r,g,b=(17*u for u in base)
  delta=[(x-r,y-g,z-b)for x,y,z in pixels]
  for t,mods in enumerate(MOVES):
   err=0
   ix=[]
   for x,y,z in delta:
    e0=1<<30
    for i,v in enumerate(mods):
     a=clamp(r+v)-r-x;d=clamp(g+v)-g-y;e=clamp(b+v)-b-z
     score=3*a*a+4*d*d+2*e*e
     if score<e0:e0=score;idx=i
    err+=e0;ix.append(idx)
    if err>=best:break
   if err<best:best=err;result=(err,base,t,ix)
 return result
GROUPS=tuple([[i for i in range(16) if ((i//2 if flip else i//8)&1)==part] for part in (0,1)] for flip in (0,1))
@lru_cache(maxsize=20000)
def block(pixels):
 best=1<<60
 for flip,gr in enumerate(GROUPS):
  (ea,(ra,ga,ba),ta,ia),(eb,(rb,gb,bb),tb,ib)=[half(tuple(pixels[i]for i in g))for g in gr]
  if ea+eb<best:
   best=ea+eb
   high=ra<<28|rb<<24|ga<<20|gb<<16|ba<<12|bb<<8|ta<<5|tb<<2|flip
   low=0
   for k,j in zip(gr[0]+gr[1],ia+ib):low|=(j&1)<<k|(j>>1)<<(k+16)
 return pack('<II',low,high)
def average(*rgb):return tuple((sum(c)+len(rgb)//2)//len(rgb)for c in zip(*rgb))
def reduce(img,horiz=True,vert=True):
 dx,dy=1+horiz,1+vert
 return [[average(*(img[j][i]for j in range(y,y+dy)for i in range(x,x+dx)))
          for x in range(0,len(img[0]),dx)] for y in range(0,len(img),dy)]
def texture(img,levels=4):
 data=bytearray()
 img=list(reversed(img))
 for mip in range(levels):
  for y in range(0,len(img),8):
   for x in range(0,len(img[0]),8):
    for dx,dy in ((0,0),(4,0),(0,4),(4,4)):
     data.extend(block(tuple(img[y+dy+j][x+dx+i]for i in range(4)for j in range(4))))
  img=reduce(img)
 return bytes(data)
