"""Build the rideable winged enemies from a locally supplied Wii disc.

The ordinary Gold item mesh is followed by compact rest vertices and animation
matrices in its image block. The game reads these tables only while the model
is loaded. Nothing from the disc is included in the source package.
"""
from hashlib import sha256
from struct import pack, pack_into

if __package__:
    from .rider_assets import (OBJECT, OUTPUT, Rig, clips, load_wii, model_blob,
                               save, transform, w)
else:
    from rider_assets import (OBJECT, OUTPUT, Rig, clips, load_wii, model_blob,
                              save, transform, w)

# Wii USA revision 2. Entries must retain the order in WiiFlying.hpp.
SOURCES = (
    ('met_pata', 'WiiWing', '5155e442ff6caaf500d19ddfcc025b5eeac871990b26bd6685481ffceebd597f'),
    ('met_pataBig', 'WiiHeavy', 'dbd8817e358f96e3d4533111242ec701df9c7938844e31b563f8f69ddac06061'),
    ('manjirou', 'WiiRay', '908c770f784f91bccc0030827f81dcceed98d67dd9dda85c6faf80cc1b339b37'),
)


def compose(a, b):
    """World pose times inverse bind, both row-major 3x4."""
    return tuple(tuple(sum(row[j] * b[j][k] for j in range(3)) +
                       (row[3] if k == 3 else 0) for k in range(4)) for row in a)


class Skeleton(Rig):
    def __init__(self, model):
        self.joints = []
        self.inverse = {}
        self.blends = {}
        for name, p in w.groups(model, 1).items():
            joint = w.u(w.data, p + 16)
            offset = w.s(w.data, p + 92)
            parent = w.u(w.data, p + offset + 16) if offset else None
            self.joints.append((name, joint, parent, w.u(w.data, p + 20),
                                w.get(p + 32, '9f'), w.get(p + 112, '12f')))
            self.inverse[joint] = tuple(w.get(p + 160 + i * 16, '4f') for i in range(3))
        # The ray has 24 blended matrices in addition to its rigid bones.
        p = w.groups(model, 0).get('NodeMix')
        while p and w.data[p] != 1:
            if w.data[p] == 5:
                p += 5
                continue
            if w.data[p] != 3:
                raise ValueError('Unrecognized MDL0 skinning command')
            target, count = w.get(p + 1, 'HB')
            self.blends[target] = [w.get(p + 4 + 6*i, 'Hf') for i in range(count)]
            p += 4 + count * 6

    def sample(self, clip, frame):
        matrices = self.at(clip, frame)
        if self.blends:
            skin = {j: compose(mat, self.inverse[j]) for j, mat in matrices.items()}
            for j, influences in self.blends.items():
                matrices[j] = tuple(tuple(sum(skin[k][r][c] * weight for k, weight in influences)
                                          for c in range(4)) for r in range(3))
        return matrices


def rgba8(name):
    """Read a tiled GX RGBA8 texture. Gold's ETC1 model uses its RGB channels."""
    node = w.idx[name]
    width, height, kind = w.get(node + 28, 'HHI')
    assert kind == 6 and width % 4 == height % 4 == 0
    data = w.data
    cursor = node + w.u(data, node + 16)
    image = [[None] * width for _ in range(height)]
    for y in range(0, height, 4):
        for x in range(0, width, 4):
            for i in range(16):
                p = cursor + 2*i
                image[y + i//4][x + i%4] = (data[p+1], data[p+32], data[p+33])
            cursor += 64
    return image


def material(name):
    if name == 'manjirou':
        # Use the original eyes. The Wii lens layer uses a separate
        # transparent material and scrolling UVs, omitted on the 3DS.
        body, detail = w.rgb5a3('manjirou_body'), w.rgb5a3('manjirou_eye')
        parts = (0, 1)
    else:
        body = w.cmpr(name) if name == 'met_pata' else rgba8(name)
        detail = w.cmpr(name + '_shell')
        parts = (1, 0) if name == 'met_pata' else (0, 1)
    image = [row + [detail[y % len(detail)][x % len(detail[0])] for x in range(192)]
             for y, row in enumerate(body)]
    return image, parts, len(detail[0]), len(detail)


def mesh(name, model):
    image, parts, width, height = material(name)
    points, faces = [], []
    for part, polygon in enumerate(parts):
        vertices, triangles = w.vertices(model, polygon)
        start = len(points)
        for joint, pos, normal, color, (s, t) in vertices:
            if part:
                # Shell UVs occupy the preceding tile in the Wii sampler.
                s += {'met_pata': 1, 'met_pataBig': 2, 'manjirou': 0}[name]
                u, v = 64 + width * s, height * t
                u = max(64.5, min(64 + width - .5, u))
                v = max(.5, min(height - .5, v))
            else:
                # GX_MIRROR is used on both body axes.
                u = max(.5, min(63.5, 64 * (1 - abs(s % 2 - 1))))
                v = max(.5, min(127.5, 128 * (1 - abs(t % 2 - 1))))
            points.append((joint, pos, normal, (u / 256, v / 128), color))
        faces.extend((start + a, start + c, start + b) for a, b, c in triangles)
    return points, faces, image


def pose(data, matrix):
    for vertex in data:
        j, p, n, uv, color = vertex
        yield transform(matrix[j], p), transform(matrix[j], n, False), uv, color


def pack_pose(matrix):
    # Translation has ±256 px of range, linear coefficients have ±8.
    return pack('<12h', *(round(value * (128 if column == 3 else 4096))
                          for row in matrix for column, value in enumerate(row)))


def build(name, key, expected):
    source = (OBJECT / (name + '.arc')).read_bytes()
    if sha256(source).hexdigest() != expected:
        raise ValueError('Expected Wii USA revision 2 Object/' + name + '.arc')
    data = load_wii(source)['g3d/' + name + '.brres']
    w.load(data)
    model = next(p for group, _, p in w.brres(data) if group.startswith('3DModels'))
    rig = Skeleton(model)
    points, faces, image = mesh(name, model)
    anim = clips(data)['wait']
    joint_count = max(j for j, *_ in points) + 1
    initial = list(pose(points, rig.sample(anim, 0)))
    payload, vertex = model_blob(initial, faces, image)
    buffer = bytearray(payload)
    buffer.extend(bytes(-len(buffer) % 32))
    rest = len(buffer)
    for joint, pos, normal, _, _ in points:
        buffer += pack('<3h3hH', *(round(v * 128) for v in pos),
                       *(round(v * 16384) for v in normal), joint)
    buffer.extend(bytes(-len(buffer) % 32))
    transforms = len(buffer)
    for frame in range(0, anim.end, 2):
        sample = rig.sample(anim, frame)
        for j in range(joint_count):
            buffer += pack_pose(sample[j])
    buffer.extend(bytes(-len(buffer) % 128))
    pack_into('<I', buffer, 12, len(buffer))
    pack_into('<I', buffer, 0x4b7c, len(buffer) - 0x4b78)
    save(OUTPUT / (key + '.bcres'), bytes(buffer))
    print(key, len(points), 'vertices,', len(faces), 'triangles,', anim.end, 'frames,',
          len(buffer), 'bytes')
    return (key, len(buffer), vertex, len(points), rest, transforms, joint_count, anim.end)


def routes(stage):
    import wii
    from struct import unpack_from
    room = load_wii(wii.STAGE / (stage + '.arc'))['course/course1.bin']
    result = []
    codes = {291: 'Wing', 292: 'Heavy', 224: 'Ray', 235: 'Gate'}
    for row in wii.rows(wii.blocks(room)[7], 16, b'\xff' * 4):
        kind, x, y, settings = unpack_from('>3H2xI', row)
        if kind in codes:
            result.append('    {%s,%d,%d,0x%x},' % (codes[kind], x, y, settings))
    expected = 72 if stage == '07-06' else 26
    if len(result) != expected:
        raise ValueError('Unexpected flying lift count in ' + stage)
    return result


def generate():
    OUTPUT.mkdir(exist_ok=True, parents=True)
    lines = ['#pragma once', 'namespace wii_flying {', 'static constexpr Mesh assets[]={']
    for entry in SOURCES:
        key, *values = build(*entry)
        lines.append('    {"%s","Item/%s",%s},' % (key, key, ','.join(map(str, values))))
    lines.extend(['};', 'static constexpr Route beetles[]={'])
    lines.extend(routes('07-06'))
    lines.extend(['};', 'static constexpr Route rays[]={'])
    lines.extend(routes('05-05'))
    lines.extend(['};', '}', ''])
    save(OUTPUT / 'WiiFlyingData.hpp', '\n'.join(lines))


if __name__ == '__main__':
    generate()
