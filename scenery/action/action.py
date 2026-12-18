"""Repack the upper part of the existing map encounter atlas from Wii actor poses."""
from dataclasses import dataclass
import json
import math
from pathlib import Path
from struct import pack, unpack_from
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent),str(HERE.parent / 'routes')]
from events import Sheet, DEST
from host import compile_cpp, ROOT
from maps import mesh, u, get, brres
from model import multiply
from patches import Patch, arrange, resize, rgba_png
from player.atlas import Part, rotation, skeleton
from pose import trs
from projection import camera, parts, nodes, xyz
from verify import read_png
import motion

SIZE = 64
FOOT = (32,42)
MATERIALS = {
    'mat_kuribo_eye':1, 'mat_killer':2, 'mtSurrenderFlag':3, 'mtHole':4,
    'mat_bubble_body':5, 'mat_bubble_eye':6, 'mat_bubble_tail':7,
    'mat_bubble_fog_CS':7,'mtAntlion':9
}


@dataclass
class Crop:
    x: int
    y: int
    w: int
    h: int
    data: bytes


def crop(raw):
    points = [i for i, a in enumerate(raw[3::4]) if a >= 10]
    x = min(i % SIZE for i in points)
    y = min(i // SIZE for i in points)
    w = max(i % SIZE for i in points) + 1 - x
    h = max(i // SIZE for i in points) + 1 - y
    if not (x > 0 and y > 0 and x+w < SIZE and y+h < SIZE):
        raise ValueError(f'Pose crosses viewport {x} {y} {w} {h}')
    data = b''.join(raw[k:k+w*4] for k in range((SIZE*y+x)*4, (SIZE*(y+h)+x)*4, SIZE*4))
    return Crop(x-FOOT[0],y-FOOT[1],w,h,data)


class Frames:
    def __init__(self, name):
        self.source = Sheet(0)
        self.source.archive(name)
        self.name = name
        self.parts = {}
        self.clips = {}
        self.frames = []

    def clip(self,name):
        if name is None:
            return None
        if name not in self.clips:
            start = self.source.tracks[name]
            self.clips[name] = motion.Clip(mesh.data[start:],player=False)
        return self.clips[name]

    def pose(self, clip, tick, scale, yaw, pitch, dy=0, roll=0, tex=None, model=None, dx=0, uv=None):
        name = model or self.name
        key = (name,tuple(sorted((tex or {}).items())))
        if key not in self.parts:
            index = dict(self.source.indices)
            for before,after in key[1]:
                index[before] = index[after]
            part = Part(self.source.models[name],None,index)
            for i,(material,_,_,_) in enumerate(part.model.calls()):
                n,slots=part.model.material(material)
                head,vertices,tri = part.shapes[i]
                mat = MATERIALS.get(n,0)
                part.shapes[i] = (head[:12]+pack('<I',mat)+head[16:],vertices,tri)
            self.parts[key] = part
        part = self.parts[key]
        rig,_ = skeleton(part.model,self.clip(clip),tick)
        view = rotation(yaw)
        if roll:
            view=multiply(trs((1,1,1,0,0,roll,0,0,0)),view)
        cam = pack('<4f',scale,FOOT[0]+dx,FOOT[1]+dy,pitch)
        if not uv:
            return list(part.draw(view,rig,cam))
        # Animated texture transforms belong to the current layer only.
        original=part.shapes
        part.shapes=[]
        try:
            for head,vs,idx in original:
                group=unpack_from('<I',head,12)[0]
                if group in uv:
                    size,du,dv=uv[group]
                    vs=[(j,p,n,c,((a-.5)*size+.5+du,(b-.5)*size+.5+dv)) for j,p,n,c,(a,b) in vs]
                part.shapes.append((head,vs,idx))
            return list(part.draw(view,rig,cam))
        finally:
            part.shapes=original

    def texture_track(self,name):
        p=next(p for g,k,p in brres(mesh.data) if g.startswith('AnmTexSrt') and k==name)
        end=get(p+32,'H')[0]
        group=p+u(mesh.data,p+16)
        mat=group+u(mesh.data,group+36)
        slot=mat+u(mesh.data,mat+12)
        code=u(mesh.data,slot)
        if code not in (0x1f7,0x39d):
            raise ValueError('Unexpected scale or scroll curve')
        pos=slot+(8 if code==0x1f7 else 4)
        return motion.channel(mesh.data,pos+u(mesh.data,pos),3,end),end

    def frame(self, layers, shadow=0, dx=0, dy=0):
        self.frames.append(pack('<I4f',len(layers),shadow,FOOT[0]+dx,FOOT[1]+dy,2.5) + b''.join(layers))

    def render(self,raw=False,high=False):
        raw_images=raw
        textures=self.source.scene.tex
        command=(pack('<I',len(textures))+b''.join(textures.values())+
                 pack('<I',len(self.frames))+b''.join(self.frames))
        exe=compile_cpp(HERE/'action_light.cpp',ROOT/'raster.cpp')
        raw=subprocess.check_output([str(exe)]+(['--2x'] if high else []),input=command)
        span=SIZE*SIZE*(16 if high else 4)
        if len(raw)!=span*len(self.frames):
            raise ValueError('Wrong frame count')
        frames=[raw[i:i+span] for i in range(0,len(raw),span)]
        return frames if raw_images or high else list(map(crop,frames))


def enemies(world,high=False):
    arc=('', 'kuribo','cobAntlion','bros','pukupuku','pakkun_walk','killer','jugem','bubble')[world]
    a=Frames(arc)
    if world in (2,8):
        tex_curve,end=a.texture_track(arc)
    # Eight patrol poses, four close reactions and two retreat poses.
    for i in range(14):
        walk,alert=i<8,8<=i<12
        phase=math.sin(i*math.pi/4)
        if world==1:
            if walk:
                seq,t='walk',7.5*i
            elif alert:
                seq,t='walk',(12,17,21,28)[i-8]
            else:
                seq,t='damage',(5,19)[i-12]
            layer=a.pose(seq,t,1.24,28 if walk else (10 if i==8 else 47),13,
                         roll=0 if walk else (9,2,-4,-11,0,0)[i-8],
                         tex={'kuribo_eye.0':'kuribo_eye.1'} if i==5 else None)
            a.frame(layer,9 if walk else 8)
        elif world==2:
            t=(50,50,50,50,50,50,50,50,21,31,40,50,25,14)[i]
            a.frame(a.pose('cobAntlionAppear',t,.380+.012*phase,45*i,45,-7,uv={9:(1,0,-tex_curve(end*(i%8)/8))}))
        elif world==3:
            seq,t=('walk',4*i) if walk else ('throw',(4,17,26,36)[i-8]) if alert else ('dead',4*(i-11))
            a.frame(a.pose(seq,t,.63,39,14,-1,tex={'bros_all.0':'bros_all.3'}),8)
        elif world==4:
            seq,t=('fly',i*4) if walk else ('swim',(0,8,18,29,35,50)[i-8])
            roll=phase*7 if walk else (12,18,3,-15,-54,-117)[i-8]
            a.frame(a.pose(seq,t,1.16,54,13,-11,roll),8)
        elif world==5:
            if walk:
                seq,t='walk',i*4
            elif alert:
                seq,t=('attack_st',32) if i==8 else ('attack',(3,11,24)[i-9])
            else:
                seq,t='dead',4*(i-11)
            a.frame(a.pose(seq,t,.64 if walk else .46,62,19,-1),8)
        elif world==6:
            t=i*6 if walk else (0,10,23,28,34,45)[i-8]
            a.frame(a.pose('search',t,1.10,53 if walk else 38,11,-10,
                         phase*4 if walk else (12,21,6,-5,-42,-115)[i-8]),8)
        elif world==7:
            seq,t=('cs_wait',7.5*i) if walk else ('throw',(4,11,17,28)[i-8]) if alert else ('dead',4*(i-11))
            layer=a.pose(seq,t,.57,32,9,-7)
            layer+=a.pose('cloud_wait',7.5*(i%8),.72,32,9,-7,model='cloud')
            a.frame(layer,7)
        else:
            turn=phase*10 if walk else (12,0,-19,-25,-56,-120)[i-8]
            layer=a.pose(None,0,1.14,23+9*phase,9,-11,turn,uv={5:(tex_curve(end*(i%8)/8),0,0)})
            for k in (1,2):
                layer+=a.pose(None,0,1.-.24*k,5,8,-7+4*k,turn,model='bubble_tail',dx=k*phase*.85)
            a.frame(layer)
    return a.render(high=high)


def banners(scale=.23,count=10,high=False):
    a=Frames('cobSurrender')
    flap='cobSurrenderFlap'
    clock=(a.clip(flap).end+1)//3
    for i in range(count):
        layers=a.pose(flap,clock*i/count,scale,7,26)
        a.frame([p for p in layers if unpack_from('<I',p,12)[0]==3])
    layers=a.pose(flap,0,scale,7,26)
    a.frame([p for p in layers if unpack_from('<I',p,12)[0]!=3])
    a.frame(layers)
    return a.render(high=high)


def fit(width,height,crops):
    sizes=[(k,r.w-1,r.h-1) for k,r in enumerate(crops)]
    for order in (lambda v:v[2],lambda v:v[1],lambda v:max(v[1:]),
                  lambda v:v[1]*v[2],lambda v:sum(v[1:]),lambda v:min(v[1:])):
        pos=arrange(width-1,height-1,sorted(sizes,key=order,reverse=True))
        if pos:
            return [(pos[i][0],pos[i][1]) for i in range(len(crops))]
    return None


def peach(high=False):
    # Use the actual triangulated pennant from the castle spire. The three
    # visible towers have separate phases on the unused patrol panes.
    a=Frames('cobPeachCastle')
    motion='cobPeachCastleFlag'
    c=a.clip(motion)
    roots=[c.at('Flag'+ch+'0',0)[6:] for ch in 'ACE']
    for i in range(4):
        a.frame(a.pose(motion,i*c.end/4,.3,0,41,dy=61)[:1])
    frames=a.render(high=high)
    return frames,roots


def gate(high=False):
    # Use only fragments that actually change from the closed gate. Each
    # crop covers the original bars, but leaves the stone arch untouched.
    name='cobKoopaCastle'
    a=Frames(name)
    for tick in (0,21,36,49,74):
        a.frame(a.pose(name+'Open',tick,.332,0,41,dy=-15))
    first,*frames=a.render(raw=True,high=high)
    mult=2 if high else 1
    def changes(i,f):
        return any(abs(f[i+j]-first[i+j])>10 for j in range(3))
    crops=[]
    for frame in frames:
        out=bytearray()
        for y in range(23*mult,48*mult):
            for x in range(16*mult,48*mult):
                p=4*(y*SIZE*mult+x)
                if changes(p,frame):
                    # The projected gate is in the shadow of the large
                    # arch. Match the warmer, dimmer world lighting here.
                    red,green,blue,alpha=frame[p:p+4]
                    out.extend((int(red*.64),int(green*.55),int(blue*.6),alpha))
                else:
                    out.extend((0,0,0,0))
        raw=resize(Patch(0,0,32*mult,25*mult,out),26*mult,20*mult)
        crops.append(Crop(-16,-4,26*mult,20*mult,raw))
    return crops


def paste(sheet,stride,rows,positions,addx=0,addy=0):
    if not positions or len(rows)!=len(positions):
        raise ValueError('Map actions do not fit the reserved strip')
    tiles=[]
    for pic,(u,v) in zip(rows,positions):
        u+=addx
        v+=addy
        if u<1 or u+pic.w>=stride or v<1 or v+pic.h>=len(sheet)//(stride*4):
            raise ValueError('Action crop crossed texture guard')
        for j in range(pic.h):
            start=((v+j)*stride+u)*4
            sheet[start:start+4*pic.w]=pic.data[4*pic.w*j:4*pic.w*(j+1)]
        tiles.append([u,v,pic.x,pic.y,pic.w,pic.h])
    return tiles



# Angles from closed to fully open. Zero reuses the static map plate so
# the four slots can all hold useful intermediate states.
DOOR_TICKS = (0,8,16,26,55)


def portals(sheet):
    for name,row_x,from_top in (('cobCastle',1,2),('cobToride',113,1)):
        actor=Frames(name)
        for tick in DOOR_TICKS:
            actor.frame(actor.pose(name+'Open',tick,.19,0,41))
        closed,*frames=actor.render(raw=True)
        for i,pixels in enumerate(frames):
            for y in range(14):
                for x in range(26):
                    src=((FOOT[1]+y-from_top)*SIZE+FOOT[0]+x-13)*4
                    dst=4*((81+y)*256+row_x+28*i+x)
                    change=max(abs(closed[src+k]-pixels[src+k]) for k in range(3))
                    r,g,b,a=pixels[src:src+4]
                    # This moving mask is per pose to keep the original
                    # masonry at full resolution as each door swings away.
                    sheet[dst:dst+4]=bytes((round(.88*r),round(.87*g),round(.95*b),
                                            min(a,max(0,(change-1)*16))))


def atlas():
    src=json.loads((DEST/'events.json').read_text())['worlds']
    records=[]
    for w in range(1,9):
        sheet=bytearray(read_png(DEST/f'W{w}.png',128,128,4))
        sheet[:128*96*4]=bytes(128*96*4)
        frames=enemies(w)
        if w==1:
            if len(src['1']['patrols'])!=1:
                raise ValueError('W1 pennants require patrol slots 1..3')
            # Preserve the eight fixed chase UVs in the first rescue scene.
            uv=[(16+32*(i%4)+f.x,28+32*(i//4)+f.y) for i,f in enumerate(frames[:8])]
            if any(min(f.x+15,f.y+27)<0 or max(15+f.x+f.w,27+f.y+f.h)>30 for f in frames[:8]):
                raise ValueError('Goomba no longer fits the chase cell')
            row=paste(sheet,128,frames[:8],uv)
            red,roots=peach()
            # The damage clip stays flattened from frame 5 onward.
            tail=frames[8:13]+red
            cells=paste(sheet,128,tail,fit(128,32,tail),addy=64)
            row.extend(cells[:5]+cells[4:5])
            pennants=cells[5:]
        else:
            if w==8:
                if len(src['8']['patrols'])!=3:
                    raise ValueError('The final gate requires patrol slot 3')
                frames+=gate()
            cells=paste(sheet,128,frames,fit(128,96,frames))
            row=cells[:14]
            if w==8:
                bars=cells[14:]
        records.extend(row)
        (DEST/f'Action{w}.png').write_bytes(rgba_png(128,128,sheet))
    strip=bytearray(read_png(DEST/'Props.png',256,96,4))
    for j in range(32):
        strip[1024*j+512:1024*(j+1)]=bytes(512)
    portals(strip)
    cloth=banners()
    flags=paste(strip,256,cloth,fit(128,32,cloth),addx=128)
    for f in flags:
        f[1]+=416
    (DEST/'ActionProps.png').write_bytes(rgba_png(256,96,strip))
    return dict(poses=records,pennants=pennants,bars=bars,flags=flags),roots


def structure_boxes(roots):
    # Sample the same baked world detail behind the animated silhouette.
    # Extend the roof and sides far enough to cover the compressed pose.
    boxes=[]
    for w in range(1,9):
        places={}
        for region,m in parts(w):
            cam=camera(w,region)
            for key,mat in nodes(m).items():
                if key not in ('cobCastle','cobToride','cobPeachCastle','cobKoopaCastle'):
                    continue
                center=xyz(mat)
                x,y=cam.pixel(center)
                if key=='cobPeachCastle':
                    tips=[cam.pixel(tuple(p+q for p,q in zip(center,offset))) for offset in roots]
                elif key=='cobKoopaCastle':
                    gate_root=[x,y]
                else:
                    castle=key=='cobCastle'
                    r=math.ceil((106 if castle else 87)*cam.scale)+2
                    top=math.ceil((182 if castle else 149)*cam.scale)+(4 if castle else 10)
                    base=round(60*cam.scale)
                    tw=1<<(cam.width-1).bit_length()
                    th=1<<(cam.height-1).bit_length()
                    if x-r<0 or y-top<0 or x+r>tw or y+base>th:
                        raise ValueError('Landmark outside the map')
                    places[int(castle)]=[x-r,y-top,r*2,top+base,base,tw,th]
        boxes.extend([places[0],places.get(1,[0]*7)])
    return boxes,tips,gate_root


def curves():
    f=Frames('cobSurrender')
    c=f.clip('cobSurrenderAppear')
    growth=[]
    for i in range(c.end+1):
        root=c.at('skl_root',i)
        yaw=c.at('flag_start',i)[4]
        growth.append([round(100*root[1]),round(-root[7]*.23*math.cos(math.radians(26))),
                       max(0,round(100*math.cos(math.radians(yaw))))])
    shake=[]
    for name in ('cobToride','cobCastle'):
        f=Frames(name)
        c=f.clip(name+'Shake')
        shake.append([[round(v*1000) for v in c.at(name,t)[:2]] for t in range(c.end+1)])
    # Select by angular proximity to the four sampled door poses already
    # in the map-motion strip. Preserve the source anticipation and recoil.
    def angles(kind,n):
        c=f.clip('cobCastle'+kind)
        samples=f.clip('cobCastleOpen')
        frames=[samples.at('LeftDoor',t)[4] for t in DOOR_TICKS]
        return [min(range(len(frames)),key=lambda k:abs(frames[k]-c.at('LeftDoor',t*c.end/n)[4])) for t in range(n+1)]
    enter=angles('Open',18)
    exit_sequence=angles('Out',16)+angles('Close',11)[1:]
    if [len(k) for k in shake]!=[17,51] or len(growth)!=31:
        raise ValueError('Unexpected landmark animation duration')
    return shake,growth,enter,exit_sequence


def emit():
    tables,roots=atlas()
    boxes,tips,gate_root=structure_boxes(roots)
    shake,growth,enter,exit_sequence=curves()
    text=['// Derived from the disc models in scenery/action/action.py',
          'namespace action_data {',
          'struct Cell {unsigned short u,v; signed char dx,dy; unsigned char w,h;};',
          'struct Building {short x,y,w,h,base,tw,th;};',
          'struct Mast {unsigned char height,offset,width;};']
    def array(t,k,rows):
        text.append('static constexpr '+t+' '+k+'[]={')
        text.extend('    {'+','.join(map(str,row))+'},' for row in rows)
        text.append('};')
    for key,rows in tables.items():
        array('Cell',key,rows)
    array('Building','buildings',boxes)
    array('Pixel','tips',tips)
    array('Pixel','gate',[gate_root])
    array('Pixel','tower',shake[0])
    array('Pixel','castle',shake[1])
    array('Mast','growth',growth)
    for key,row in (('opening',enter),('closing',exit_sequence)):
        text.append('static constexpr unsigned char '+key+'[]={'+','.join(map(str,row))+'};')
    text.append('}')
    (DEST/'Action.inc').write_text('\n'.join(text)+'\n')
    print('Actions:',len(tables['poses']),'encounter poses,',len(tables['flags']),
          'flag parts,',len(boxes)-1,'building animations, home pennants and portcullis')


if __name__=='__main__':
    emit()
