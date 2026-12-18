"""Project the 1-3 meadow onto the native Nohara parallax tracks.

The six near pairs, two runs of fogged hills and the small distant silhouettes
come from separate portions of the same 0102 landscape. Preserve that depth
when the view travels from the first two question blocks to the goal.
"""
from math import sqrt
from struct import pack_into, unpack_from

from backdrops import Band, ModelSource, generate, pages
from wgrass import fields, frame, streams


def _buffers(data):
    """Locate the native triangle lists and the constant colour attribute."""
    end = min(page.offset for page in pages(data).values())

    def word(pos):
        return unpack_from('<I', data, pos)[0]

    def ptr(pos):
        offset = pos + unpack_from('<i', data, pos)[0]
        if not 0 < offset < end:
            raise ValueError("Nohara scene pointer is outside its model")
        return offset

    meshes = [i for i in range(0, end-64, 4)
              if data[i+4:i+8] == b'SOBJ' and word(i) == 0x10000001]
    if len(meshes) != 8 or word(meshes[5]+56) != 3:
        raise ValueError("Unexpected Nohara mesh layout")
    color = ptr(ptr(meshes[5]+60) + 8)
    if unpack_from('<5I', data, color) != (0x80000000, 3, 1, 0x1406, 4):
        raise ValueError("Expected a fixed RGBA attribute")
    start = ptr(color+28)
    if start+16 > end or word(color+24) != 4:
        raise ValueError("Invalid Nohara colour buffer")
    spans = {}
    for i, length in ((3, 171), (4, 60)):
        subset = ptr(ptr(meshes[i]+48))
        face = ptr(ptr(subset+16))
        desc = ptr(ptr(face+4))
        index = ptr(desc+12)
        if word(desc) != 0x1401 or word(desc+8) != length or index+length > end:
            raise ValueError("Unexpected Nohara triangle layout")
        spans[i] = (index, length)
    return start, spans


def _indices(data, span, buffer, values):
    """Write a strip as a native u8 triangle list within its original budget."""
    start, count = buffer
    if len(values) > count or len(values) % 3 or max(values) >= len(span):
        raise ValueError("Invalid hill index list")
    if max(data[start:start+count]) >= len(span):
        raise ValueError("Unexpected Nohara index span")
    data[start:start+count] = bytes(values) + bytes(count - len(values))


def _strip(data, span, group, buffer, hills):
    index = []
    n = 0
    columns = 3 if group == 3 else 2
    for center, width, top, bottom, x0, x1 in hills:
        for i in range(columns):
            t = i / (columns - 1)
            x = center + width*(t-.5)
            u = (x0 + t*(x1-x0))/256
            for y, v in ((bottom, 2/128), (top, 127/128)):
                if group == 3:
                    nx = (2*t - 1)*.93
                    nz = sqrt(1-nx*nx)
                    pack_into('<8f', data, span[n], x, y, 105*nz, nx, 0, nz, u, v)
                else:
                    pack_into('<5f4B', data, span[n], x, y, -2.57, u, v, 255, 255, 255, 255)
                n += 1
            if i:
                index += (n-4, n-2, n-3, n-3, n-2, n-1)
    for offset in span[n:]:
        data[offset:offset+span.step] = data[span[n-1]:span[n-1]+span.step]
    _indices(data, span, buffer, index)


def geometry(data):
    frame(data, False)
    color, buffers = _buffers(data)
    # The constant blue tint on Gold's second cloud mesh would turn the
    # distant yellow and pink silhouettes turquoise.
    pack_into('<4f', data, color, 1., 1., 1., .89)
    layers = streams(data)
    # The source near pair recurs every 360 units, with the blue hill 125
    # units to the left of the green one. Perspective expands the period
    # to 381 units in the full-width 1-3 camera.
    near = []
    for pair in range(-1, 5):
        x = 11 + pair*381
        near.append((x, 107, 182, -77, 194, 254))
        near.append((x+129, 107, 201, -79, 2, 62))
    _strip(data, layers[3], 3, buffers[3], near)
    middle = []
    for repeat in range(2):
        x = 14 + 774*repeat
        middle += [(x, 81, 150, -44, 65, 105),
                   (x+236, 81, 150, -44, 108, 148),
                   (x+364, 78, 136, -44, 151, 191),
                   (x+673, 78, 136, -44, 151, 191)]
    middle.append((1562, 81, 150, -44, 65, 105))
    _strip(data, layers[4], 4, buffers[4], middle)
    # The Wii clouds are all behind both sets of dotted hills. Keep them
    # on the native sky bands and retire Nohara's two cut-in cloud layers.
    for at in layers[2]:
        pack_into('<f', data, at+4, 0.)
    distant = ((84, 110, 53, 2), (112, 99, 46, 45),
               (314, 95, 46, 2), (353, 102, 48, 45),
               (449, 110, 53, 87), (478, 97, 48, 2),
               (623, 112, 53, 87), (751, 109, 55, 2), (790, 98, 48, 45))
    for j, (cx, top, width, left) in enumerate(distant):
        for k in range(4):
            x = cx + width*(.44 if k & 1 else -.44)
            y = top-11 if k >= 2 else top-2*width
            u = (left + (38 if k & 1 else 0))/128
            v = (63 if k >= 2 else 1)/64
            pack_into('<5f', data, layers[5][j*4+k], x, y, -48, u, v)
    bands = ((127, 151, .79, -.08), (170, 204, .83, .30),
             (226, 271, .93, -.19), (333, 396, .94, -.03))
    for j, at in enumerate(layers[6]):
        lo, hi, zoom, shift = bands[j//4]
        pack_into('<f', data, at+4, hi if j%4 >= 2 else lo)
        u, = unpack_from('<f', data, at+12)
        pack_into('<f', data, at+12, u*zoom + shift)
    for at in layers[7]:
        y, = unpack_from('<f', data, at+4)
        pack_into('<f', data, at+4, .795*y)
        u, = unpack_from('<f', data, at+12)
        pack_into('<f', data, at+12, .65*u+.027)
    for at in layers[1]:
        y, = unpack_from('<f', data, at + 4)
        pack_into('<f', data, at + 4, y-16)
        u, = unpack_from('<f', data, at + 24)
        pack_into('<f', data, at + 24, u + .0435)


def mountains(source):
    sheet = Band(256, 128)
    for poly, start, width, style in ((13, 0, 64, 111), (12, 192, 64, 114),
                                     (17, 64, 43, 111), (18, 107, 43, 111),
                                     (16, 150, 42, 111)):
        _, tex, s, t, verts, faces = source.draw[poly]
        xx, yy, _ = zip(*(v[0] for v in verts))
        mid, top = .5*(max(xx)+min(xx)), max(yy)
        scale = (width-7)/(max(xx)-min(xx))
        clip = (start, 0, start+width, 128)

        def project(x, y, z):
            return start+.5*width+(x-mid)*scale, 3.5+(top-y)*scale, z

        sheet.project(source, [poly], style, project, clip)
        if poly < 14:
            shine = [(project(*v[0]), v[1], v[3], (*v[2][:3], 92)) for v in verts]
            sheet.add(tex, s, t, 80 if poly == 13 else style-100, shine, faces, clip)
    return sheet


def render(alias):
    atlas = []
    near = ModelSource('bgA_0102', atlas)
    far = ModelSource('bgB_0102', atlas)
    floor = fields(near, far, False)
    # The fogged hills have their own scrolling mesh here, so omit the
    # fixed silhouette on the common far bank.
    if unpack_from('<I', floor.draws[2])[0] != far.images['B_nohara_yama_G_boke']:
        raise ValueError("Unexpected 0102 far bank")
    del floor.draws[2]
    small = Band(128, 32)
    large = Band(128, 64)
    cloud = far.images['B_nohara_kumo2']
    small.quad(cloud, (25, 4, 78, 25), 110)
    for left, colour in ((2, 'Y'), (45, 'R'), (87, 'G')):
        large.quad(far.images['B_nohara_yama_'+colour+'_boke'], (left, 2, 37, 60), 106)
    path = generate('Nohara', alias, atlas, {
        'mountain1': (mountains(near), .60),
        'ground1': (floor, .56),
        'cloud1': (small, .7),
        'cloud2': (large, .72),
    })
    data = bytearray(path.read_bytes())
    geometry(data)
    path.write_bytes(data)
    return path


def build():
    # The source uses the same two landscape archives in both exteriors.
    # Keep separate names for their independent camera entry points.
    return render('WField'), render('WCloud')


if __name__ == '__main__':
    build()
