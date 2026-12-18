"""Project the door joints against their real World 1 landmark, in place.

A 256-square sheet holds both buildings. The original open, exit and close
curves select the nearest baked angle. The closed pose is the map itself.
"""
import subprocess, zlib
from struct import pack
from sample import RouteScene, ID, pose, raster, load, mesh, motion, ROOT, compile_cpp
from patches import Rect, resize, rgba_png
from .motion_art import arrange, cut, W, H, boxes as changes, changed

NAMES=('cobToride','cobCastle')
TIMES=(5,10,15,21,28,36,46,60,89)
MAGIC=0x31455447 # GTE1

def tracks(name):
    bank={n:motion.Clip(mesh.data[p:],player=False) for g,n,p in load(name)
          if g.startswith('AnmChr') and n in [name+k for k in ('Open','Out','Close')]}
    return [bank[name+key] for key in ('Open','Out','Close')]

class GateScene(RouteScene):
    def __init__(self,tick):
        super().__init__(1,{'RW105W1C0':0})
        self.tick=tick

    def add_model(self,model,arc,cam,outer=ID):
        if arc in NAMES and self.tick:
            # Keep the flagpole and the building perfectly still. The
            # post-clear shake already drives their common transform.
            door=tracks(arc)[0]
            pose(model,door,lambda b:b in ('LeftDoor','RightDoor'),self.tick)
        super().add_model(model,arc,cam,outer)

def plate(t):
    raw=subprocess.check_output([str(raster()),str(GateScene(t).run())])
    if len(raw)!=W*H*15:raise ValueError('Unexpected W1 projection')
    return raw[W*H*3:]

def portal(base,image,cx,cy):
    points=[]
    for y in range(2*(cy-42),2*cy):
        for x in range(2*(cx-31),2*(cx+31)):
            i=(y*2*W+x)*3
            # Ignore faint shadow changes on the ground outside the arch.
            if max(abs(base[j]-image[j]) for j in range(i,i+3))>=47:
                points.append((x//2,y//2))
    if not points:raise ValueError('Missing moving door')
    (x0,x1),(y0,y1)=[(min(a)-1,max(a)+2) for a in zip(*points)]
    if x0<=cx-31 or x1>=cx+31 or y1>=cy or y0<=cy-42:
        raise ValueError('Door moved outside the facade')
    return cut(base,image,(x0,y0,x1-x0,y1-y0))

class Vacant(GateScene):
    """Reveal the actual terrain and shadows behind each visited house."""
    def add_model(self,model,arc,cam,outer=ID):
        if arc not in ('cobKinokoRed','cobKinokoStar'):
            super().add_model(model,arc,cam,outer)


def clearings(base):
    raw=subprocess.check_output([str(raster()),str(Vacant(0).run())])
    if len(raw)!=W*H*15:raise ValueError('Unexpected W1 projection')
    after=raw[W*H*3:]
    bounds=sorted(changes(changed(base,after)))
    # The two red houses flank the Star house in x order (27,28,29).
    if len(bounds)!=3 or any(abs(x+w//2-c)>3 or not 28<=h<=42
        for (x,y,w,h),c in zip(bounds,(315,389,604))):
        raise ValueError(f'Unexpected W1 house silhouettes: {bounds}')
    return [cut(base,after,box) for box in bounds]


def fit_sheet(panels,plots):
    # The two portal tracks keep full 2x resolution. Fit the three small
    # background swatches into the same 64 KiB with one texel of padding.
    order=(7,11,14,16,4,8,15,6,10,9,19,18,5,17,12,13,3,2,20,1,0)
    sizes=[(i,p.w,p.h) for i,p in enumerate(panels)]
    for quality in range(140,89,-2):
        all_sizes=sizes+[(len(panels)+j,round(p.w*quality/200),round(p.h*quality/200))
                         for j,p in enumerate(plots)]
        if sum((w+2)*(h+2) for _,w,h in all_sizes)>256*256:continue
        for attempt in ([all_sizes[k] for k in order],
                        sorted(all_sizes,key=lambda a:a[2],reverse=True)):
            cells=arrange(attempt,[Rect(0,0,256,256)])
            if cells:return cells,quality
    raise ValueError('The full W1 portals and house clearings must fit in 64 KiB')


def curves(name):
    opened,exiting,closed=tracks(name)
    def yaw(clip,t):
        return clip.at('LeftDoor',t)[4]
    stops=[yaw(opened,t) for t in (0,*TIMES)]
    def sample(clip,duration):
        def pick(t):
            a=yaw(clip,t*clip.end/duration)
            return min(range(len(stops)),key=lambda k:abs(a-stops[k]))
        return [pick(t) for t in range(duration+1)]
    # Entry takes 18 game ticks before Gold starts the iris. The return
    # animation uses the same Out/Close split as the flag-raising sequence.
    return sample(opened,18),sample(exiting,16)+sample(closed,11)[1:]

def bake(dest):
    base=plate(0)
    frames=[[],[]]
    for t in TIMES:
        shot=plate(t)
        for i,(x,y) in enumerate(((476,142),(890,133))):
            frames[i].append(portal(base,shot,x,y))
    items=frames[0]+frames[1]
    plots=clearings(base)
    cells,scale=fit_sheet(items,plots)
    sheet=bytearray(256*256*4)
    boxes=[]
    for i,p in enumerate(items+plots):
        u,v,w,h=cells[i]
        pixels=resize(p,w,h)
        for y in range(h):
            j=((v+y)*256+u)*4
            sheet[j:j+w*4]=pixels[y*w*4:y*w*4+w*4]
        boxes.append([p.x,p.y,p.w//2,p.h//2,u,v,w,h])
    (dest/'Portals.png').write_bytes(rgba_png(256,256,sheet))
    for i in range(0,len(sheet),4):
        a=sheet[i+3]
        if a in (0,255):continue
        for k in range(3):sheet[i+k]=(sheet[i+k]*a+127)//255
    encoder=compile_cpp(ROOT.parent/'select/encode.cpp',ROOT.parent/'tiles/bake.cpp')
    encoded=subprocess.check_output([str(encoder),'256','256','1'],input=sheet)
    if len(encoded)!=65536:raise ValueError('Expected a 256-square ETC1A4 page')
    (dest/'G1.bin').write_bytes(pack('<4I',MAGIC,1,len(encoded),zlib.crc32(encoded))+encoded)
    print(f'W1 gates: {len(items)} poses at 2x and three house sites at {scale/100:.2f}x')
    enter,leave=zip(*(curves(name) for name in NAMES))
    return dict(boxes=boxes[:len(items)],plots=boxes[len(items):],enter=enter,leave=leave,count=len(TIMES))

def tables(data,rows):
    def phases(key):
        return 'static constexpr unsigned char '+key+'[2]['+str(len(data[key][0]))+']={'+','.join(
            '{'+','.join(map(str,c))+'}' for c in data[key])+'};'
    return ['namespace gates {','static constexpr unsigned count='+str(data['count'])+';']+rows(
        'panels','Panel',data['boxes'])+rows('clearings','Panel',data['plots'])+[phases('enter'),phases('leave'),'}']
