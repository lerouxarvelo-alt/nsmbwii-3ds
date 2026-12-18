"""Bake Wii castle walls into the native 3DS Shiro and Boss_Normal models."""
from math import exp
from struct import pack, pack_into, unpack_from
import subprocess

import backdrops as b
from reef import meshes
from keep import _light


ARCHIVES = tuple(f'bg{layer}_{code}.arc' for code in ('4002','2A02','3402') for layer in ('A','B'))


def model_pair(code):
    atlas = []
    near = b.ModelSource('bgA_'+code,atlas,ARCHIVES)
    far = b.ModelSource('bgB_'+code,atlas,ARCHIVES)
    return atlas,near,far


def strips(data, shape, rectangles):
    """Update existing geometry in place, never crossing a native buffer.

    Each rectangle stores x, y, width, height, depth and four UV limits.
    Inputs use an upward Y axis like the transformed Wii mesh.
    """
    vertices,offset,fmt,size = shape
    if fmt not in (0x1401,0x1403) or vertices.step not in (20,24,32,36):
        raise ValueError('Unexpected castle mesh layout')
    indexes = []
    if len(rectangles)*4 > len(vertices):
        raise ValueError('Too many castle vertices')
    for i,(x,y,w,h,z,u0,u1,v0,v1) in enumerate(rectangles):
        for j,(a,c) in enumerate(((0,0),(1,0),(0,1),(1,1))):
            at = vertices[4*i+j]
            pack_into('<3f',data,at,x+a*w,y+c*h,z)
            if vertices.step >= 32:
                pack_into('<3f',data,at+12,0,0,1)
            pack_into('<2f',data,at+(24 if vertices.step>=32 else 12),
                      u1 if a else u0,v1 if c else v0)
            if vertices.step in (24,36):
                pack_into('<4B',data,at+vertices.step-4,255,255,255,255)
        indexes.extend(4*i+k for k in (1,2,0,1,3,2))
    layout = 'B' if fmt==0x1401 else 'H'
    raw = pack(f'<{len(indexes)}{layout}',*indexes)
    if len(raw)>size:
        raise ValueError('Too many castle triangles')
    data[offset:offset+size] = raw+bytes(size-len(raw))


def shade(page,source,index,project,weight,clip=None):
    """Retain the Wii mesh normals, baked vertex light and diffuse UVs."""
    _,image,s,t,vertices,triangles = source.draw[index]
    mapped = []
    for pos,normal,color,uv,*_ in vertices:
        factors = weight(pos,normal) if callable(weight) else weight
        rgb = tuple(min(255,max(0,round(gain*c))) for gain,c in zip(factors,color))
        mapped.append((project(*pos),normal,uv,rgb+(color[3],)))
    page.add(image,s,t,81,mapped,triangles,clip)


def shadow(atlas,image,strength):
    """The dark decal textures carry coverage in I8 or in IA8 alpha."""
    raw = atlas[image]
    w,h,fmt,size,_,_ = unpack_from('<6I',raw)
    result = bytearray()
    if fmt not in (1,3):
        raise ValueError('Unexpected shadow format')
    for y0 in range(0,h,4):
        for x0 in range(0,w,4):
            for y in range(y0,y0+4):
                for x in range(x0,x0+4):
                    if fmt==1:
                        offset = (y//4*(w//8)+x//8)*32+y%4*8+x%8
                    else:
                        offset = (y//4*(w//4)+x//4)*32+(y%4*4+x%4)*2
                    result += bytes((round(raw[24+offset]*strength),0))
    atlas[image] = pack('<6I',w,h,3,len(result),0,0)+result


def court_sheets():
    atlas,fog,room = model_pair('2A02')
    # The stone crest and its grating occupy the middle arch. Gold has
    # separate samplers for an opaque wall and a cutout window.
    for title,amount in (('hashira_kage',.35),('kagishadow',.53),
                         ('madoshadow',.64),('togeshadow',.65)):
        shadow(atlas,room.images['B_shiroboss_'+title],amount)

    def leather(pos,_):
        gain = max(.36,min(1.,.88-pos[1]*.003))
        return gain*.96,gain*.90,gain*1.09
    def stud(pos,_):
        gain = max(.29,min(.79,.52-pos[1]*.003))
        return gain,gain*.97,gain*1.07

    def half(x0):
        page = b.Band(512,512)
        def view(x,y,z):
            return (x-x0)*512/360,256-y*2,z
        shade(page,room,4,view,leather)
        shade(page,room,5,view,leather)
        page.project(room,[7],0,view)
        shade(page,room,6,view,stud)
        page.project(room,[3],0,view)
        shade(page,room,2,view,(.7,.63,.82))
        return page

    key = b.Band(128,256)
    def gate(x,y,z):
        return x+64,128-y,z
    key.project(room,[9],0,gate)
    shade(key,room,10,gate,(.59,.5,.8))
    shade(key,room,11,gate,(.69,.62,.81))
    key.project(room,[8,12],0,gate)

    arch = b.Band(128,128)
    def cornice(x,y,z):
        return 64+x*128/120,96-y,z
    for i in (1,0):
        shade(arch,room,i,cornice,(.94,.85,1.20))
    return atlas,{'Wall01':(half(-360),.64),'Roof02':(half(0),.64),
                  'Roof01':(arch,.52),'Window01':(key,.48)}


def court_frame(data):
    # A second, unrelated house shares this CGFX. Retain that model and
    # all its native geometry. In the castle, the roof nodes have offsets
    # from the wall node, so assign both to the wall's rigid base.
    parts = list(meshes(data))
    if len(parts)!=13:
        raise ValueError('Unexpected Boss_Normal shape count')
    for at,expected in ((0x1ee4,1),(0x20f0,2)):
        def ptr(p):
            return p+unpack_from('<i',data,p)[0]
        joint = ptr(ptr(ptr(at+48))+4)
        if data[at+4:at+8]!=b'SOBJ' or unpack_from('<I',data,joint)[0]!=expected:
            raise ValueError('Unexpected Boss_Normal roof joint')
        pack_into('<I',data,joint,7)
    # Roof02 normally covers the house window. Here its sheet holds
    # the right half of the wall behind the grating. Draw it first.
    if data[0x748+37]!=175:
        raise ValueError('Unexpected Boss_Normal roof priority')
    data[0x748+37] = 99
    # Gold places this scene at x512 and y-496. The crest sits at the
    # center of the 22-tile floor and sixteen units above camera center.
    # Include the trailing panel behind the approach, which is visible
    # before the stone wall comes down.
    quads = [[] for _ in parts[:7]]
    for x in (-560,160):
        quads[6].append((x-360,-48,360,256,-164,.002,.998,.002,.998))
        quads[1].append((x,-48,360,256,-164,.002,.998,.002,.998))
        quads[5].append((x-64,-48,128,256,-154,0,1,0,1))
        for dx in range(-360,360,120):
            quads[0].append((x+dx-60,48,120,128,-144,0,1,0,1))
    # Gold adds twelve extra scene units below the Wii viewport.
    # The original sheets end at y=-128. Mirror just that hidden margin
    # below the floor, without stretching the wall or moving the crest.
    for x in (-560,160):
        quads[6].append((x-360,-64,360,16,-164,.002,.998,.0645,.002))
        quads[1].append((x,-64,360,16,-164,.002,.998,.0645,.002))
    quads[0].append((460,48,120,128,-144,0,1,0,1))
    for i,rects in enumerate(quads):
        strips(data,parts[i],rects)


def build_court():
    atlas,pages = court_sheets()
    path = b.generate('Boss_Normal','WBrickCourt',atlas,pages)
    data = bytearray(path.read_bytes())
    court_frame(data)
    path.write_bytes(data)
    return path


def fire_sheets():
    atlas,near,far = model_pair('4002')
    _light(atlas,near.images['B_shiro_yogan_candlefire'],
           lambda v:(173+69*v,45+77*v,33+44*v,.93))
    shadow(atlas,near.images['B_shiro_yogan_hashira_kage'],.36)

    # The Wii capture has a slight warm bias on this stone. Shift
    # both RGB565 endpoints in each CMPR block by one red and two
    # green steps while preserving its interpolation and indices.
    image = far.images['B_shiro_yogan_kabe']
    raw = bytearray(atlas[image])
    if unpack_from('<4I',raw)!=(256,256,14,32768):
        raise ValueError('Unexpected wall texture')
    for p in range(24,len(raw),8):
        for off in (p,p+2):
            value = unpack_from('>H',raw,off)[0]
            if value<0xf000 and ((value>>5)&63)<62:
                pack_into('>H',raw,off,value+0x0840)
    atlas[image] = bytes(raw)

    def front(x,y,z):
        return 64+x,(176-y)*512/336,z
    def mid(x,y,z):
        return x*256/144,(176-y)*512/336,z
    def rear(x,y,z):
        return 128+x*256/480,128-y*.8,z
    def firelight(p,n):
        x,y,z=p
        glow = exp(-(x*x+(y-73)**2)/1570)
        return .71+1.28*glow,.68+.92*glow,.73+.48*glow

    torch = b.Band(128,512)
    for i in (2,3):
        shade(torch,near,i,front,firelight)
    shade(torch,near,4,front,(.43,.31,.09))
    torch.project(near,[0],0,front)

    arches = b.Band(256,512)
    arches.project(near,[7],0,mid)
    shade(arches,near,6,mid,(.77,.68,.73))

    wall = b.Band(256,256)
    shade(wall,far,1,rear,(1.,.89,.76))
    shade(wall,far,1,lambda x,y,z:rear(x,256-y,z),(.92,.87,.79))

    smoke = b.Band(256,128)
    smoke.quad(near.images['B_shiro_yogan_fog'],(0,0,256,128))
    return (atlas,{'LargePillarFront':(torch,.51),'PillarFront':(arches,.51),
                   'ASmoke01':(smoke,.65)},wall,near.images['B_shiro_yogan_candlelight'])


def warm_stone(base):
    """Quantize low-light brick in differential ETC1 mode.

    Two independently rounded 4-bit endpoints could make neighboring
    blocks visibly alternate red and green. Preserve luminance, selector
    tables and microdetail with a single warm 5-bit interval instead.
    """
    if base&2:
        raise ValueError('Unexpected differential input')
    def endpoint(bit):
        r,g,b = ((base>>(bit+offset))&15 for offset in (16,8,0))
        value = (77*r+150*g+29*b)*17/256
        return max(0,min(30,round((value-2.48)*31/255)))
    k = endpoint(12)
    d = endpoint(8)-k
    if d<-4 or d>3:
        return base
    return (base&255)|2|(((k+1)<<3|d&7)<<24)|((k<<3|d&7)*0x10100)


def fire_wall(data,atlas,band):
    """Gold stores this surface in ETC1, its stereo copy in RGB565."""
    slots = b.pages(data)
    wall = slots['dv_Shiro_Yogan_Wall01']
    stereo = slots['dv_Shiro_Yogan_Wall01Volume3D']
    if (wall.fmt,wall.width,wall.height,stereo.fmt,stereo.width,stereo.height)!=(12,256,256,3,128,128):
        raise ValueError('Unexpected brick surface layout')
    stream = pack('<I',len(atlas))+b''.join(atlas)+pack('<I',1)
    stream += pack('<4I',band.width,band.height,len(band.draws),2)+b''.join(band.draws)
    stream += pack('<IfIII',12,0.,0,256,256)+pack('<IfIII',0,.64,0,128,128)
    worker = b.compile_cpp(b.HERE/'painter.cpp',b.HERE.parent/'raster.cpp',
                           b.HERE.parents[1]/'tiles'/'bake.cpp')
    raw = subprocess.check_output([str(worker)],input=stream)
    if len(raw)!=wall.size+2*stereo.size:
        raise ValueError('Unexpected Wall01 byte count')
    data[wall.offset:wall.offset+wall.size] = raw[:wall.size]
    for p in range(wall.offset+4,wall.offset+wall.size,8):
        pack_into('<I',data,p,warm_stone(unpack_from('<I',data,p)[0]))
    for p in range(0,stereo.size,2):
        start = wall.size+2*p
        alpha,blue,green,red = raw[start:start+4]
        pixel = (red>>3)<<11 | (green>>2)<<5 | blue>>3
        pack_into('<H',data,stereo.offset+p,pixel)


def fire_frame(data):
    parts = list(meshes(data))
    if len(parts)!=6:
        raise ValueError('Unexpected Shiro_Yogan shape count')
    # Same local period as the Wii artwork. The broad columns are 720
    # units apart. Five narrower arches pass in that distance.
    strips(data,parts[4],[(56+720*i,-62,128,336,-100,0,1,0,1) for i in range(4)])
    strips(data,parts[3],[(70.4+720*i,124.5,99.2,99.2,-90,0,1,0,1) for i in range(4)])
    strips(data,parts[1],[(-158,-69.5,2160,336,-106,-2,13,0,1)])
    strips(data,parts[5],[(-100+480*i,-59,480,320,-112,0,1,0,1) for i in range(4)])
    # Two independent texture transforms drive the haze above the lava.
    for part,x,y,h,z in ((0,130,93,128,-89),(2,140,74,112,-108)):
        strips(data,parts[part],[(x-480,y-h,2400,h,z,-2,8,0,1)])
        for j,p in enumerate(parts[part][0][:4]):
            rgb = (198,105,17,224) if part==0 else (145,71,25,118)
            pack_into('<4B',data,p+20,*(rgb if j<2 else (*rgb[:3],0)))


def build_fire():
    from keep import _halo
    atlas,pages,wall,light = fire_sheets()
    path = b.generate('Shiro_Yogan','WCastleFire',atlas,pages)
    data = bytearray(path.read_bytes())
    fire_wall(data,atlas,wall)
    _halo(data,atlas[light])
    start = b.pages(data)['dv_Toride_Light01'].offset
    for p in range(start,start+2048,2):
        v = unpack_from('<H',data,p)[0]
        pack_into('<H',data,p,2*v)
    fire_frame(data)
    path.write_bytes(data)
    return path


def keep_sheets():
    atlas,near,far = model_pair('3402')
    shadow(atlas,near.images['B_shiro_chika_kage'],.42)
    shadow(atlas,near.images['B_shiro_chika_togeShadow'],.68)
    shadow(atlas,far.images['B_shiro_chika_iwakage'],.58)

    # The bonus room is a single static arrangement, with a row of
    # raised stone blocks between the back wall and the central column.
    def rear(x,y,z):
        return 256+x*512/560,256-y*1.6,z
    def column(x,y,z):
        return 128+x*2,256-y*1.6,z
    def spikes(x,y,z):
        return 64+x*1.6,256-y*1.6,z
    wall = b.Band(512,512)
    for i in (6,7):
        shade(wall,far,i,rear,(.89,.79,1.05))
    wall.project(far,[0,2,4,5],0,rear)
    for i in (1,3):
        shade(wall,far,i,rear,(.88,.84,1.17))
    wall.project(near,[3],0,rear)
    front = b.Band(256,512)
    shade(front,near,2,column,(1.16,1.14,1.44))
    trim = b.Band(128,512)
    trim.project(near,[0],0,spikes)
    shade(trim,near,1,spikes,(1.28,1.1,1.53))
    return atlas,{'Wall01':(wall,.6),'PillarFront':(front,.45),
                  'LargePillarFront':(trim,.38)}


def build_keep():
    atlas,pages = keep_sheets()
    path = b.generate('Shiro','WKeep',atlas,pages)
    data = bytearray(path.read_bytes())
    parts = list(meshes(data))
    if len(parts)!=4:
        raise ValueError('Unexpected Shiro shape count')
    strips(data,parts[0],[(96,-64,128,320,-112,0,1,0,1)])
    strips(data,parts[1],[])
    strips(data,parts[2],[(120,-64,80,320,-106,0,1,0,1)])
    strips(data,parts[3],[(-120,-64,560,320,-118,0,1,0,1)])
    path.write_bytes(data)
    return path


def build():
    return build_fire(),build_court(),build_keep()
