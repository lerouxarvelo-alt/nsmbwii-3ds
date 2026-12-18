"""Fit the two windows and three sconces of the 2202 tower room."""
from struct import pack_into, unpack_from

from backdrops import Band, ModelSource, generate, pages
from keep import _light


NEEDED = ('bgA_2202.arc', 'bgB_2202.arc')


def geometry(data):
    def word(p):
        return unpack_from('<I', data, p)[0]

    def ptr(p):
        return p + unpack_from('<i', data, p)[0]

    end = min(slot.offset for slot in pages(data).values())
    meshes = [i for i in range(0, end - 64, 4)
              if data[i+4:i+8] == b'SOBJ' and word(i) == 0x10000001]
    # Boss_Normal contains both the castle and the bonus-house model.
    if len(meshes) != 13:
        raise ValueError('Unexpected tower-room mesh count')
    spans = []
    for i, (n, stride, length) in enumerate(((55,20,135), (51,32,180),
                                            (40,36,96), (40,36,96),
                                            (40,36,96), (30,20,60), (68,20,234))):
        pos = meshes[i]
        buf = ptr(ptr(pos+60))
        first = ptr(buf+24)
        if word(buf+20) != n*stride or word(buf+36) != stride:
            raise ValueError('Unexpected tower-room vertex layout')
        subset = ptr(ptr(pos+48))
        face = ptr(ptr(subset+16))
        desc = ptr(ptr(face+4))
        index = ptr(desc+12)
        if word(desc) != 0x1401 or word(desc+8) != length:
            raise ValueError('Unexpected tower-room triangle layout')
        if not 0 < first <= end-n*stride or not 0 < index <= end-length:
            raise ValueError('Tower-room buffers overlap image storage')
        spans.append((first, index, length))
    return spans


def fit(data):
    for i, (start, index, count) in enumerate(geometry(data)):
        data[index:index+count] = bytes(count)
        if i < 5:
            continue
        depth = -152. if i == 5 else -160.
        # Use a separate mesh for the three blue flames.
        positions = [(160., 468., 124., 304.)] if i == 6 else [
            (160 + x*1.02, 66., 156., 66.) for x in (-150., 0., 150.)]
        for j, (cx, width, cy, height) in enumerate(positions):
            off = 4*j
            at = index+6*j
            data[at:at+6] = bytes(off+k for k in (2, 0, 1, 2, 1, 3))
            for k, (s,t) in enumerate(((0,1),(0,0),(1,1),(1,0))):
                x = cx + width*(s-.5)
                y = cy + height*(t-.5)
                pack_into('<5f', data, start+(off+k)*20, x, y, depth, s, t)


def render():
    atlas = []
    room = ModelSource('bgB_2202', atlas, NEEDED)
    fog = ModelSource('bgA_2202', atlas, NEEDED)
    walls = Band(512, 512)

    def view(x, y, z):
        p = 1/(1-.00044*(z+490))
        # Extend only the buried edge of the wall to cover the 3DS
        # overscan beneath the bottom of the Wii projection.
        y -= .84*max(-92-y, 0.)
        y += .68*max(y-92, 0.)
        return 256 + 512*x*p/468, 256 - 512*y*p/304, z

    def relief(i):
        # The chamber uses blue candles and cooler stone than the shaft.
        # Keep local shading from each original BRRES vertex and cool it
        # near the side walls where the purple mist is strongest.
        _, image, s, t, vertices, triangles = room.draw[i]
        shaded = []
        for pos, normal, color, uv, *_ in vertices:
            x, y, _ = pos
            r, g, b, a = color
            edge = min(1., (x/155)**2 + (y/132)**2)
            if i in (0,13):
                upper = max(0., min(1., .60 + y/128))
                rgb = (r*(1.48+.06*edge),
                       g*(1.05+.24*upper-.12*edge),
                       b*(2.02+.32*edge))
            else:
                rgb = r*1.26, g*.96, b*1.43
            rgba = tuple(min(255, round(c)) for c in rgb) + (a,)
            shaded.append((view(*pos), normal, uv, rgba))
        walls.add(image, s, t, 81, shaded, triangles, None)
    for i in (13, 0):
        relief(i)
    for i in (2, 6, 10, 14, 17, 19):
        walls.project(room, [i], 0, view)
    for i in (15, 18, 16, 20):
        relief(i)
    _light(atlas, fog.images['B_torideboss_fog'],
           lambda v: (78*v, 62*v, 106*v, .83))
    walls.project(fog, [1, 0], 0, view)

    lamps = Band(128, 256)
    _light(atlas, room.images['B_torideboss_candlefire'],
           lambda v: (54, 81+28*v, 101+48*v, .42))
    _light(atlas, room.images['B_torideboss_candlelight'],
           lambda v: (91*v, 155*v, 193*v, .36))

    def candle(x, y, z):
        return 64+128*x/66, 128-256*(y-28)/66, z

    _, image, s, t, vertices, triangles = room.draw[5]
    stand = []
    for pos, normal, color, uv, *_ in vertices:
        r, g, b, a = color
        stand.append((candle(*pos), normal, uv, (round(.72*r), round(.58*g), min(255, b+30), a)))
    lamps.add(image, s, t, 81, stand, triangles, None)
    lamps.project(room, [8, 7], 0, candle)
    return atlas, walls, lamps


def build():
    atlas, walls, lamps = render()
    target = generate('Boss_Normal', 'WStoneCourt', atlas, {
        'Wall01': (walls, 1.2),
        'Window01': (lamps, 1.1),
    })
    data = bytearray(target.read_bytes())
    fit(data)
    target.write_bytes(data)
    return target


if __name__ == '__main__':
    build()
