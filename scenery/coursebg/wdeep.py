"""Build the two one-screen cave views used only in 01-01.

Project both source meshes once and bind each to its own depth plane. Keep
Gold's allocation, materials, object order, and paired stereoscopic pages.
"""
from struct import pack_into, unpack_from

from backdrops import Band, ModelSource, generate, pages


def streams(data):
    """Validate the little-endian Gold Chika model before modifying it."""
    def word(pos):
        return unpack_from('<I', data, pos)[0]

    def ptr(pos):
        offset = pos + unpack_from('<i', data, pos)[0]
        if not 0 < offset < len(data):
            raise ValueError('Cave model offset outside the file')
        return offset

    end = min(p.offset for p in pages(data).values())

    def objects(tag):
        return [p for p in range(0, end - 64, 4) if data[p+4:p+8] == tag]

    meshes = [p for p in objects(b'SOBJ') if word(p) == 0x10000001]
    materials = objects(b'MTOB')
    if len(meshes) != 5 or len(materials) != 5:
        raise ValueError('Unexpected Chika shape or material count')
    result = []
    for i, (count, stride, index_format, length) in enumerate(
            ((1123, 36, 0x1403, 8514), (4, 24, 0x1401, 6))):
        material = materials[2+i]
        label = ptr(material+12)
        if not data.startswith(f'Volume3D_Wall0{i}\0'.encode('ascii'), label):
            raise ValueError('Unexpected cave wall material')
        buf = ptr(ptr(meshes[i]+60))
        start = ptr(buf+24)
        if word(buf+20) != count*stride or word(buf+36) != stride:
            raise ValueError('Unexpected cave vertex layout')
        subset = ptr(ptr(meshes[i]+48))
        face = ptr(ptr(subset+16))
        desc = ptr(ptr(face+4))
        index = ptr(desc+12)
        if word(desc) != index_format or word(desc+8) != length:
            raise ValueError('Unexpected cave index layout')
        if max(start+count*stride, index+length) > end:
            raise ValueError('Cave geometry overlaps texture storage')
        result.append((material, start, stride, index, length))
    return result


def frame(data):
    for i, (material, start, stride, index, length) in enumerate(streams(data)):
        # A fixed 496 x 297.6 camera, centered on the room marker. Each
        # native layer has its own offset from the 320 x 192 reference view.
        px, py = ((.61, .77), (.68, .81))[i]
        left, bottom = -1 - 88*px, -52.8*py
        data[index:index+length] = bytes(length)
        pack_into('<6H' if i == 0 else '<6B', data, index, 0, 1, 2, 2, 1, 3)
        for j, (s, t) in enumerate(((0, 1), (0, 0), (1, 1), (1, 0))):
            pos = start + j*stride
            pack_into('<3f', data, pos, left+496*s, bottom+297.6*t, 0)
            if stride == 36:
                pack_into('<3f', data, pos+12, 0, 0, 1)
            pack_into('<2f4B', data, pos+stride-12, s, t, 255, 255, 255, 255)
        # Replace the native cyan multiplication with unit gain. Keep both
        # float and quantized copies of the combiner constant in sync.
        pack_into('<3f', data, material+0x74, .5, .5, .5)
        pack_into('<3B', data, material+0xe8, 128, 128, 128)


def build_cave():
    atlas = []
    near = ModelSource('bgA_0302', atlas)
    far = ModelSource('bgB_0302', atlas)
    surface = Band(512, 256)
    walls = Band(256, 128)

    def camera(x, y, z):
        d = 1.03 / (1 - z*.00044)
        return 254+d*x, 131-d*.842*y, z

    def deep(x, y, z):
        d = .93 / (1 - z*.0012)
        return 103+d*x, 66-d*.80*y, z

    def shaft(x, y, z):
        # Align the two original depth slices with the 3DS projection.
        adjust = 3.6 if z < -226 else -1.
        return 100.5 + .775*x + adjust, 64 - .38*y, z

    surface.project(near, [1, 2], 121, camera)
    surface.project(near, [0], 120, camera)
    walls.project(far, [2, 3], 124, deep)
    walls.project(far, [1], 122, deep)
    walls.project(far, [0], 123, shaft)

    columns = Band(32, 128)
    columns.quad(far.images['B_chika_hashira1'], (0, 0, 32, 128))
    lower = Band(256, 256)
    lower.quad(far.images['B_chika_iwa2'], (0, 0, 256, 256))
    back = Band(128, 128)
    back.quad(far.images['B_chika_iwa2'], (0, 0, 128, 128))
    target = generate('Chika', 'WDeep', atlas, {
        'Wall00': (surface, .72), 'Wall01': (walls, .68),
        'Wall02': (lower, .64), 'Hasira': (columns, .82),
        'BackGround': (back, .8),
    })
    data = bytearray(target.read_bytes())
    frame(data)
    target.write_bytes(data)
    return target
