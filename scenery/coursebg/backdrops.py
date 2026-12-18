"""Build optional Wii course scenery in separate Gold Distant_View models.

The original Gold courses do not reference these model aliases. Each alias
retains Gold's native geometry, materials, animation, depth and resource sizes.
Its texture pages come from locally supplied Wii BRRES models at build time.
"""
from pathlib import Path
from struct import pack, unpack_from
from dataclasses import dataclass
import os
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from host import CACHE, compile_cpp
from maps import mesh, wii, brres, get, u
from model import Model
from render import Scene

OBJECT = Path(os.environ.get('NSMBW_OBJECT', HERE.parents[1] / 'private' / 'Object'))
ROMFS = Path(os.environ.get('NSMB2_ROMFS', HERE.parents[2] / 'assets'))
OUTPUT = CACHE / 'coursebg' / 'romfs' / 'Model' / 'Distant_View'
ARCHIVES = tuple((HERE/'archives.txt').read_text(encoding='ascii').splitlines())


@dataclass(frozen=True)
class Page:
    width: int
    height: int
    fmt: int
    size: int
    offset: int


def pages(data):
    """Read the root CGFX texture dictionary and check the embedded image ranges."""
    def rel(p):
        return p + unpack_from('<i', data, p)[0]
    if data[:6] != b'CGFX\xff\xfe':
        raise ValueError('Expected a little-endian CGFX model')
    table = rel(0x28)
    count, = unpack_from('<I', data, 0x24)
    if data[table:table+4] != b'DICT' or not (0 < count <= 128):
        raise ValueError('Missing CGFX texture dictionary')
    result = {}
    for i in range(count):
        entry = table + 28 + i * 16
        title = rel(entry + 8)
        name = data[title:data.index(b'\0', title)].decode('ascii')
        obj = rel(entry + 12)
        if data[obj+4:obj+8] != b'TXOB':
            raise ValueError('Invalid texture ' + name)
        h, w = unpack_from('<II', data, obj + 24)
        fmt, = unpack_from('<I', data, obj + 52)
        image = rel(obj + 56)
        iy, ix, size = unpack_from('<III', data, image)
        start = rel(image + 12)
        if (w, h) != (ix, iy) or start < 0 or start + size > len(data) or name in result:
            raise ValueError('Invalid texture bounds ' + name)
        result[name] = Page(w, h, fmt, size, start)
    return result


class CourseModel(Model):
    """Some stage assets use GX RGB565 and RGBA6 instead of the map's RGBA8."""
    def data(self, kind, index):
        if kind != 4 or (kind,index) in self.arr:
            return super().data(kind,index)
        base = self.group[kind][index][1]
        _, fmt, width, _, count = get(base+20, '2I2BH')
        if (fmt,width) not in ((0,2),(4,3)):
            return super().data(kind,index)
        pos = base + u(mesh.data, base+8)
        colors = []
        for k in range(count):
            start = pos + k*width
            n = int.from_bytes(mesh.data[start:start+width],'big')
            if fmt == 0:
                color = ((n>>11)*255//31, ((n>>5)&63)*255//63, (n&31)*255//31, 255)
            else:
                color = tuple(((n>>s)&63)*255//63 for s in (18,12,6,0))
            colors.append(color)
        self.arr[kind,index] = colors
        return colors


class ModelSource:
    """Resolve Wii textures and transformed vertices before opening another BRRES."""
    def __init__(self, archive, atlas, extra=()):
        if archive+'.arc' not in ARCHIVES + tuple(extra):
            raise ValueError('Source missing from archives.txt ' + archive)
        members = wii.load_wii(OBJECT / (archive + '.arc'))
        data = members['g3d/' + archive + '.brres']
        mesh.load(data)
        items = list(brres(data))
        helper = Scene(0)
        helper.textures(items, archive)
        self.images = {}
        for (_, name), image in helper.tex.items():
            self.images[name] = len(atlas)
            atlas.append(image)
        self.draw = {}
        for group, _, address in items:
            if not group.startswith('3D'):
                continue
            model = CourseModel(address)
            for material, polygon, _, _ in model.calls():
                name, textures = model.material(material)
                if not textures:
                    continue
                texture, wrap_s, wrap_t = textures[0]
                vertices, triangles = model.transformed(polygon)
                self.draw[polygon] = (name, self.images[texture], wrap_s, wrap_t,
                                      vertices, triangles)


class Band:
    def __init__(self, width, height):
        self.width, self.height = width, height
        self.draws = []
        self.native = 0

    def project(self, source, ids, style, transform, clip=None):
        """Project one set of textured Wii surfaces onto a Gold parallax layer."""
        for poly in ids:
            _, image, s, t, vertices, faces = source.draw[poly]
            values = [(transform(*v[0]), v[1], v[3], v[2]) for v in vertices]
            self.add(image, s, t, style, values, faces, clip)

    def add(self, image, s, t, style, vertices, faces, clip):
        bounds = clip or (0, 0, self.width, self.height)
        raw = pack('<10I', image, s, t, style, *bounds, len(vertices), len(faces))
        raw += b''.join(pack('<8f4B', *p, *n, *uv, *color) for p,n,uv,color in vertices)
        raw += b''.join(pack('<3I', *face) for face in faces)
        self.draws.append(raw)

    def quad(self, image, rectangle, style=0, depth=0, repeat=(1, 1), clip=None):
        x, y, w, h = rectangle
        verts = [((x+a*w, y+b*h, depth), (0,0,1), (a*repeat[0], b*repeat[1]), (255,)*4)
                 for a,b in ((0,0), (1,0), (1,1), (0,1))]
        self.add(image, 1 if repeat[0]!=1 else 0, 1 if repeat[1]!=1 else 0,
                 style, verts, [(0,1,2),(0,2,3)], clip)


EXTRA_STEREO = {
    'dv_Gake03': 'dv_Gake03fVolume3D',
    'dv_Kazan_soto_mountain01': 'dv_Kazan_soto_mountain00Volume3D',
}


def generate(name, alias, atlas, sheets):
    src = ROMFS / 'Model' / 'Distant_View' / ('dv_' + name + '.bcres')
    if (ROMFS / 'Model' / 'Distant_View' / ('dv_' + alias + '.bcres')).exists():
        raise ValueError('Refusing to shadow a Gold backdrop ' + alias)
    data = src.read_bytes()
    inventory = pages(data)
    stream = pack('<I', len(atlas)) + b''.join(atlas) + pack('<I', len(sheets))
    written = []
    for key, (band, blur) in sheets.items():
        title = key if key.startswith('dv_') else 'dv_' + name + '_' + key
        variants = [(inventory[title], 0.0)]
        if title + 'Volume3D' in inventory:
            variants.append((inventory[title + 'Volume3D'], blur))
        if title in EXTRA_STEREO:
            variants.append((inventory[EXTRA_STEREO[title]], blur))
        stream += pack('<4I', band.width, band.height, len(band.draws), len(variants))
        stream += b''.join(band.draws)
        for slot, sigma in variants:
            unit = {13:2, 12:1, 0:8, 4:4, 5:4}.get(slot.fmt, 0)
            allowed = [(band.width, band.height)]
            if not band.native:
                allowed.append((band.width//2, band.height//2))
            if (slot.width, slot.height) not in allowed or slot.size != slot.width*slot.height*unit//2:
                raise ValueError(f'Incompatible native texture {title} {slot}')
            stream += pack('<IfIII', slot.fmt, sigma, band.native, slot.width, slot.height)
            if band.native:
                stream += data[slot.offset:slot.offset + slot.size]
            written.append(slot)
    painter = compile_cpp(HERE/'painter.cpp', HERE.parent/'raster.cpp',
                          HERE.parents[1]/'tiles'/'bake.cpp')
    raw = subprocess.check_output([str(painter)], input=stream)
    if len(raw) != sum(slot.size for slot in written):
        raise ValueError('Incorrect page size from painter')
    old = ('dv_' + name + '\0').encode()
    new = ('dv_' + alias + '\0').encode()
    if len(old) != len(new) or data.count(old) != 1 or len(alias) > 15:
        raise ValueError('Invalid same-size model alias ' + alias)
    output = bytearray(data.replace(old, new))
    for slot in written:
        output[slot.offset:slot.offset+slot.size], raw = raw[:slot.size], raw[slot.size:]
    if len(output) != len(data) or pages(output) != inventory:
        raise ValueError('Unexpected CGFX layout change')
    OUTPUT.mkdir(exist_ok=True, parents=True)
    path = OUTPUT / ('dv_' + alias + '.bcres')
    path.write_bytes(output)
    print(f'{path.name}  {len(written)} textures  {len(output)} bytes')
    return path


def grass():
    atlas = []
    near = ModelSource('bgA_0102', atlas)
    far = ModelSource('bgB_0102', atlas)
    mountains = Band(256, 128)
    # Native rotating hill cards have four independent 64-pixel UV columns,
    # each with a different visible height. Project an actual Wii model per slot.
    for column, (poly, center, top, diameter) in enumerate((
            (13, 33, 31, 49), (16, 34, 18, 48),
            (17, 33, 49, 46), (12, 31, 17, 48))):
        verts = near.draw[poly][4]
        x, y, _ = zip(*(v[0] for v in verts))
        mx = (max(x)+min(x))*.5
        ymax = max(y)
        scale = diameter/(max(x)-min(x))
        left = 64*column
        mountains.project(near, [poly], 11+column,
                          lambda x,y,z: (left+center+(x-mx)*scale, top+(ymax-y)*scale, z),
                          (left,0,left+64,128))

    # The native horizon, middle bank and foreground are separate scrolling
    # surfaces sharing one 512x256 texture. Keep their UV gutters transparent.
    terrain = Band(512, 256)
    horizon = (0,0,512,120)
    bank = (0,122,512,208)
    plain = (0,210,512,256)
    def horizon_view(x,y,z):
        return (x+360)*512/720, 25-y*.69, z
    terrain.project(far, [9,8,7], 6, horizon_view, horizon)
    terrain.project(far, [5,4,3], 7, horizon_view, horizon)
    def middle(x,y,z):
        return (x+360)*512/720, 120-y*.91, z
    terrain.project(near, [9,8,10,11], 8, middle, bank)
    def foreground(x,y,z):
        return (x+360)*512/720, 165-y*.76, z
    for ids, style in (([7],4), ([5],2), ([6],3), ([0,1,2,3,4],5)):
        terrain.project(near, ids, style, foreground, plain)

    clouds = Band(128, 32)
    clouds.quad(far.images['B_nohara_kumo2'], (22, 0, 76, 30))
    return generate('Nohara','WGrass',atlas, {
        'mountain1': (mountains, .72), 'ground1': (terrain, .74),
        'cloud1': (clouds, .85),
    })


def cavern(alias='WCave'):
    atlas = []
    near = ModelSource('bgA_0302', atlas)
    far = ModelSource('bgB_0302', atlas)
    def wall(width, height, source, polygon, style):
        band = Band(width, height)
        texture = source.draw[polygon][1]
        band.quad(texture, (0,0,width,height), repeat=(6,3) if style==20 else (3,2))
        band.native = style
        return band
    columns = Band(32,128)
    columns.quad(far.images['B_chika_hashira1'], (0,0,32,128))
    back = Band(128,128)
    back.quad(far.images['B_chika_iwa2'], (0,0,128,128))
    return generate('Chika', alias, atlas, {
        'Wall00': (wall(512,256,near,0,20), .74),
        'Wall01': (wall(256,128,near,1,21), .67),
        'Wall02': (wall(256,256,far,1,22), .94),
        'Hasira': (columns, .72),
        'BackGround': (back, .85),
    })


def underwater():
    atlas = []
    near = ModelSource('bgA_0502', atlas)
    far = ModelSource('bgB_0502', atlas)

    def reef(start, center, scale, style):
        band = Band(256, 256)
        def view(x,y,z):
            top = 70-y*1.31+(z-410)*.24
            return 128+(x-center)*scale, top+max(0,-y-75)*.85, z+y*.1
        band.project(near, range(start, start+6), style, view,
                     (0,0,256,247 if start==0 else 256))
        return band

    sea = Band(256,256)
    sea.quad(far.images['B_suicyu_haikei'], (0,0,256,256), 32)
    sea.quad(far.images['B_suicyu_cp'], (0,136,256,120), 33, depth=1)
    surface = Band(256,128)
    surface.quad(far.images['B_suicyu_haikei_UR'], (0,0,256,128))
    return generate('Suichu','WCoral',atlas, {
        'Back0': (sea, .78),
        'CoralRock0': (reef(0,-176,1.39,31), .81),
        'Sango0': (reef(6,176,1.29,30), .81),
        'suimen0': (surface, .64),
    })


def beach():
    atlas = []
    near = ModelSource('bgA_1002', atlas)
    far = ModelSource('bgB_1002', atlas)
    islands = Band(256,256)
    def facing(x,y,z):
        return 128+(x-12.5)*1.39, -7-y*1.30+(z-380)*.06, z
    islands.project(near,[0],40,facing)
    islands.project(near,[5,4,3,1,2],41,facing)
    grove = Band(128,256)
    def distant(x,y,z):
        return 64+(x+2)*1.36, -62-y*1.40+(z-70)*.07, z
    grove.project(near,[19,23,24,20,21,22],42,distant)
    clouds = Band(256,256)
    clouds.quad(far.images['B_kaigan_kumoA'], (0,0,256,256),44)
    coast = Band(128,128)
    # These two matched columns form a tileable section of the source
    # shore without squeezing the entire 512-pixel coastline into 128.
    scale = 128/189
    coast.quad(far.images['B_kishi_cap'], (-256*scale,-55,512*scale,197),43)
    return generate('Kaigan','WBeach',atlas,{
        'hill':(islands,.85), 'Mountain0':(grove,.85),
        'back0':(coast,1.0), 'kumoA':(clouds,1.0),
    })


def cliffs():
    atlas = []
    near = ModelSource('bgA_0A02', atlas)
    far = ModelSource('bgB_0A02', atlas)
    peak = Band(256,256)
    def facing(x,y,z):
        return 128+(x+151)*.89, 14+(91.44-y)*.91, z
    peak.project(near,[0],50,facing)
    cloud = Band(128,32)
    cloud.quad(far.images['B_iwaba_kaigan_kumo'],(0,0,128,32),51)
    return generate('Gake','WRok',atlas,{
        'dv_Gake03':(peak,.83), 'Cloud01':(cloud,.98),
    })


def snow():
    atlas = []
    near = ModelSource('bgA_0702', atlas)
    far = ModelSource('bgB_0702', atlas)
    pine = Band(128,128)
    def boughs(x,y,z):
        return 64+(x+175)*.87, 6+(41.46-y)*.56, z
    pine.project(near,[5],60,boughs)
    pine.native = 60
    peaks = Band(256,256)
    for side,center,pair in ((0,-178.85,(3,2)),(1,97.9,(1,0))):
        left = 128*side
        def facing(x,y,z):
            return left+64+(x-center)*1.14, 240-(y+139.79)*.98, z
        for poly,style in zip(pair,(61,62)):
            peaks.project(far,[poly],style,facing,(left,0,left+128,242))
    cloud = Band(128,32)
    cloud.quad(near.images['B_yuki_kumo2'], (24,-1,69,33))
    return generate('Setsugen','WSnowTop',atlas,{
        'Tree01':(pine,.71), 'mountain01':(peaks,.87), 'cloud1':(cloud,.92),
    })


def volcano():
    atlas = []
    near = ModelSource('bgA_0C02', atlas)
    far = ModelSource('bgB_0C02', atlas)
    cone = Band(256,256)
    def mountain(x,y,z):
        return 128+(x+150)*.91, 14+(78.41-y)*1.21, z
    cone.project(near,[1],70,mountain)
    cone.project(near,[0],71,mountain)
    cliffs = Band(256,128)
    def ridge(x,y,z):
        return (x+360)*256/720, -4-y*1.05, z
    cliffs.project(far,[0,1],72,ridge)
    return generate('Kazan_soto','WFirePeaks',atlas,{
        'mountain01':(cone,1.22), 'background01':(cliffs,1.0),
    })


def dunes():
    atlas = []
    near = ModelSource('bgA_0402', atlas)
    far = ModelSource('bgB_0402', atlas)
    pyramid = Band(256,128)
    def facing(x,y,z):
        return 128+(x+62)*.68, 29+(67.9-y)*.70, z
    pyramid.project(near,[7],82,facing)
    terrain = Band(512,256)
    terrain.native = 80
    def skyline(x,y,z):
        return (x+360)*512/720, -5-y*.76, z
    terrain.project(far,[5],0,skyline,(0,27,512,96))
    def middle(x,y,z):
        return (x+360)*512/720, 132-y*.42+(z-336)*.09, z
    def front(x,y,z):
        return (x+360)*512/720, 181-y*.58+(z-336)*.09, z
    terrain.project(near,[4,5,6],80,middle,(0,137,512,208))
    terrain.project(near,[0,1,2,3],81,middle,(0,137,512,208))
    terrain.project(near,[4,5,6],80,front,(0,210,512,256))
    cloud = Band(256,64)
    cloud.quad(far.images['B_sabaku_kumo1'], (0,0,256,64),83)
    return generate('Sabaku','WDunes',atlas,{
        'pyramid':(pyramid,.71), 'ground01':(terrain,.81), 'cloud01':(cloud,.94),
    })


def grove():
    atlas = []
    near = ModelSource('bgA_0602', atlas)
    far = ModelSource('bgB_0602', atlas)
    def crown(band,cx,cy,sx,sy,d,style):
        def view(x,y,z):
            return cx+(x-49.37)*sx, cy+(211.91-y)*sy, d+z
        band.project(near,[4],style,view)
    trees = Band(256,256)
    trees.native = 90
    crown(trees,83,15,1.10,1.12,0,91)
    crown(trees,165,37,-1.14,1.12,200,90)
    leaves = Band(128,128)
    crown(leaves,65,5,.83,.97,0,90)
    distant = Band(128,128)
    crown(distant,65,5,-.82,.97,0,91)
    back = Band(128,128)
    back.quad(far.images['B_daishizen_back'],(0,0,128,128))
    brush = Band(256,256)
    brush.native = 92
    def floor(x,y,z):
        return 128+x*.85, 116-y*.88, z
    brush.project(near,[9,10,11],92,floor,(0,136,256,235))
    return generate('Jungle','WGrove',atlas,{
        'Tree':(trees,.78), 'Leaf01':(leaves,.73), 'Leaf02':(distant,.75),
        'Back':(back,.80), 'Kusa':(brush,.71),
    })


BUILDERS = (grass, cavern, underwater, beach, cliffs, snow, volcano, dunes, grove)


def build_all():
    missing = [name for name in ARCHIVES if not (OBJECT/name).is_file()]
    if missing:
        raise FileNotFoundError(f"Missing Wii Object archives in {OBJECT} " + ', '.join(missing))
    paths = [builder() for builder in BUILDERS]
    if len(set(paths)) != len(BUILDERS):
        raise ValueError('Duplicate background name')
    return paths


if __name__ == '__main__':
    build_all()
