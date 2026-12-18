"""Cut the changed pixels from rendered map poses and pack straight-alpha sheets."""
from dataclasses import dataclass
from struct import pack as binary
import zlib
from typing import NamedTuple


@dataclass(frozen=True)
class Patch:
    x: int
    y: int
    w: int
    h: int
    rgba: bytes


def crop(rgba, width, height, threshold=0):
    x0=y0=1<<20
    x1=y1=-1
    for y in range(height):
        a=rgba[4*y*width+3:4*(y+1)*width:4]
        if max(a)<=threshold:
            continue
        indices=[i for i,v in enumerate(a) if v>threshold]
        x0=min(x0,indices[0])
        x1=max(x1,indices[-1])
        y0=min(y0,y)
        y1=y
    if x1<0:
        return None
    rows=b''.join(rgba[4*(y*width+x0):4*(y*width+x1+1)] for y in range(y0,y1+1))
    return Patch(x0,y0,x1+1-x0,y1+1-y0,rows)


def delta(a,b,width,height,threshold=5):
    """Transparent except at the actual changed pixels, including the old silhouette."""
    if len(a)!=len(b) or len(a)!=3*width*height:
        raise ValueError('Incompatible source frames')
    out=bytearray(width*height*4)
    stride=width*3
    for start in range(0,len(a),stride):
        if a[start:start+stride]==b[start:start+stride]:
            continue
        for p in range(start,start+stride,3):
            if a[p:p+3]!=b[p:p+3]:
                change=max(abs(b[p+c]-a[p+c])for c in range(3))
                if change>threshold:
                    q=p//3*4
                    out[q:q+3]=b[p:p+3]
                    out[q+3]=255
    return crop(out,width,height)


def _weights(old,new):
    """Box coverage for downsampling, integer weights summing to old."""
    for x in range(new):
        left,right=x*old,(x+1)*old
        yield [(i,min(right,(i+1)*new)-max(left,i*new))
               for i in range(left//new,(right+new-1)//new)]


def resize(patch,width,height):
    if (width,height)==(patch.w,patch.h):
        return patch.rgba
    out=bytearray()
    source=patch.rgba
    total=patch.w*patch.h
    cols=list(_weights(patch.w,width))
    for rows in _weights(patch.h,height):
        for col in cols:
            a=r=g=b=0
            for oy,wy in rows:
                for ox,wx in col:
                    p=4*(oy*patch.w+ox)
                    weight=wy*wx*source[p+3]
                    a+=weight
                    r+=weight*source[p]
                    g+=weight*source[p+1]
                    b+=weight*source[p+2]
            out.extend((round(r/a),round(g/a),round(b/a),round(a/total)) if a else (0,0,0,0))
    return bytes(out)


class Rect(NamedTuple):
    left: int
    top: int
    right: int
    bottom: int

    def contains(self, other):
        return (self.left<=other.left and other.right<=self.right
                and self.top<=other.top and other.bottom<=self.bottom)

    def split(self, used):
        x,y,r,b=self
        if x>=used.right or y>=used.bottom or r<=used.left or b<=used.top:
            yield self
        else:
            if x<used.left: yield Rect(x,y,used.left,b)
            if y<used.top: yield Rect(x,y,r,used.top)
            if r>used.right: yield Rect(used.right,y,r,b)
            if b>used.bottom: yield Rect(x,used.bottom,r,b)


def arrange(W,H,sequence):
    """Place tight crops without rotation, leaving one transparent pixel on each side."""
    free=[Rect(0,0,W,H)]
    result={}
    for k,w,h in sequence:
        candidates=[]
        for x,y,r,b in free:
            dx=r-x-w-2
            dy=b-y-h-2
            if dx>=0 and dy>=0:
                candidates.append((min(dx,dy),max(dx,dy),y,x))
        if not candidates:
            return None
        _,_,y,x=min(candidates)
        result[k]=(x+1,y+1,w,h)
        placed=Rect(x,y,x+w+2,y+h+2)
        pieces=sorted(set(r for area in free for r in area.split(placed)))
        free=[r for r in pieces if not any(other!=r and other.contains(r) for other in pieces)]
    return result


def pack(W,H,patches,final):
    """Preserve static end poses at full resolution where possible."""
    for quality in range(100,10,-2):
        scale=quality/100
        endscale=min(1,scale*2.4) if len(final)<len(patches) else scale
        boxes=[]
        for k,p in patches.items():
            factor=endscale if k in final else scale
            boxes.append((k,max(1,round(p.w*factor)),max(1,round(p.h*factor))))
        if sum((w+2)*(h+2) for _,w,h in boxes)>W*H: continue
        for ordering in (lambda v:max(v[1:]),lambda v:v[1]*v[2],lambda v:v[2],lambda v:v[1]):
            result=arrange(W,H,sorted(boxes,key=ordering,reverse=True))
            if result:
                pixels=bytearray(W*H*4)
                for k,(x,y,w,h) in result.items():
                    scaled=resize(patches[k],w,h)
                    for r in range(h):
                        start=4*((y+r)*W+x)
                        pixels[start:start+4*w]=scaled[4*r*w:4*(r+1)*w]
                return result,pixels,scale,endscale
    raise ValueError('Could not pack the route atlas')


def rgba_png(width,height,pixels):
    def chunk(name,data):
        return binary('>I',len(data))+name+data+binary('>I',zlib.crc32(name+data))
    if len(pixels)!=width*height*4:
        raise ValueError('Incorrect atlas length')
    stride=width*4
    raw=b''.join(b'\0'+pixels[i:i+stride] for i in range(0,len(pixels),stride))
    header=binary('>IIBBBBB',width,height,8,6,0,0,0)
    return (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+chunk(b'IDAT',zlib.compress(raw,9))
            +chunk(b'IEND',b''))
