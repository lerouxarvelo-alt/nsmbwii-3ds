"""Read Wii Pa3_rail object handles as connected lines, bends and end stops.

Coordinates are source pixels with Y down. Curved sections use the matched
MDL0 radius. Both the renderer and the transport path use this geometry.
No table of guessed platform waypoints is involved.
"""
from collections import defaultdict
from dataclasses import dataclass
from functools import lru_cache
from math import cos, hypot, pi, sin

@dataclass(frozen=True)
class Section:
    model: str
    x: int
    y: int
    points: tuple

def piece(index,x,y,points):
    return Section(f'rail_{index:02d}',x,y,tuple(points))

def bend(kind, left, bottom, radius):
    # The four quarter turns are ordered clockwise from the upper left.
    index=((12,13,11,10) if radius==32 else (15,14,17,16))[kind]
    center_x=left+radius*(1-kind%2)
    center_y=bottom-radius*(kind//2)
    initial=(2,3,1,0)[kind]
    count=9 if radius==32 else 6
    points=[]
    for i in range(count+1):
        angle=(initial+i/count)*pi*.5
        points.append((center_x+round(cos(angle)*radius),center_y+round(sin(angle)*radius)))
    return piece(index,left,bottom,points)

def sections(item,x,y,w,h):
    """Decode only rail pieces. The fence tiles have their own art and collision."""
    x*=16
    y*=16
    if item==0:
        for a in range(x,x+16*w,16):
            for b in range(y+16,y+16*h+1,16):
                yield piece(1,a,b,[(a,b),(a+16,b)])
    elif item==1:
        for a in range(x+16,x+16*w+1,16):
            for b in range(y+16,y+16*h+1,16):
                yield piece(0,a,b,[(a,b),(a,b-16)])
    elif item==2:
        yield piece(2,x,y+16,[])
    elif item in (4,5,6,7,8,9):
        dx,dy=((16,32),(16,16),(32,16))[(item-4)//2]
        count=min((16*w+dx-1)//dx,(16*h+dy-1)//dy)
        rising=item%2==0
        for i in range(count):
            a=x+dx*i
            b=y+16*h-dy*i if rising else y+16+dy*i
            end=b-dy if rising else b+dy
            yield piece(item-1,a,max(b,end),[(a,b),(a+dx,end)])
    elif item==12:
        for i in range(4):
            yield bend(i,x+16+32*(i%2),y+48+32*(i//2),32)
    elif 13<=item<=20:
        kind=(item-13)%4
        radius=16 if item<17 else 32
        left=x+(16 if kind%2==0 else 0)
        bottom=y+radius+(16 if kind<2 else 0)
        yield bend(kind,left,bottom,radius)
    elif 21<=item<=24:
        at,end=(
            ((x+16,y+8),(x+16,y+16)),
            ((x+16,y+8),(x+16,y)),
            ((x+8,y+16),(x+16,y+16)),
            ((x+8,y+16),(x,y+16)),
        )[item-21]
        yield Section('tama_00',*at,(at,end))
    elif item<29:
        raise ValueError('Unknown Wii rail section '+str(item))

def from_layer(stream):
    from tiles import wii_rows
    for slot,item,x,y,w,h in wii_rows(stream):
        if slot==3:
            yield from sections(item,x,y,w,h)

def paths(parts):
    """Read non-branching open tracks, beginning at the leftmost stop."""
    edges=defaultdict(set)
    for part in parts:
        for start,end in zip(part.points,part.points[1:]):
            edges[start].add(end)
            edges[end].add(start)
    if any(len(row)>2 for row in edges.values()):
        raise ValueError('Ambiguous switch on a single-direction track')
    endpoints=sorted(k for k,row in edges.items() if len(row)==1)
    seen=set()
    for start in endpoints:
        if start in seen:continue
        path=[start]
        while True:
            seen.add(path[-1])
            step=edges[path[-1]]-seen
            if not step:break
            path.append(step.pop())
        yield path
    if len(seen)!=len(edges):raise ValueError('Expected open tracks only')

def simplify(points):
    """Keep the ends and every direction change, including those on bends."""
    result=[]
    for p in points:
        if result and result[-1]==p:continue
        if len(result)>=2:
            x,y=result[-2];a,b=result[-1]
            if (a-x)*(p[1]-b)==(b-y)*(p[0]-a):result.pop()
        result.append(p)
    return result

@lru_cache(maxsize=1)
def control_lines():
    import wii
    st,area,blocks,layer=next(r for r in wii.iter_areas() if r[:2]==('07-04',1))
    parts=list(from_layer(layer[1]))
    result=tuple(tuple(simplify(p)) for p in paths(parts))
    if len(result)!=12:raise ValueError('Expected twelve independent control rails')
    return result

def controlled_deck(x,y):
    # Actor placements represent the top left of the 64 by 16 deck.
    target=(x+32,y+8)
    closest=None
    for i,points in enumerate(control_lines()):
        for k,((a,b),(c,d)) in enumerate(zip(points,points[1:])):
            vx,vy=c-a,d-b
            f=max(0,min(1,((target[0]-a)*vx+(target[1]-b)*vy)/(vx*vx+vy*vy)))
            spawn=round(a+vx*f),round(b+vy*f)
            dist=hypot(target[0]-spawn[0],target[1]-spawn[1])
            row=(dist,i,k,spawn)
            if closest is None or row<closest:closest=row
    dist,i,k,spawn=closest
    if dist>8.01:raise ValueError(f'Unplaced deck {target} at distance {dist}')
    route=list(control_lines()[i])
    if spawn not in route:route.insert(k+1,spawn)
    if len(route)>31:raise ValueError('Path overran platform storage')
    return [(a,b-8) for a,b in [spawn,*route]]
