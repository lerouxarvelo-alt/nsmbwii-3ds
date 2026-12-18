"""Compile balloon rails from the bonus room's actual tile layer.

The four corner tiles refer to their outside corners. Capped tracks travel
both ways. Sampling a single closed polyline gives consistent speed around
a curve and lets a reverse flag share the same data.
"""
from math import cos,sin,pi,hypot
from struct import unpack_from

def corners(layer, rows):
    tags={}
    for item in rows(layer,10,b'\xff\xff'):
        code,x,y,w,h=unpack_from('>5H',item)
        if code>>12==3:
            tags.setdefault(code&255,set()).add((x,y))
    tracks=[]
    for left,right in ((4,7),(10,13),(14,17),(18,19),(20,21)):
        bottom=tags.get(right,set()).copy()
        for x,y in sorted(tags.get(left,())):
            ends=[(a,b) for a,b in bottom
                  if (x==a if left==18 else a>x)
                  and (y==b if left==20 else b>y)]
            if not ends:raise ValueError(f'No end for rail {left} at {x},{y}')
            a,b=min(ends,key=lambda p:hypot(p[0]-x,p[1]-y))
            bottom.remove((a,b))
            if left==14:a+=1;b+=1
            tracks.append(outline(left,x,y,a,b))
        if bottom:raise ValueError(f'Extra rail cap {bottom}')
    return tracks

def outline(kind,x,y,a,b):
    if kind in (18,20):return [(x,y),(a,b)]
    if kind==4:return [(x,y),(a,y),(a,b),(x,b)]
    if kind==14:return [((a+x+(a-x)*cos(i*pi/8))/2,
                         (b+y+(b-y)*sin(i*pi/8))/2) for i in range(16)]
    radius=min(1.25,(a-x)/2,(b-y)/2)
    curve=[]
    for corner,(xx,yy) in enumerate(((a-radius,y+radius),(a-radius,b-radius),
                                      (x+radius,b-radius),(x+radius,y+radius))):
        for i in range(4):
            t=((corner-1)+i/3)*pi/2
            pt=(xx+radius*cos(t),yy+radius*sin(t))
            if not curve or hypot(pt[0]-curve[-1][0],pt[1]-curve[-1][1])>.001:curve.append(pt)
    if hypot(curve[-1][0]-curve[0][0],curve[-1][1]-curve[0][1])<.001:curve.pop()
    return curve

def map_point(x,y):
    # 3DS room starts at 560,256 and has a 16-pixel floor at depth 432.
    return (560+320*(x*16+8-336)/832,256+192*(y*16+8-192)/449)

def encode(course):
    coordinates=[map_point(x,y) for x,y in course]
    result=[]
    length=0
    for i,(x,y) in enumerate(coordinates):
        a,b=coordinates[(i+1)%len(coordinates)]
        length+=hypot(a-x,b-y)
        result.append((round(x*16),round(y*16),round(length*16)))
    return result

def nearest(track,sx,sy):
    x,y=map_point(sx/16,sy/16)
    before=0
    choices=[]
    for i,(u,v,n) in enumerate(track):
        a,b,_=track[(i+1)%len(track)]
        dx,dy=a-u,b-v
        t=max(0,min(1,((16*x-u)*dx+(16*y-v)*dy)/(dx*dx+dy*dy)))
        error=hypot(16*x-u-t*dx,16*y-v-t*dy)/16
        choices.append((round(error,3),round(before+t*(n-before))%track[-1][-1]))
        before=n
    return min(choices)

def generate(lines,src):
    data=[];edges=[];routes=[];balls=[]
    for w in range(1,10):
        name=f'0{w}-26'
        level=src.original(name)
        room=src.wii.blocks(level['course/course2.bin'])
        if unpack_from('>4H',room[9])!=(336,192,832,449):
            raise ValueError(f'Unexpected Wii bonus room shape at {name}')
        src.convert(name,True)
        cannons=sorted(round(map_point(unpack_from('>H',s,2)[0]/16,0)[0]*16)
                       for s in src.actors(room,202))
        if len(cannons)!=4:raise ValueError('Expected four cannons')
        tracks=[encode(t) for t in corners(src.wii.layers(level,2)[1],src.wii.rows)]
        base=len(routes)
        for track in tracks:
            routes.append((len(edges),len(track),track[-1][-1]))
            edges.extend(track)
        sources=src.actors(room,412)
        data.append((base,len(tracks),len(balls),len(sources),cannons))
        used=set()
        for sprite in sources:
            x,y=unpack_from('>2H',sprite,2)
            settings=int.from_bytes(sprite[6:12],'big')
            ((error,offset),index)=min((nearest(track,x,y),k) for k,track in enumerate(tracks))
            if error>1.5:raise ValueError(f'No rail for balloon {name} at {x},{y} ({error})')
            used.add(index)
            speed=(settings>>8)&15
            value=1+((settings>>12)&3)
            # Distance is stored in sixteenths of a native course pixel.
            step=(8,11,14,17)[speed]
            balls.append((base+index,offset,(-step if settings&1 else step),value))
        if len(used)!=len(tracks) or len(sources)>14:raise ValueError(f'Unassigned track in {name}')
    for kind,key,table in [('Point','points',edges),('Route','routes',routes),
                           ('Orb','orbs',balls),('Room','rooms',data)]:
        lines.append(f'static constexpr blast::{kind} {key}[]='+src.table(table)+';')
    print(len(data),'green rooms,',len(routes),'tracks,',len(balls),'balloons')
    return data,routes,balls,edges
