"""Sample Wii map event animations into unused space on the two player sheets."""
import json
import math
import sys
import subprocess
from pathlib import Path
from struct import pack, unpack_from
import zlib

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from host import ROOT, CACHE, compile_cpp
from maps import load, mesh, get, u
from events import Sheet
from player.atlas import Part, rotation, skeleton
from projection import CAMERAS, camera, nodes, parts, xyz
import motion

DEST = CACHE / 'events'
WIDTH, HEIGHT, START = 256, 96, 416


def png(width, height, pixels):
    def chunk(name, data):
        return pack('>I',len(data)) + name + data + pack('>I',zlib.crc32(name+data))
    if len(pixels) != width*height*4:
        raise ValueError('Incorrect RGBA sheet length')
    stride = width*4
    raw = b''.join(b'\0'+pixels[i:i+stride] for i in range(0,len(pixels),stride))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR',pack('>IIBBBBB',width,height,8,6,0,0,0))
            + chunk(b'IDAT',zlib.compress(raw,9)) + chunk(b'IEND',b''))


def course_tints():
    """Read the animated course marker colour from the original CLR0 track."""
    colors = {}
    for group, title, header in load('cobCourse'):
        if not group.startswith('AnmClr') or title not in ('cobCourseClear','cobCourseOpen'):
            continue
        table = header + u(mesh.data, header+16)
        if u(mesh.data, table+4) != 1:
            raise ValueError('Expected one course marker material')
        material = table + u(mesh.data, table+36)
        if get(material+4, 'II') != (256,255):
            raise ValueError('Unexpected CLR0 course marker channel')
        start = material + 12 + u(mesh.data, material+12)
        end, = get(header+32, 'H')
        # The red open loop fades back to a dim red at its last key.
        colors[title] = max((get(start+t*4,'3B') for t in range(end+1)), key=sum)
    return colors

def positions(clips):
    """Locate event sprites with the same authored landmark matrices as the map."""
    names = {'cobCastle':'castle','cobToride':'tower','cobKoopaShip90':'ship'}
    result = {}
    for world in range(1,9):
        placed = result[str(world)] = {}
        for region, model in parts(world):
            cam = camera(world, region)
            for name, matrix in nodes(model).items():
                key = names.get(name)
                if not key:
                    continue
                x, y = cam.pixel(xyz(matrix))
                clip = clips[key]
                px, py = clip['pivot']
                zoom = cam.scale / (.267 if key == 'ship' else .19)
                shift = 35*math.cos(math.radians(cam.degrees))*cam.scale if key=='ship' else 0
                placed[key] = [x-round(px*zoom),y-round(py*zoom+shift),
                               round(clip['w']*zoom),round(clip['h']*zoom)]
    return result


def bridge():
    """A moving crop on the existing bridge patch follows the 16 CHR0 landings."""
    items = load('CS_W8')
    pos = next(p for group, name, p in items if name=='Rbridge' and group.startswith('AnmChr'))
    clip = motion.Clip(mesh.data[pos:],player=False)
    left, top, width, height = 168, 232, 104, 240
    center = clip.at('Rbridge',0)[6:]
    steps = []
    for i in range(16):
        bone = 'bridge%02d' % i
        # All planks rise from -400. Ignore their tiny overshoot and settle.
        tick = next(t for t in range(clip.end+1) if clip.at(bone,t)[7] > -1)
        offset = clip.at(bone,clip.end)[6:]
        x, y = CAMERAS[8].pixel(tuple(a+b for a,b in zip(center,offset)))
        steps.append(dict(tick=tick,x=x,y=y))
    for i, step in enumerate(steps):
        boundary = (step['y']+steps[i+1]['y'])//2-top if i<15 else 0
        step['height'] = max(0,min(height,boundary))
    return dict(duration=clip.end,rect=[left,top,width,height],landings=steps)


def marker_tex(ia8, tint):
    """Combine the material colour with the IA8 highlight into 4x4 RGBA8 tiles."""
    width,height,fmt,length,_,_ = unpack_from('<6I',ia8)
    if fmt!=3 or length!=width*height*2:
        raise ValueError('Expected IA8 course marker texture')
    raw = bytearray(pack('<6I',width,height,6,length*2,0,0))
    for offset in range(24,24+length,32):
        ar, gb = bytearray(), bytearray()
        for i in range(offset,offset+32,2):
            alpha, light = ia8[i:i+2]
            r,g,b = [min(255, value+light) for value in tint]
            ar.extend((alpha,r))
            gb.extend((g,b))
        raw.extend(ar)
        raw.extend(gb)
    return bytes(raw)


class Frames:
    def __init__(self):
        self.image = bytearray(WIDTH*HEIGHT*4)
        self.high = bytearray(WIDTH*HEIGHT*16)
        self.clips = {}
        self.exe = compile_cpp(ROOT/'player'/'walker.cpp', ROOT/'raster.cpp',
                               ROOT/'player'/'effects.hpp')

    @staticmethod
    def draw(sheet, part, model, clip, frame, scale, yaw, pitch):
        matrices,_ = skeleton(model,clip,frame)
        camera = pack('<4f',scale,128,128,pitch)
        layers = list(part.draw(rotation(yaw),matrices,camera))
        images = sheet.scene.tex
        return pack('<II',len(images),len(layers)) + b''.join(images.values()) + b''.join(layers)

    def blit(self, raw, u0, v0, width, height, origin, multiplier):
        # Each model renders into its own large viewport. Crop afterwards so
        # a swinging door cannot overwrite a neighbouring animation cell.
        target = self.image if multiplier==1 else self.high
        pitch = WIDTH*multiplier*4
        x, y = (128-origin[0])*multiplier, (128-origin[1])*multiplier
        count = width*multiplier*4
        for i in range(height*multiplier):
            start=(y+i)*pitch+x*4
            dest=(v0*multiplier+i)*pitch+u0*multiplier*4
            target[dest:dest+count] = raw[start:start+count]

    def door_mask(self, rect, step, count):
        """Keep unchanged tower walls and stairs at the baked map's resolution."""
        for scale, target in ((1,self.image),(2,self.high)):
            x,y,w,h = [value*scale for value in rect]
            offsets = [((y*WIDTH*scale+x)+i*step*scale)*4 for i in range(count)]
            def locations(i,j):
                return [(j*WIDTH*scale+i)*4+start for start in offsets]
            keep = set()
            for j in range(h):
                for i in range(w):
                    samples = [target[p:p+4] for p in locations(i,j)]
                    if any(max(c)-min(c)>2 for c in zip(*samples)):
                        keep.add((i,j))
            for j in range(h):
                for i in range(w):
                    if (i,j) in keep:
                        continue
                    edge = any((a,b) in keep for a in range(i-scale,i+scale+1)
                               for b in range(j-scale,j+scale+1))
                    for p in locations(i,j):
                        target[p+3] = target[p+3]//2 if edge else 0

    def sample(self, key, model_name, clip_name, times, rect, step, origin, scale,
               yaw=0, pitch=41, tints=None):
        source = Sheet(0)
        source.archive(model_name)
        model = source.models[model_name]
        animation = motion.Clip(mesh.data[source.tracks[clip_name]:],player=False) if clip_name else None
        u0,v0,w,h = rect
        if u0+step*(len(times)-1)+w >= WIDTH or v0+h >= HEIGHT:
            raise ValueError('Frame exceeds atlas ' + key)
        part = Part(model,None,source.indices)
        if tints:
            key_tex = (model_name,'CO_CourseColor')
            original = source.scene.tex[key_tex]
        for i, time in enumerate(times):
            if tints:
                source.scene.tex[key_tex] = marker_tex(original,tints[i])
            zoom = scale[i] if isinstance(scale,tuple) else scale
            packet = self.draw(source,part,model,animation,time,zoom,yaw,pitch)
            result = subprocess.check_output([str(self.exe),'256'],input=packet)
            cut = 256*256*4
            if len(result)!=cut*5:
                raise ValueError('Unexpected walker output')
            for resolution,chunk in ((1,result[:cut]),(2,result[cut:])):
                self.blit(chunk,u0+i*step,v0,w,h,origin,resolution)
        if key in ('castle','tower'):
            self.door_mask(rect,step,len(times))
        self.clips[key] = dict(source=model_name, motion=clip_name, frames=list(times),
                               x=u0,y=START+v0,w=w,h=h,step=step,pivot=list(origin))

    def build(self):
        self.sample('raise','cobSurrender','cobSurrenderAppear',(5,13,22,27),
                    (129,1,30,30),32,(5,27),(.266,.244,.257,.28),yaw=6,pitch=24)
        self.sample('ship','cobKoopaShip','cobKoopaShipFloat',(0,67.5,135,202.5),
                    (1,33,62,46),64,(27,30),.267,yaw=90)
        self.sample('castle','cobCastle','cobCastleOpen',(0,12,21,43),
                    (1,81,26,14),28,(13,4),.19)
        self.sample('tower','cobToride','cobTorideOpen',(0,12,21,43),
                    (113,81,26,14),28,(13,4),.19)
        tints = course_tints()
        self.sample('point','cobCourse',None,(0,0),
                    (225,81,14,14),16,(7,7),.196,
                    tints=[tints['cobCourseOpen'],tints['cobCourseClear']])
        self.clips['point']['states'] = ['open','clear']
        return self

    def save(self):
        DEST.mkdir(exist_ok=True,parents=True)
        for mult, pixels, suffix in ((1,self.image,''),(2,self.high,'@2x')):
            (DEST/('Props'+suffix+'.png')).write_bytes(png(WIDTH*mult, HEIGHT*mult, pixels))
        data = dict(atlasWidth=256,atlasHeight=512,patch=[0,START,WIDTH,HEIGHT],
                    clips=self.clips,positions=positions(self.clips),bridge=bridge())
        (DEST/'Props.json').write_text(json.dumps(data,indent=2)+'\n')


if __name__ == '__main__':
    Frames().build().save()
