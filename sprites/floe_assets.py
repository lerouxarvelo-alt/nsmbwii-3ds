"""Build the W3 moving ice shelves from the supplied stage and object files."""
import argparse
from hashlib import sha256
from math import cos, floor, pi, sin, sqrt
from pathlib import Path
from struct import unpack_from

if __package__:
    from .rider_assets import OBJECT, OUTPUT, load_wii, save, w
    from .rigid_assets import rigid_blob
else:
    from rider_assets import OBJECT, OUTPUT, load_wii, save, w
    from rigid_assets import rigid_blob
import wii


SOURCE = '57bf95623f048b07f6966e2d4654b6dcb07b5a2b09ed389a7ddf72279e7884bc'
# The suffix names height before width. The largest shelf alone halves yaw.
SHAPES = {0:'3x3', 2:'5x5', 4:'4x5', 5:'6x7', 6:'11x16', 7:'8x11', 10:'7x6'}


def routes():
    routes = []
    for level, area in ((3,2), (4,1)):
        data = load_wii(wii.STAGE/f'03-{level:02d}.arc')[f'course/course{area}.bin']
        sections = wii.blocks(data)
        paths = {}
        for row in wii.rows(sections[12], 8):
            num, start, count, flags = unpack_from('>BxHHH',row)
            nodes = [unpack_from('>2HffhH',sections[13], 16*i)
                     for i in range(start,start+count)]
            paths[num] = flags, nodes
        for row in wii.rows(sections[7], 16, b'\xff'*4):
            kind, x, y, bits, zone, layer = unpack_from('>3H2xIBB',row)
            if kind != 475:
                continue
            flags, nodes = paths[bits>>20 & 15]
            shape = bits&15
            initial = bits>>24
            if (shape not in SHAPES or not 2<=len(nodes)<=16 or initial>=len(nodes)
                    or (x,y)!=nodes[initial][:2] or flags!=2 or layer
                    or bits&0x000fffe0):
                raise ValueError(f'Unexpected ice shelf path near {x},{y}')
            for _, _, speed, acceleration, hold, mode in nodes:
                if not (0 < speed <= acceleration <= 2) or hold or mode:
                    raise ValueError('Expected continuous ice shelf motion')
            routes.append((level, area-1, zone, shape, initial, (bits>>4)&1, nodes))
    if len(routes)!=14 or {r[3] for r in routes}!=set(SHAPES):
        raise ValueError('Expected all 14 moving ice shelves')
    return routes


def plane(name):
    p = w.idx[name]
    width, height, fmt = w.get(p+28,'HHI')
    if fmt not in (1,3):
        raise ValueError('Expected I8 or IA8')
    data = p+w.u(w.data,p+16)
    stride = 2 if fmt==3 else 1
    columns = 8//stride
    def tex(u,v,a=False):
        x, y = floor(u*width)%width, floor(v*height)%height
        block = data+32*((y//4)*(width//columns)+x//columns)
        i = block+stride*((y%4)*columns+x%columns)
        return w.data[i if a else i+stride-1]/255.
    return tex


def byte(x):
    return min(255,max(0,round(x)))


def surface():
    """Bake the two GX environment layers into the static PICA material.

    The reverse-facing shell supplies the refraction behind the translucent
    core. Use the front projection of both layers to fit Gold's one sampler.
    The jagged crest has its own UVs and sits over the shell in 3D.
    """
    inside, distortion, cap, env, rim = map(plane,(
        'ice_inside','ice_outside','ice_ashiba_upper','ice_ashiba_env1','ice_ashiba_env2'))
    def sample(u,v,top):
        warp = distortion(u,v)-.5
        i = inside(.75*u+.2*warp,.75*v+.15*warp)
        spec = env(.84*u+.24*warp,.5)
        outer = (44+242*spec,70+318*spec,106+440*spec)
        inner = (288*i,76+648*i,255)
        a = (24+231*i)/255
        rgb = tuple(min(255,outer[k])*(1-a)+min(255,inner[k])*a for k in range(3))
        if top:
            # The cap and reflected highlight are projected by the
            # camera-space normal rather than the lower shell's UVs.
            s = abs((u-.5)*1.5+.5)
            s = 1-abs(1-s%2)
            t = abs(.45-v)
            bright = cap(s,t)
            mask = min(1.,1.5*cap(s,t,True))
            gloss = rim(.98*u+.16,.39+.22*v)
            edge = max(0.,1-4*v)
            crest = (100+154*bright+88*gloss+edge*82,
                     178+76*bright+116*gloss+edge*56,
                     202+52*bright+127*gloss+edge*27)
            rgb = tuple(crest[k]*mask+rgb[k]*(1-mask) for k in range(3))
        return tuple(byte(c) for c in rgb)
    return [[sample(x/127,(y%64)/63,y>=64) for x in range(128)] for y in range(128)]


def geometry(model):
    vertices, faces = [], []
    matrices = {w.u(w.data,p+16):w.get(p+112,'12f') for p in w.groups(model,1).values()}
    for k in (1,0,2):
        src, triangles = w.vertices(model,k)
        base = len(vertices)
        for bone,pos,norm,color,uv in src:
            m = matrices[bone]
            if any(abs(m[i])>1e-4 for i in (1,2,4,6,8,9)):
                raise ValueError('Expected translated, scaled ice layers')
            point = tuple(m[i*5]*pos[i]+m[i*4+3] for i in range(3))
            n = [norm[i]/m[i*5] for i in range(3)]
            length = sqrt(sum(c*c for c in n))
            normal = tuple(c/length for c in n)
            u,v = uv
            if k==2:
                v = .5*(1-normal[1])
            atlas = ((.5+127*u)/128,(.5+(64 if k==2 else 0)+63*v)/128)
            vertices.append((point, normal, atlas, color))
        faces.extend((base+a,base+c,base+b) for a,b,c in triangles)
    return vertices,faces


def motion():
    # The moving shelf starts with one execute of its spin function. The
    # original increments the binary angles before the first sine lookup.
    for name, amplitude, count in (('yaw',1024,64),('lowYaw',1024,64),
                                   ('pitch',700,128),('roll',256,128)):
        values = []
        for phase in range(count):
            angle = int(sin(phase*2*pi/count)*amplitude)
            if name=='lowYaw':
                angle >>= 1
            a = angle*2*pi/65536
            values.append('{%d,%d}'%(round(sin(a)*32767),round(cos(a)*32767)))
        yield f'constexpr Spin {name}[]={{'
        for i in range(0,count,8):
            yield '    '+','.join(values[i:i+8])+','
        yield '};'


def generate(out=OUTPUT):
    out = Path(out)
    out.mkdir(exist_ok=True,parents=True)
    raw = (OBJECT/'lift_ice_ashiba.arc').read_bytes()
    if sha256(raw).hexdigest()!=SOURCE:
        raise ValueError('Unexpected Object/lift_ice_ashiba.arc')
    blob, = load_wii(raw).values()
    w.load(blob)
    for group, name, offset in w.brres(blob):
        if group.startswith('Textures'):
            w.idx[name] = offset
    tracks = routes()
    lines = ['#pragma once','#include "WiiFloe.hpp"','namespace wii_floe {',*motion(),
             'constexpr Shape shapes[]={']
    img = surface()
    for shape,suffix in SHAPES.items():
        mesh,faces = geometry('lift_ice_ashiba_'+suffix)
        data,_ = rigid_blob(mesh,faces,img)
        name = f'WiiFloe{shape:02d}'
        save(out/(name+'.bcres'),data)
        height,width = (int(v)*16 for v in suffix.split('x'))
        mask = sum(1<<level for level in {r[0] for r in tracks if r[3]==shape})
        lines.append('    {"%s","Item/%s",%d,%d,%d,%d,%d,%s},'%(
            name,name,len(data),len(mesh),width,height,mask,str(shape==6).lower()))
    lines.append('};')
    rows = []
    for i,(level, area, zone, shape, initial, wobble, nodes) in enumerate(tracks):
        lines.append(f'constexpr Node path{i}[]={{')
        for x,y,speed,*_ in nodes:
            lines.append(f'    {{{x},{y},{speed:.8f}f}},')
        lines.append('};')
        rows.append('    {path%d,&shapes[%d],%d,%d,%d,%d,%d,%s},'%(
            i,list(SHAPES).index(shape),len(nodes),initial,0x300+level,area,zone,
            str(bool(wobble)).lower()))
    lines.extend(['constexpr Route routes[]={',*rows,'};','} // namespace wii_floe',''])
    save(out/'WiiFloeData.hpp','\n'.join(lines))


if __name__=='__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('out',nargs='?',type=Path,default=OUTPUT)
    generate(parser.parse_args().out)
