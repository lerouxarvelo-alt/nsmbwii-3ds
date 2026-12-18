"""Convert the supplied 1-4 water material layers into private Gold models.

Keep the host plane, level renderer, ripple geometry and shader programs.
Map Wii texture coordinates, phase data and the original colour ramp onto
the compatible native material tracks. The two samplers do not reproduce the
Wii indirect distortion pass.
"""
from hashlib import sha256
from struct import pack_into, unpack_from
import sys

if __package__:
    from .rider_assets import OBJECT, GOLD, OUTPUT, PROJECT, etc, load_wii, save, w
else:
    from rider_assets import OBJECT, GOLD, OUTPUT, PROJECT, etc, load_wii, save, w

sys.path.insert(0, str(PROJECT/'scenery'/'coursebg'))
from backdrops import pages

SOURCES = {
    'half': ('4310fb36d06161053aa251dcc4471056c3dc6cac29146250bf133effd8fd33e6',
             'ee5f75968d27d8c2f530e6415aa19d78e62a83a76a91be070f4bc3ea21214bde'),
    'full': ('2b8edd57f9d21318a4f503d085fcd59c13a02ff3bf2384672f6c3ca4ddb83fc9',
             '0bb792d2c9a9d2438005b6c3795a925c4d7c236bde97066d60f3b46a94f0feeb'),
}


def textures(images, name):
    start = images[name]
    width, height, fmt = w.get(start+28, 'HHI')
    base = start+w.u(w.data, start+16)
    if fmt not in (1, 6):
        raise ValueError('Unexpected Wii water texture format')

    def pixel(x, y):
        if fmt == 1:
            pos = base+(y//4*(width//8)+x//8)*32
            return w.data[pos+y%4*8+x%8]
        pos = base+(y//4*(width//4)+x//4)*64+2*(y%4*4+x%4)
        return w.data[pos+1], w.data[pos+32], w.data[pos+33], w.data[pos]

    return [[pixel(x,y) for x in range(width)] for y in range(height)]


def tiled_la4(source, layer):
    output = bytearray(128*128)
    for j,row in enumerate(source):
        y = 127-j
        for x,value in enumerate(row):
            index = ((y//8)*16+x//8)*64
            index += (x&1)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3)
            # Gold's first combiner multiplies the two independent scans.
            # A low pedestal on both preserves the thin strokes between
            # intersections. Otherwise only isolated bright points remain.
            level = (58 if layer else 55) + value*.50
            output[index] = round(level/17)*17
    return output


def tint(model, offset, i, color):
    pack_into('<4f', model, offset+16*i, *(c/255 for c in color))
    pack_into('<4B', model, offset+0x74+4*i, *color)


def source_tracks(start):
    # USA Rev 2 single-material obj_waterhalf_under SRT0, two independent
    # scrolling layers with equal and opposite travel over 6000 frames.
    duration, = w.get(start+32,'H')
    table = start+w.u(w.data,start+16)
    item = table+w.u(w.data,table+36)
    if w.u(w.data,item+4)!=7 or duration!=6000:
        raise ValueError('Unexpected Wii water animation')
    for i in (0,1):
        block = item+w.u(w.data,item+12+i*4)
        code, scale, offset = w.get(block,'IfI')
        curve = block+8+offset
        count, begin, x0, _, end, x1, _ = w.get(curve,'H6x6f')
        if (code,count,begin,x0,end)!=(0x2f5,2,0,0,duration):
            raise ValueError('Unexpected Wii texture scrolling curve')
        yield duration,scale,x1


def waves(model, track, material, images):
    image = textures(images,'wmy_waterhalf')
    if len(image)!=128 or len(image[0])!=128:
        raise ValueError('Unexpected shallows surface image')
    for i,(duration,scale,travel) in enumerate(source_tracks(track)):
        grid = tiled_la4(image, i)
        page = pages(model)['BR_Water0'+str(i)]
        if (page.width,page.height,page.fmt,page.size)!=(128,128,9,len(grid)):
            raise ValueError('Unexpected Gold shallows page')
        model[page.offset:page.offset+page.size] = grid
        # Gold stores one unit of UV for each 640 world units, twice
        # the width of the Wii source plane in this scrolling room.
        scale *= 2
        for rel in (0,4,24,44):
            pack_into('<f',model,0x560+0x58*i+rel,scale)
        for rel in (0,24):
            pack_into('<f',model,0xd24+0x50*i+rel,duration)
        pack_into('<f',model,0xd48+0x50*i,1/(duration-1))
        pack_into('<ff',model,0xd54+0x50*i,duration-1,travel)
    pack_into('<f',model,0xcbc,duration)

    def channel(offset):
        a,b = (int.from_bytes(w.data[material+p+2:material+p+5],'big')
               for p in (offset,offset+5))
        return a&255,(b>>12)&255,b&255

    # The Wii GX pass grades the surface towards register 1 at depth.
    # Transfer the two RGBA8 ramp endpoints into Gold's interpolated alpha.
    gradient = textures(images,'wmy_waterhalf01')
    light = channel(0x548)
    deep = channel(0x51c)
    surface(model, images, light)
    base = tuple((a+2*b)//3 for a,b in zip(light,deep))
    tint(model,0x458,0,(*base,gradient[0][0][3]))
    tint(model,0x458,1,(*deep,gradient[-1][0][3]))
    depth = float(len(gradient))
    for vertex in (0xf3c,0xf54):
        # The native mesh has a pair at the bottom of its grading strip.
        pack_into('<f',model,vertex+4,-depth)
        pack_into('<f',model,vertex+16,10-depth/640)


def surface(model, images, light):
    """Fit the opposed half-water masks onto Gold's eight 32 x 32 frames."""
    def mask(name):
        node=images[name]
        if w.get(node+28, 'HHI')!=(64,64,3):
            raise ValueError('Expected a GX IA8 surface mask')
        origin=node+w.u(w.data,node+16)
        result=[]
        for y in range(64):
            row=[]
            for x in range(64):
                p=origin+(y//4*16+x//4)*32+2*(y%4*4+x%4)
                row.append(w.data[p:p+2])
            result.append(row)
        return result

    left=mask('wmy_waterhalf_top01')
    right=mask('wmy_waterhalf_top02')
    page=pages(model)['BR_WaterTop']
    if (page.width,page.height,page.fmt,page.size)!=(32,256,13,8192):
        raise ValueError('Unexpected Gold waterline')
    rows=[]
    for phase in range(8):
        # Gold addresses V from the physical top of its liquid strip.
        for y in range(0,64,2):
            row=[]
            for x in range(0,64,2):
                alpha=lum=0
                # There are only 8 to 10 visible pixels from the crest to
                # the bottom of the foam in the 1-4 views. Filter the two
                # scrolling GX masks across that vertical sample footprint.
                # Keep the sharp white rim and the actual colour at the top
                # of the shallows, without a row of isolated white specks.
                radius=1 if y<6 else 4
                n=0
                for sx in range(x-1,x+3):
                    for sy in range(max(0,y-radius+1),min(64,y+radius+1)):
                        a,i=left[sy][(sx+phase*8)%64]
                        b,j=right[sy][(sx-phase*8)%64]
                        alpha+=a*b/255
                        lum+=(i+j)*.5
                        n+=1
                weight=lum/(255*n)
                shade=tuple(round(c+(255-c)*weight) for c in light)
                row.append((*shade,round(alpha/n*(.73+.27*weight))))
            rows.append(row)
    out=bytearray()
    for j in range(0,256,8):
        for i in range(0,32,8):
            for u,v in ((0,0),(4,0),(0,4),(4,4)):
                tile=[rows[j+v+y][i+u+x] for x in range(4) for y in range(4)]
                bits=sum(((px[3]+8)//17)<<(4*n) for n,px in enumerate(tile))
                out+=bits.to_bytes(8,'little')
                out+=etc.block(tuple(px[:3] for px in tile))
    if len(out)!=page.size:
        raise ValueError('Incorrect surface texture size')
    model[page.offset:page.offset+page.size]=out


def submerged(model, images):
    for i,name in enumerate(('wmy_waterfull01','wmy_waterfull02')):
        pixels = textures(images,name)
        page = pages(model)['BR_Water0'+str(i)]
        if (page.width,page.height,page.fmt)!=(64,64,12):
            raise ValueError('Unexpected native deep water page')
        def pixel(x,y):
            value = sum(pixels[2*y+j][2*x+k] for j in (0,1) for k in (0,1))//4
            return (value,)*3
        image = [[pixel(x,y) for x in range(64)] for y in range(64)]
        data = etc.texture(image,1)
        if len(data)!=page.size:
            raise ValueError('Incorrect deep water texture size')
        model[page.offset:page.offset+page.size] = data
        for rel in (0,4,24,44):
            pack_into('<f',model,0x530+0x58*i+rel,4-i)


def asset(kind):
    name = 'obj_water'+kind
    original = (OBJECT/(name+'.arc')).read_bytes()
    donor = (GOLD/'Model'/'Map_obj'/(name+'.bcres')).read_bytes()
    if (sha256(original).hexdigest(),sha256(donor).hexdigest())!=SOURCES[kind]:
        raise ValueError('Unexpected water asset version')
    raw = load_wii(original)['g3d/'+name+'.brres']
    w.load(raw)
    resources = {n:p for g,n,p in w.brres(raw)}
    result = bytearray(donor)
    if kind=='half':
        material = w.groups(next(p for g,n,p in w.brres(raw)
                                 if g.startswith('3DModels') and n=='obj_waterhalf_under'),8)
        track = next(p for g,n,p in w.brres(raw)
                     if g.startswith('AnmTexSrt') and n=='obj_waterhalf_under')
        waves(result,track,material['mat_objwaterhalf_under'],resources)
    else:
        submerged(result,resources)
    if len(result)!=len(donor) or pages(result)!=pages(donor):
        raise ValueError('Changed native water layout')
    return bytes(result)


def generate():
    OUTPUT.mkdir(exist_ok=True,parents=True)
    for kind in ('half','full'):
        name='WiiReef'+kind.title()+'.bcres'
        data=asset(kind)
        save(OUTPUT/name,data)
        print(name,len(data),'bytes')


if __name__=='__main__':
    generate()
