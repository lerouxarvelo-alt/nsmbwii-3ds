"""Bake W1sound motion in the otherwise transparent top of the map pages.

The static landscape stays complete. Dynamic poses replace only pixels which
changed under the five original altitude transforms. No live texture writes,
extra graphics allocations, or dependence on a particular save are necessary.
"""
import subprocess
from sample import RouteScene,raster,load,mesh,motion
from patches import Patch,Rect,resize,rgba_png

PAGE,ROWS=1024,84
W,H=1024,256
COUNTS=(4,3)
BONES=('altitude0a','altitude0b')

def source_tracks():
    bank={n:motion.Clip(mesh.data[p:],player=False,limit=1600)
          for g,n,p in load('CS_W1') if g.startswith('AnmChr') and n in ('CS_W1','CS_W1sound')}
    cloud,beat=bank['CS_W1'],bank['CS_W1sound']
    if cloud.end!=1600 or beat.end!=120:raise ValueError('Unexpected map tempo')
    raw=[[beat.at(b,t)[1]-1. for t in range(beat.end)] for b in BONES]
    for index,b in ((0,'altitude70a1'),(1,'altitude100'),(1,'altitude70b')):
        if max(abs(beat.at(b,t)[1]-1.-d) for t,d in enumerate(raw[index]))>.015:
            raise ValueError('Unpaired map animation: '+b)
    peak=[max(channel) for channel in raw]
    if not all(.14<=p<=.17 for p in peak):raise ValueError('Unexpected growth amplitude')
    timing=[[round(COUNTS[i]*val/peak[i]) for i,val in enumerate(frame)] for frame in zip(*raw)]
    # X offset in 1/16th of a map pixel. Interpolate between the 16-tick keys.
    drift=[round(cloud.at('cloud',t)[6]*.3*16) for t in range(0,1601,16)]
    return peak,timing,drift

def render(a,b):
    scene=RouteScene(1,{'RW105W1C0':0})
    scene.pulse=(a,b)
    raw=subprocess.check_output([str(raster()),str(scene.run())])
    if len(raw)!=W*H*15:raise ValueError('W1 camera changed')
    return raw[W*H*3:]

def changed(src,dst):
    pixels=set()
    stride=6*W
    for y in range(2*H):
        a,b=y*stride,(y+1)*stride
        if src[a:b]==dst[a:b]:continue
        for i in range(a,b,3):
            if src[i:i+3]==dst[i:i+3]:continue
            if any(abs(src[k]-dst[k])>=32 for k in range(i,i+3)):
                pixels.add((y//2)*W+(i-a)//6)
    return pixels

def boxes(pixels):
    # Disjoint, deterministic connected components in the island view.
    # Only neighbouring silhouettes are joined. Distant ground shadow noise
    # contributes neither an animated picture nor a texture cell.
    points=set(pixels)
    around=tuple((x,y) for y in range(-2,3) for x in range(-2,3))
    while points:
        group=[min(points)]
        points.remove(group[0])
        for i in group:
            x,y=i%W,i//W
            for dx,dy in around:
                other=i+dy*W+dx
                if 0<=x+dx<W and other in points:
                    points.remove(other)
                    group.append(other)
        if len(group)<8:continue
        x0=max(min(i%W for i in group)-1,0)
        x1=min(max(i%W for i in group)+2,W)
        y0=max(min(group)//W-1,0)
        y1=min(max(group)//W+2,H)
        yield (x0,y0,x1-x0,y1-y0)

def cut(src,dst,rect):
    x,y,w,h=rect
    data=bytearray(w*h*16)
    for j in range(2*h):
        i=((2*y+j)*2*W+x*2)*3
        for k in range(2*w):
            p=i+3*k
            diff=max(abs(dst[c]-src[c]) for c in range(p,p+3))
            if diff<4:continue
            out=(j*2*w+k)*4
            data[out:out+3]=dst[p:p+3]
            data[out+3]=min(255,(diff-3)*28)
    return Patch(x,y,w*2,h*2,bytes(data))

def arrange(sequence,bins=None):
    # MaxRects with a hard boundary between the two 1024-wide textures.
    free=list(bins) if bins else [Rect(0,0,PAGE,ROWS),Rect(PAGE,0,2*PAGE,ROWS)]
    positions={}
    for key,w,h in sequence:
        spots=[]
        for x,y,r,b in free:
            dx,dy=r-x-w-2,b-y-h-2
            if dx>=0 and dy>=0:spots.append((min(dx,dy),max(dx,dy),y,x))
        if not spots:return
        _,_,y,x=min(spots)
        positions[key]=(x+1,y+1,w,h)
        used=Rect(x,y,x+w+2,y+h+2)
        pieces=sorted(set(rect for item in free for rect in item.split(used)))
        free=[a for a in pieces if not any(a!=b and b.contains(a) for b in pieces)]
    return positions

def layout(patches):
    for quality in range(136,89,-2):
        dims=[(i,round(p.w*quality/200),round(p.h*quality/200)) for i,p in enumerate(patches)]
        if sum((w+2)*(h+2)for _,w,h in dims)>PAGE*2*ROWS:continue
        for key in (lambda a:a[2],lambda a:max(a[1:]),lambda a:a[1]*a[2]):
            placed=arrange(sorted(dims,key=key,reverse=True))
            if placed:return placed,quality
    raise ValueError('Ambient poses exceed the reserved portion of the W1 texture')

def bake(dest):
    peak,timing,drift=source_tracks()
    base=render(0.,0.)
    patches=[];groups=[]
    for channel,steps in enumerate(COUNTS):
        frames=[]
        for n in range(1,steps+1):
            phase=[0.,0.]
            phase[channel]=peak[channel]*n/steps
            frames.append(render(*phase))
        for rect in boxes(changed(base,frames[-1])):
            groups.append([*rect,channel,len(patches)])
            patches.extend(cut(base,p,rect) for p in frames)
    positions,quality=layout(patches)
    atlas=bytearray(2*PAGE*ROWS*4)
    for idx,(x,y,w,h) in positions.items():
        patch=resize(patches[idx],w,h)
        for row in range(h):
            off=((y+row)*2*PAGE+x)*4
            atlas[off:off+4*w]=patch[row*4*w:(row+1)*4*w]
    (dest/'Breeze.png').write_bytes(rgba_png(2*PAGE,ROWS,atlas))
    for i in range(0,len(atlas),4):
        if atlas[i+3]==255:continue
        for c in range(3):atlas[i+c]=(atlas[i+c]*atlas[i+3]+127)//255
    (dest/'Breeze.rgba').write_bytes(atlas)
    # Even when zoomed all the way out only the visible set needs panes.
    # Use a 416-wide guard for lens easing and fractional pixel clipping.
    panes=max(sum(x<vx+416 and x+w>vx for x,y,w,h,_,_ in groups) for vx in range(W))
    cells=[positions[i] for i in range(len(patches))]
    print(f'W1sound: {len(cells)} poses, {len(groups)} patches, {quality/100:.2f}x and {panes} visible')
    from .weather import sheet
    return dict(groups=groups,clouds=sheet(),timing=timing,drift=drift,cells=cells,rows=ROWS,visible=panes)

def tables(info,rows):
    body=[f"static constexpr unsigned margin={info['rows']}, visible={info['visible']};"]
    body+=['struct Cloud { short cx,cy,zoom,w,h; };']
    body.extend(rows('clouds','Cloud',info['clouds']))
    body.extend(rows('clusters','Cluster',info['groups']))
    body.extend(rows('beats','Pulse',info['timing']))
    body.extend(rows('poses','Spot',info['cells']))
    body.append('static constexpr short breeze[] = {'+','.join(map(str,info['drift']))+'};')
    return ['namespace rhythm {']+body+['}']
