"""Decode the MDL0 models, materials and GX draw lists used on the map."""
import struct
from maps import H, get, groups, mesh, s, u

ID = (1., 0., 0., 0., 0., 1., 0., 0., 0., 0., 1., 0.)


def point(mat, v):
    x, y, z = v
    a, b, c, d, e, f, g, h, i, j, k, l = mat
    return a*x + b*y + c*z + d, e*x + f*y + g*z + h, i*x + j*y + k*z + l


def vector(mat, v):
    x, y, z = v
    a, b, c, _, e, f, g, _, i, j, k, _ = mat
    return a*x + b*y + c*z, e*x + f*y + g*z, i*x + j*y + k*z


def multiply(a, b):
    """Compose two row-major 3×4 affine transforms."""
    return tuple(sum(a[i+k] * b[k*4+j] for k in range(3)) + (a[i+3] if j == 3 else 0)
                 for i in (0, 4, 8) for j in range(4))


def array(tables, kind, index):
    if index < 0:
        return []
    pos = tables[kind][index][1]
    _, type_id, divisor, stride, count = get(pos + 20, '2I2BH')
    base = pos + u(mesh.data, pos + 8)
    if kind == 4:
        if type_id != 5 or divisor != 4:
            raise ValueError('Unsupported vertex color format')
        return [get(base + k * 4, '4B') for k in range(count)]
    fmt = 'BbHhf'[type_id]
    size = stride // struct.calcsize('>' + fmt)
    row = struct.Struct('>' + fmt * size)
    scale = 1.0 / (1 << divisor) if type_id != 4 else 1.0
    if row.size != stride:
        raise ValueError('Invalid vertex stride')
    pad = (0.,) if kind == 2 and size == 2 else ()
    return [tuple(t * scale for t in row.unpack_from(mesh.data, base + k*stride)) + pad
            for k in range(count)]


def triangulate(op, strip):
    for j in range(2, len(strip)):
        x, y, z = strip[j-2:j+1]
        if op == 0x98:        # triangle strip
            tri = (x, y, z) if j % 2 == 0 else (y, x, z)
        elif op == 0x90:      # triangles
            if j % 3 != 2:
                continue
            tri = x, y, z
        elif op == 0xa0:      # fan
            tri = strip[0], y, z
        elif op == 0x80:      # quads
            if j % 4 < 2:
                continue
            tri = strip[j - j % 4], y, z
        if len(set(tri)) == 3:
            yield tri


class Model:
    def __init__(self, offset):
        self.group = {g: list(groups(offset, g).items()) for g in (0, 1, 2, 3, 4, 5, 8, 10)}
        self.bones = {u(mesh.data, p + 16): (name, get(p + 112, '12f'))
                      for name, p in self.group[1]}
        self.arr = {}

    def data(self, kind, index):
        key = kind, index
        if key not in self.arr:
            self.arr[key] = array(self.group, kind, index)
        return self.arr[key]

    def material(self, index):
        name, pos = self.group[8][index]
        count = u(mesh.data, pos + 44)
        base = pos + u(mesh.data, pos + 48)
        textures = []
        for i in range(count):
            p = base + 52*i
            tex = mesh.string(mesh.data, p + s(mesh.data, p))
            textures.append((tex, *get(p + 24, '2I')))
        return name, textures

    def calls(self):
        """Give material, polygon, bone and translucency for each author draw."""
        for name, p in self.group[0]:
            if not name.startswith('Draw'):
                continue
            while mesh.data[p] == 4:
                mat, poly, bone, _ = get(p + 1, 'HHHB')
                p += 8
                yield mat, poly, bone, name == 'DrawXlu'
            if mesh.data[p] != 1:
                raise ValueError(f'Unexpected end of {name}')

    def shape(self, poly):
        """Decode indexed position, normal, RGBA and up to two UV sets."""
        data = mesh.data
        name, p = self.group[10][poly]
        root = s(data, p+8)
        lo, hi, _ = get(p+12, 'III')
        stride = bin(lo & 511).count('1')
        attrs = [lo >> i & 3 for i in (9, 11, 13, 15)] + [hi >> (2*i) & 3 for i in range(8)]
        if any(attrs[6:]) or attrs[3] or 1 in attrs:
            raise ValueError(f'Unsupported descriptor in {name}')
        fmt = '>' + 'B' * stride + ''.join('B' if attr == 2 else 'H' for attr in attrs if attr)
        row = struct.Struct(fmt)
        ids = get(p + 72, '6h')
        arrays = [self.data(g, i) if i >= 0 and attrs[j] else []
                  for j, (g, i) in enumerate(zip((2, 3, 4, 4, 5, 5), ids))]
        cursor = p + 36 + u(data, p + 44)
        end = cursor + u(data, p + 40)
        out, tris = [], []
        distinct, palette = {}, {}
        while cursor < end:
            op = data[cursor]
            cursor += 1
            if not op:
                continue
            if op in (0x20, 0x28, 0x30, 0x38):
                mid, addr = get(cursor, '2H')
                cursor += 4
                if op == 0x20:
                    palette[(addr & 4095) // 4] = mid
                continue
            if op not in (0x80, 0x90, 0x98, 0xa0):
                raise ValueError(f'Unexpected GX op {op:#x} for {name} at {cursor-1:#x}')
            count = H(data, cursor)
            cursor += 2
            strip = []
            for _ in range(count):
                indices = row.unpack_from(data, cursor)
                cursor += row.size
                bone = palette[indices[0]] if lo & 1 else root
                key = (bone, *indices[stride:])
                if key not in distinct:
                    distinct[key] = len(out)
                    entries = iter(indices[stride:])
                    fields = [arr[next(entries)] if v else () for v, arr in zip(attrs, arrays)]
                    pos, nrm, col, _, uv, uv1 = fields
                    out.append((bone, pos, nrm or (0., 1., 0.), col or (255,)*4,
                                uv or (0., 0.), uv1 or uv or (0., 0.)))
                strip.append(distinct[key])
            tris.extend(triangulate(op, strip))
        return out, tris

    def transformed(self, poly, outer=ID):
        verts, tris = self.shape(poly)
        matrices = {bone: multiply(outer, self.bones.get(bone, ('', ID))[1])
                    for bone in {v[0] for v in verts}}
        return [(point(matrices[j], pos), vector(matrices[j], nrm), col, uv, uv1)
                for j, pos, nrm, col, uv, uv1 in verts], tris
