"""Compile Wii t356 block sections and the recessed face pattern for Gold.

The generated models use immutable, preassembled geometry. Each size is
shared by every placement of that size. The stock actor retains its movement
state, event behavior and collision rectangle.
"""
from hashlib import sha256
from math import sqrt
from pathlib import Path
from struct import pack_into, unpack_from
from zlib import crc32

if __package__:
    from .beam_lighting import lightmap, scene_files
    from .icicle_assets import colors
    from .rider_assets import OBJECT, OUTPUT, load_wii, save, w
    from .rigid_assets import rigid_blob
else:
    from beam_lighting import lightmap, scene_files
    from icicle_assets import colors
    from rider_assets import OBJECT, OUTPUT, load_wii, save, w
    from rigid_assets import rigid_blob
import wii

SOURCE = '677e3b12745ef2f4a255b2ce70e1f9be6c3d551e47c62a74115242059084956a'
MODEL = 'lift_zen_toride'
BLOCKS = {'01-22': 21, '06-22': 2}
SECTIONS = ('L1', 'L2', 'L3', 'M1', 'M2', 'M3', 'R1', 'R2', 'R3', 'M4')


def sites():
    """Use the actual spawn and minimum two-cell dimensions of each t356."""
    for level, count in BLOCKS.items():
        world, stage = map(int, level.split('-'))
        raw = load_wii(wii.STAGE / (level + '.arc'))['course/course1.bin']
        found = 0
        for row in wii.rows(wii.blocks(raw)[7], 16, b'\xff' * 4):
            kind, x, y, settings, zone = unpack_from('>3H2xIB', row)
            if kind != 356:
                continue
            width = max(2, (settings & 15) + 1)
            height = max(2, (settings >> 4 & 15) + 1)
            yield (world << 8 | stage, zone, x, y, width, height)
            found += 1
        if count != found:
            raise ValueError('Unexpected t356 placement count in ' + level)


def layout(width, height):
    """Nine stretched sections with independent inset meshes on 48x32 centers."""
    if not 2 <= width <= 16 or not 2 <= height <= 16:
        raise ValueError('Outside the Wii block size range')
    for i, (x, sx) in enumerate(((8, 1), (8*width, width-2), (16*width-8, 1))):
        for j, (y, sy) in enumerate(((8, 1), (8*height, height-2), (16*height-8, 1))):
            if sx and sy:
                yield SECTIONS[i*3+j], x, -y, sx, sy
    # The source centers a 3-by-2 tile grid with half a cell of margin
    # for every odd extra tile. The insets retain their authored size.
    for j in range(height//2):
        for i in range((width+1)//3):
            yield 'M4', 16+8*((width-2)%3)+48*i, -16-8*(height%2)-32*j, 1, 1


def rgb565(name, material):
    """Resolve the Wii texture stage from its two signed color registers."""
    high, low, _ = colors(material)
    p = w.idx[name]
    if w.get(p+28, 'HHI') != (32, 32, 4):
        raise ValueError('Unexpected texture layout in ' + name)
    src = p + w.u(w.data, p+16)
    pixels = []
    for y in range(32):
        row = []
        for x in range(32):
            block = (y//4)*8 + x//4
            v = w.H(w.data, src+2*(block*16+(y%4)*4+x%4))
            rgb = ((v >> 11)/31, ((v >> 5) & 63)/63, (v & 31)/31)
            row.append(tuple(round(2*(low[k]+t*(high[k]-low[k])))
                             for k, t in enumerate(rgb)))
        pixels.append(row)
    return pixels


def normal(v):
    size = sqrt(sum(x*x for x in v))
    return tuple(x/size for x in v)


def light_colors(files):
    """Static tower lighting. Both towers use the same lights."""
    lamp = [tuple(lightmap(files, scene, sampler)
                  for sampler in ('lm_01mo', 'lm_02mo'))
            for scene in ('TorideScene', 'Toride2Scene')]
    if lamp[0] != lamp[1]:
        raise ValueError('Tower material lighting differs by room')
    (ambient, diffuse), (_, glints) = lamp[0]
    fill, curve, rgb = diffuse[0]
    if len(diffuse) != 1 or curve != 2 or [v[1] for v in glints] != [8, 4, 6, 3]:
        raise ValueError('Unexpected tower lamp response')
    specular = []
    for (x, y, z), power, channels in glints:
        if not any(channels):
            continue
        if len(set(channels)) != 1:
            raise ValueError('Expected a white reflection')
        # The type-1 LOBJs are specular half vectors. The last light
        # is a direct type-0 edge light.
        ray = normal((x, y, z+1)) if power in (4, 6) else (x, y, z)
        specular.append((ray, 1 << (power-2), channels[0]))

    def color(n):
        def dot(ray):
            return sum(x*y for x, y in zip(n, ray))
        lit = max(0, min(1, (15.5+31*dot(fill))/47))
        diffuse_rgb = tuple(min(255, round(a+lit*b)) for a, b in zip(ambient, rgb))
        highlight = sum(brightness * max(0, min(1, dot(ray)))**power
                        for ray, power, brightness in specular)
        return diffuse_rgb + (min(255, round(highlight)),)
    return color


def parts():
    raw = (OBJECT / (MODEL + '.arc')).read_bytes()
    if sha256(raw).hexdigest() != SOURCE:
        raise ValueError('Expected the original Wii ' + MODEL + '.arc')
    mesh, = load_wii(raw).values()
    w.load(mesh)
    illuminate = light_colors(scene_files())
    samples = {}
    atlas = [[(0, 0, 0)]*128 for _ in range(128)]
    for slot, section in enumerate(SECTIONS):
        name = MODEL + '_' + section
        ox, oy = slot%4*32, slot//4*32
        pixels = rgb565('M_' + name, w.B(name, 8, 0))
        for y, line in enumerate(pixels):
            atlas[oy+y][ox:ox+32] = line
        vertices, triangles = w.vertices(name, 0)
        transform = w.get(w.B(name, 1, 0)+0x70, '12f')
        body = []
        for _, pos, n, _, (u, v) in vertices:
            # Preserve the local bone translation. The recessed M4 mesh
            # sits in front of M2 by a fraction of a unit at its deepest.
            if not 0 <= u <= 1 or not 0 <= v <= 1:
                raise ValueError('Expected a clamped texture')
            p = tuple(a+t for a, t in zip(pos, transform[3::4]))
            uv = ((ox+.5+31*u)/128, (oy+.5+31*v)/128)
            body.append((p, n, uv, illuminate(normal(n))))
        samples[section] = body, triangles
    # Recover texture precision before ETC1 encoding. Normalize the small
    # color ranges per channel and apply the inverse in the vertex light.
    # This leaves the additive highlight independent of the surface color.
    maxima = tuple(max(row) for row in zip(*(rgb for line in atlas for rgb in line)))
    atlas = [[tuple(round(255*v/m) for v, m in zip(rgb, maxima))
              for rgb in line] for line in atlas]
    for key, (vertices, faces) in samples.items():
        for i, (p, n, uv, color) in enumerate(vertices):
            scaled = tuple(round(v*m/255) for v, m in zip(color, maxima))
            vertices[i] = (p, n, uv, scaled + (color[3],))
    return atlas, samples


def assemble(samples, width, height):
    vertices, faces = [], []
    for section, x, y, sx, sy in layout(width, height):
        source, triangles = samples[section]
        start = len(vertices)
        for (px, py, pz), n, uv, color in source:
            vertices.append(((x+sx*px, y+sy*py, pz), n, uv, color))
        # GX and the Gold item pass use opposite front-face winding.
        faces.extend((a+start, c+start, b+start) for a, b, c in triangles)
    return vertices, faces


def compile_model(vertices, faces, atlas):
    blob, start = rigid_blob(vertices, faces, atlas)
    data = bytearray(blob)
    # End the Gold combiner with the two original light channels.
    # Texture times RGB diffuse, plus the monochrome alpha highlight.
    src, _, operand, combine, _, scale = unpack_from('<6I', data, 0x834)
    if src & 15 != 3 or operand or combine & 0xffff or scale & 0xffff:
        raise ValueError('Expected the static item combiner')
    pack_into('<I', data, 0x834, (src & ~0xfff) | 3)
    pack_into('<I', data, 0x83c, operand | 0x200)
    pack_into('<I', data, 0x840, combine | 8)
    pack_into('<I', data, 0x6bc, crc32(data[0x7a4:0x84c]))
    return bytes(data)


def generate(output=OUTPUT):
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    placements = sorted(sites())
    atlas, samples = parts()
    sizes = sorted(set(p[4:] for p in placements))
    text = ['#pragma once', 'namespace wii_tower {',
            'static constexpr Mesh meshes[] = {']
    names = []
    for width, height in sizes:
        vertices, faces = assemble(samples, width, height)
        data = compile_model(vertices, faces, atlas)
        name = 'WiiTower%02d%02d' % (width, height)
        save(output / (name + '.bcres'), data)
        names.append(name)
        text.append('    {"%s","Item/%s",%d,%d},' %
                    (name, name, len(data), len(vertices)))
    text.extend(['};', 'static constexpr Site sites[] = {'])
    for key, zone, x, y, width, height in placements:
        shape = sizes.index((width, height))
        text.append('    {0x%04x,%d,%d,%d,%d,%d,%d},' %
                    (key, x, y, zone, width, height, shape))
    text.extend(['};', '} // namespace wii_tower'])
    save(output / 'WiiTowerData.hpp', '\n'.join(text)+'\n')
    return names


if __name__ == '__main__':
    generate()
