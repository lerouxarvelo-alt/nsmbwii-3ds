"""Build the private first course's castle approach and underground views.

Run beside backdrops.py with the standard stage, model and cache variables.
The copies keep the native Gold tracks, materials, depth and stereo resources.
"""
import os
from struct import pack_into, unpack_from

from backdrops import Band, ModelSource, OUTPUT, ROMFS, Page, generate, pages
import wgrass
import keep
import court
import shore
import reef
import highsky
import ridge
import fortress
from pasture import build as meadow
from wdeep import build_cave
from wvein import build as crystal_cave

EXTRA = ('bgA_0104.arc', 'bgB_0104.arc')
FAR = (0, 0, 512, 119)
MIDDLE = (0, 121, 512, 208)
NEAR = (0, 210, 512, 256)


def castle():
    """Project Wii source polygons onto Gold's individually scrolling layers."""
    atlas = []
    src = ModelSource('bgA_0104', atlas, EXTRA)
    outer = ModelSource('bgB_0104', atlas, EXTRA)
    field = ModelSource('bgA_0102', atlas)

    # The parapets, facade, foreground shrubs and cloth share an image.
    gate = Band(256, 128)

    def town(x, y, z):
        sx = .724 * (1 + .0008 * (z - 100))
        sy = .67 * (1 + .001 * (z - 100))
        u = sx*x
        if u < -73:
            u = 20 + (u+73)*20/91
        elif u > 73:
            u = 215 + (u-73)*41/91
        else:
            u = 117.5 + u*195/146
        v = 3 + 1.20*(30 - sy*y + .045*(z-100))
        return u, v, z

    for group, style in (([9], 102), ([10], 101), ([11], 104), ([14, 13], 103)):
        gate.project(src, group, style, town)

    def flag(x, y, z):
        return 232 + 20*(x + 18.9)/19.7, 5 + 14*(51.46 - y)/11.44, z

    gate.project(src, [12], 0, flag, (230, 2, 255, 22))

    # Three continuous depth bands. Fill the bottom texels because the
    # player can see past the horizon along the edges of the pits.
    grass = Band(512, 256)

    def far(x, y, z):
        return (x + 360)*512/720, 46 - .71*y, z

    def sky(x, y, z):
        return (x + 360)*512/720, 36 - .83*y, z

    def flowers(x, y, z):
        return x*.94 + 292, 239 - 1.05*(y + 91), z + 50

    def mid(x, y, z):
        return (x + 360)*512/720, 106 - .78*y, z

    def close(x, y, z):
        return (x + 360)*512/720, 160 - .79*y, z

    turf = src.images['B_nohara_heigen_128X64']
    # Reuse the Wii sky ramp, translucent horizon clouds and haze.
    grass.project(outer, [11], 105, sky, FAR)
    grass.project(outer, [10], 109, sky, FAR)
    grass.project(outer, [9, 8, 7], 106, far, FAR)
    grass.project(outer, [2, 1, 0], 107, far, FAR)
    grass.project(outer, [6], 115, far, FAR)
    grass.quad(turf, (0, 181, 512, 27), 108, -200, (6, 1), MIDDLE)
    grass.project(src, [8], 108, mid, MIDDLE)
    # The regular field beyond the castle has a raised ledge, a fringe
    # under the grass and a group of three shrubs on top.
    for shift in (-129, 383):
        def ridge(x, y, z):
            return shift + x*512/720, 113 - .68*y, z + 120
        for group, style in (([9], 118), ([8], 116), ([10], 117), ([11], 119)):
            grass.project(field, group, style, ridge, MIDDLE)
    grass.quad(turf, (0, 242, 512, 14), 2, -200, (6, 1), NEAR)
    for group, style in (([7], 118), ([5], 116), ([6], 117)):
        grass.project(src, group, style, close, NEAR)

    grass.project(src, [0, 1, 2, 3, 4], 119, flowers, NEAR)

    hills = Band(256, 128)
    bounds = ((12, 33, 31, 49), (13, 34, 18, 48),
              (17, 33, 47, 49), (18, 31, 25, 48))
    for column, (poly, center, top, diameter) in enumerate(bounds):
        xx, yy, _ = zip(*(v[0] for v in field.draw[poly][4]))
        mx = (max(xx) + min(xx)) * .5
        scale = diameter / (max(xx) - min(xx))
        left = column * 64

        def hill(x, y, z):
            return left + center + (x - mx)*scale, top + (max(yy) - y)*scale, z

        hills.project(field, [poly], 111 + column, hill, (left, 0, left + 64, 128))

    small = Band(128, 32)
    large = Band(128, 64)
    cloud = outer.images['B_nohara_kumo2']
    small.quad(cloud, (33, 6, 62, 20), 110)
    large.quad(cloud, (7, 29, 80, 29), 110)
    large.quad(cloud, (85, 1, 40, 17), 110)
    path = generate('Nohara_Castle', 'WStart_Castle', atlas, {
        'dv_Nohara_castle': (gate, .62),
        'ground1': (grass, .65),
        'dv_Nohara_ground1': (grass, .72),
        'dv_Nohara_mountain1': (hills, .65),
        'dv_Nohara_cloud1': (small, .78),
        'dv_Nohara_cloud2': (large, .75),
    })
    data = bytearray(path.read_bytes())
    frame(data)
    path.write_bytes(data)
    return path


# Interleaved position, color and UV stride varies per SOBJ.
SHAPES = ((4, 20), (4, 20), (4, 20), (6, 20), (8, 32), (8, 20),
          (26, 32), (75, 32), (40, 24), (36, 20), (16, 24), (4, 20))


def _meshes(data):
    def word(p):
        return unpack_from('<I', data, p)[0]

    end = min(page.offset for page in pages(data).values())
    objects = [pos for pos in range(0, end - 64, 4)
               if data[pos + 4:pos + 8] == b'SOBJ' and word(pos) == 0x10000001]
    if len(objects) != len(SHAPES):
        raise ValueError('Unexpected number of castle shapes')
    return objects


def shapes(data):
    def ptr(p):
        return p + unpack_from('<i', data, p)[0]

    objects = _meshes(data)
    spans = []
    for pos, (count, stride) in zip(objects, SHAPES):
        buf = ptr(ptr(pos + 60))
        size, = unpack_from('<I', data, buf+20)
        start = ptr(buf + 24)
        if size != count*stride or stride != unpack_from('<I', data, buf+36)[0]:
            raise ValueError('Unexpected castle vertex stream')
        if not 0 < start <= len(data) - size:
            raise ValueError('Castle vertex stream outside the model')
        spans.append(range(start, start + size, stride))
    return spans


def frame(data):
    """Reframe the source landscape at the wider 496-unit horizontal field of view."""
    def rel(p):
        return p + unpack_from('<i', data, p)[0]

    # Preserve the original allocation and change only the strip indices.
    meshes = _meshes(data)
    face = rel(rel(rel(rel(meshes[5]+48))+16))
    desc = rel(rel(face+4))
    idx = rel(desc+12)
    if (unpack_from('<I', data, desc)[0] != 0x1401 or
            unpack_from('<I', data, desc+8)[0] != 18 or
            not 0 < idx <= len(data)-18 or max(data[idx:idx+18]) >= 8):
        raise ValueError('Unexpected castle indices')
    for i in range(3):
        a = i*2
        pack_into('<6B', data, idx+6*i, a, a+1, a+2, a+2, a+1, a+3)

    for group, offsets in enumerate(shapes(data)):
        for at in offsets:
            x, y, z = unpack_from('<3f', data, at)
            # Keep the turrets clear of the first two scrolling hill meshes.
            if group == 4 and y > 60:
                y += 20
            if group == 7:
                if x < 150:
                    uv = unpack_from('<f', data, at + 24)[0]
                    if uv >= 1.5:
                        # The source cyan cap needs the full top arc,
                        # including the left edge of Gold's partial mesh.
                        pack_into('<f', data, at + 24, uv + .25)
                        if y > 0:
                            y = 168
                            pack_into('<f', data, at + 28, .95)
                    x = x*1.24 + 329
                    y -= 10
                elif x < 500:
                    x = x*1.23 + 101 if x <= 405 else x*1.035 + 180
                    y += 18
                elif x < 900:
                    x += 46
                    y -= 8
            if group == 8:
                if x < 100:
                    x += 944
                elif x < 340:
                    x += 1050
                elif x < 430:
                    uv = unpack_from('<f', data, at + 12)[0]
                    pack_into('<f', data, at + 12, uv + .25)
                    x += 28
                elif x < 660:
                    x += 570
                elif x < 850:
                    x += 320
            # Extend horizontal sky geometry and preserve cloud density.
            if group in (3, 4, 10, 11):
                old = x
                if x < 0:
                    x -= 100
                if x > 2700:
                    x += 100
                if group == 10 and x != old:
                    u = unpack_from('<f', data, at + 12)[0]
                    new_u = u + (x - old)*.0037
                    if 145 < y < 215:
                        new_u = -4.15 + .82*(new_u + .238 + 4.15)
                    elif 95 < y < 145:
                        new_u = -5.83 + .81*(new_u + .075 + 5.83)
                    pack_into('<f', data, at + 12, new_u)
            if group in (6, 9, 10):
                if group == 10 and 145 < y < 215:
                    y -= 20
                elif group == 10 and 95 < y < 145:
                    y += 7
                elif group == 9:
                    y += 4
                y = 80 + (y - 80)*1.38
                if group == 6:
                    x += 660
                    y -= 16
            if group == 11:
                y *= 1.16
            if group in (6, 9):
                y += 5
            if group == 5:
                # Split the arch into three strips to devote more texels
                # to its stonework, leaving room for the animated flags.
                j = (at - offsets.start)//offsets.step
                column, lower = divmod(j, 2)
                p = (-164, -73, 73, 164)[column]
                u = (0, 20, 215, 256)[column]
                v = 128 if lower else (77 if column in (0, 3) else 3)
                x = (123 + p)*.9375 - 19
                y = 14.94 + (118 - (v-3)/1.20)*.9575
                x = (x - 96.22)*1.468 + 113
                y = (y - 41)*1.426 + 25
                pack_into('<2f', data, at+12, u/256, 1-v/128)
            # Flag anchors are local to their animation nodes.
            if group < 3:
                tx, ty = ((96.224, 122), (65, 84), (128, 84))[group]
                u, v = unpack_from('<2f', data, at+12)
                u = (229 + 25*(u-.787)/.198)/256
                v = 1 - (2 + 21*(.96-v)/.292)/128
                pack_into('<2f', data, at+12, u, v)
                x = (x + tx - 96.22)*1.468 + 113 - tx + (0, -3, 1)[group]
                y = (y + ty - 41)*1.426 + 25 - ty + (3 if group else 0)
            pack_into('<3f', data, at, x, y, z)


def clear_sky():
    """Supply a neutral multiplier for the castle's native sky pass."""
    src = ROMFS / 'Model' / 'Distant_View'
    if (src / 'dv_WClear.bctex').exists():
        raise ValueError('Refusing to shadow an existing sky texture')
    data = bytearray((src / 'dv_noise.bctex').read_bytes())
    if pages(data) != {'dv_noise': Page(32, 32, 12, 512, 384)} or len(data) != 896:
        raise ValueError('Unexpected native sky texture')
    data[384:] = bytes.fromhex('0000000000ffffff') * 64
    path = OUTPUT / 'dv_WClear.bctex'
    path.write_bytes(data)
    return path


def build():
    models = (castle(), build_cave(), crystal_cave(), *wgrass.build(),
              *meadow(), keep.build(), *shore.build(), *reef.build(), *highsky.build(), ridge.build(), *fortress.build(), clear_sky())
    if os.getenv('TWIN_TOWERS') == '1':
        models += (court.build(),)
    return models


if __name__ == '__main__':
    build()
