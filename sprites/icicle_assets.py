"""Convert the supplied Wii's icicles to Gold item geometry and motion tables."""
import argparse
import os
from collections import Counter
from hashlib import sha256
from math import sqrt
from pathlib import Path
from struct import unpack_from

if __package__:
    from .rider_assets import OBJECT, OUTPUT, w, motion, compact, model_blob, save, transform
else:
    from rider_assets import OBJECT, OUTPUT, w, motion, compact, model_blob, save, transform
import wii

SOURCES = {
    'obj_turara_kotei': '993289030d433a2a853d2cc4af7ad2a4b8414d1bcb2cc8211b90bb61d2805243',
    'obj_turara_rakka': '45fbb71131d49f2c05bc6e3c885413007f5d3e12be4d41940710a24638d2ef4e',
    'obj_turara_rakka_Big': '8f17647c7f34b880fe8fef564d2d95e8bd47c0681a9b6a605085ad2d794d38af',
}
ROOMS = {('03-03', 2): (43, 9, 0), ('03-03', 3): (48, 98, 5),
         ('03-24', 1): (0, 0, 8)}


def placements(stage, area):
    raw = wii.load_wii(wii.STAGE / (stage + '.arc'))[f'course/course{area}.bin']
    items = []
    for row in wii.rows(wii.blocks(raw)[7], 16, b'\xff' * 4):
        kind, x, y, d, zone = unpack_from('>3H2xIB', row)
        if kind not in (201, 265, 311):
            continue
        if kind in (201, 265) and d not in (0, 1):
            raise ValueError('Unknown small icicle size')
        if kind == 311 and d not in (0, 1, 0xa10, 0xd10, 0xd11, 0x10d10):
            raise ValueError('Unknown large icicle mode')
        items.append((kind, x, y, d, zone))
    counts = Counter(item[0] for item in items)
    if tuple(counts[k] for k in (201, 265, 311)) != ROOMS[stage, area]:
        raise ValueError(f'Unexpected icicle placements in {stage} area {area}')
    return sorted(items, key=lambda r: (r[4], r[1], r[2]))


def load(name):
    raw = (OBJECT / (name + '.arc')).read_bytes()
    if sha256(raw).hexdigest() != SOURCES[name]:
        raise ValueError('Unexpected Wii Object/' + name + '.arc')
    b, = wii.load_wii(raw).values()
    w.load(b)
    return {n: p for g, n, p in w.brres(b) if g.startswith(('3DModels', 'AnmChr'))}


def intensity(name):
    """Read GX I8 or IA8, using the intensity plane of the latter."""
    p = w.idx[name]
    sx, sy, fmt = w.get(p + 28, 'HHI')
    if fmt not in (1, 3):
        raise ValueError('Unexpected ice texture format')
    src = p + w.u(w.data, p + 16)
    tile = 8 if fmt == 1 else 4
    rows = [[0] * sx for _ in range(sy)]
    for ty in range(0, sy, 4):
        for tx in range(0, sx, tile):
            for y in range(4):
                for x in range(tile):
                    src += 1 if fmt == 1 else 2
                    rows[ty+y][tx+x] = w.data[src-1] / 255
    return rows


def colors(material):
    """Read signed GX TEV registers 0, 1 and 2 from this material."""
    dl = material + w.u(w.data, material + 60)
    regs = {}
    for at in range(dl, dl + 96):
        tag, selector = w.data[at:at+2]
        if tag == 0x61 and 0xe2 <= selector <= 0xe7 and w.data[at+2] < 128:
            value = w.u(w.data, at+1)
            regs[selector] = value & 2047, (value >> 12) & 2047
    return [(regs[k][0], regs[k+1][1], regs[k+1][0], regs[k][1])
            for k in (0xe2, 0xe4, 0xe6)]


def texture(p, moving, giant):
    # The Wii combines an opaque back face and translucent crystal facets.
    # Bake their GX color ramps into one ETC1 atlas. The two source meshes
    # still shade separately, and turn with the supplied CHR0 animation.
    inner, outer = list(w.groups(p, 8).values())
    crystal, rim = colors(inner), colors(outer)
    inside = intensity('ice_inside')
    outside = intensity('ice_outside')
    env = intensity('turara_env2' if moving and not giant else 'turara_env1')
    light = intensity('ice_HighLight') if not giant else None
    size = len(inside)
    result = []
    for y in range(size):
        row = []
        for layer in (0, 1):
            for x in range(size):
                i = inside[y][x]
                o = outside[y][x]
                # Camera-space reflection is approximated in material space
                # so the render path never has to rewrite a live texture.
                # Follow a reflection down the narrowing cone. The outer
                # mesh uses the original front projection across its base.
                u = x/size
                if giant:
                    u = min(.999, max(0, .5+(u-.5)/(1-.90*y/size)))
                e = env[y*len(env)//size][int(u*len(env[0]))]
                h = light[y//2][x//2] if light else 0
                a = (crystal[1][3] * (1-i) + crystal[0][3] * i) / 255
                rgb = []
                for c in range(3):
                    core = min(255, 2 * (crystal[1][c]*(1-i) + crystal[0][c]*i))
                    edge = min(255, 2 * (22 + rim[1][c]*(1-e) + rim[0][c]*e) + rim[2][c]*h)
                    if layer:
                        shade = edge * .84 + core * .16
                    else:
                        shade = core*a + edge*(1-a)
                    # The Gold item path amplifies the green and blue channels.
                    gain = ((.91, .79, .68) if giant else
                            (.71, .64, .60) if moving else (.79, .64, .61))[c]
                    hue = shade * .90 + o * 80 + 10 + (e * 25 if giant else 0)
                    rgb.append(max(0, min(255, round(hue * gain))))
                row.append(tuple(rgb))
        result.append(row)
    return result


def geometry(out, p, name, moving, giant, buried=False):
    verts, tris = [], []
    matrices = {}
    for node in w.groups(p, 1).values():
        v = w.get(node + 112, '12f')
        matrices[w.u(w.data, node + 16)] = [v[:4], v[4:8], v[8:]]
    for poly in (0, 1):
        points, faces = w.vertices(p, poly)
        base = len(verts)
        for bone, pos, normal, _, (u, v) in points:
            if not moving:
                pos = transform(matrices[bone], pos)
                normal = transform(matrices[bone], normal, False)
            scale = 1 / sqrt(sum(c*c for c in normal))
            normal = tuple(c * scale for c in normal)
            uv = ((min(.996, max(.004, u)) + poly) / 2, min(.996, max(.004, v)))
            if buried and pos[0] > 64:
                # On impact the last tile sinks into the surface and the
                # foreground occludes it in the original renderer.
                pos = (64, pos[1], pos[2])
            verts.append((pos, normal, uv, (255,)*4))
        tris.extend((base+a, base+c, base+b) for a, b, c in faces)
    model, _ = model_blob(verts, tris, texture(p, moving, giant))
    save(out / (name + '.bcres'), model)
    return f'    {{"{name}","Item/{name}",{len(model)},{len(verts)}}},'


def poses(archive, suffix, giant):
    # The moving meshes are fully attached to skl_root. The end joint is
    # a particle anchor. Gold's Mtx34 receives the original sampled pose.
    for curve, length in (('gura_anim', 32), ('rakka_anim', 47 if giant else 23)):
        track = motion.Clip(w.data[archive[curve+suffix]:], player=False)
        if track.end != length:
            raise ValueError('Unexpected icicle animation length')
        for tick in range(length):
            x = track.at('skl_root', tick)
            rot = motion.matrix(motion.quaternion(x[3:6]))
            pose = [[v*s for v, s in zip(row, x[:3])] + [x[j+6]]
                    for j, row in enumerate(rot)]
            yield '    {' + ','.join(map(str, compact(pose))) + '},'



def archive_table(ext):
    data = (Path(os.environ.get('NSMBW_EFFECT',OBJECT.parent/'Effect')) / ('effect_wnmario.' + ext)).read_bytes()
    if data[:4] != (b'REFF' if ext == 'breff' else b'REFT'):
        raise ValueError('Expected Wii effect archive')
    base = 24 + w.u(data, 24)
    row = base + 8
    table = {}
    for _ in range(w.H(data, base+4)):
        name = w.string(data, row+2)
        row += 2 + w.H(data, row)
        pos = base + w.u(data, row)
        size = w.u(data, row+4) + (64 if ext == 'breft' else 0)
        row += 8
        if pos+size > len(data):
            raise ValueError('Truncated effect file')
        table[name] = data[pos:pos+size]
    return table


def splinters():
    """Project four tumble angles per Wii ice fragment into the unused atlas cells."""
    from math import cos, sin, pi
    raw = (OBJECT/'ice_piece.arc').read_bytes()
    if sha256(raw).hexdigest() != '998abf6f61ab94396d1bb63eabe5833efa0a00983f3180634fba54de5d9de2a4':
        raise ValueError('Unexpected Object/ice_piece.arc')
    blob, = wii.load_wii(raw).values()
    w.load(blob)
    models = {n: p for g, n, p in w.brres(blob) if g.startswith('3DModels')}
    ice = intensity('ice_outside')
    for index in range(1, 4):
        model = models['icepiece0' + str(index)]
        spectrum = colors(next(iter(w.groups(model, 8).values())))
        vertices, faces = w.vertices(model, 0)
        radius = max(sqrt(sum(a*a for a in position)) for _, position, *_ in vertices)
        for turn in range(4):
            angle = turn*pi/2
            c, s = cos(angle), sin(angle)
            def project(vertex):
                _, (x, y, z), normal, _, (u, v) = vertex
                luminance = .6 + .4*abs(normal[2]*c-normal[0]*s)
                return (16+15*(x*c+z*s)/radius, 16-15*y/radius,
                        z*c-x*s, u, v, luminance)

            transformed = [project(vertex) for vertex in vertices]
            z_buffer = [-100.0]*1024
            samples = [(0, 0, 0, 0)]*1024
            for i, j, k in faces:
                a, b, d = transformed[i], transformed[j], transformed[k]
                da, db = a[0]-d[0], b[0]-d[0]
                ea, eb = a[1]-d[1], b[1]-d[1]
                area = da*eb-db*ea
                if abs(area) < .0001:
                    continue
                for n in range(1024):
                    x, y = n%32+.5-d[0], n//32+.5-d[1]
                    m, l = (x*eb-y*db)/area, (y*da-x*ea)/area
                    if m < 0 or l < 0 or m+l > 1:
                        continue
                    def at(q):
                        return a[q]*m+b[q]*l+d[q]*(1-m-l)
                    depth = at(2)
                    if z_buffer[n] > depth:
                        continue
                    z_buffer[n] = depth
                    lum = at(5)
                    shade = ice[int(at(4)*128)%128][int(at(3)*128)%128]
                    samples[n] = tuple(round((start*shade+end*(1-shade))*lum)
                                       for start, end in zip(spectrum[0][:3], spectrum[1][:3]))+(255,)
            tile = []
            for y in range(0, 32, 2):
                for x in range(0, 32, 2):
                    values = [samples[y*32+x+k] for k in (0, 1, 32, 33)]
                    covered = sum(q[3] > 0 for q in values)
                    color = [round(sum(channel)/(17*(covered or 1))) for channel in zip(*values)]
                    tile.append(color[0]*4096+color[1]*256+color[2]*16+round(covered*3.75))
            yield tile


def particles():
    effects = archive_table('breff')
    textures = archive_table('breft')
    drip = effects['Wm_ob_icicle']
    if b'wmy_water01\0' not in drip:
        raise ValueError('Missing icicle particle image')
    life, spread = unpack_from('>HB', drip, 18)
    rate = unpack_from('>f', drip, 24)[0]
    size = unpack_from('>f', drip, 360)[0]
    gravity = unpack_from('>f', drip, 644)[0]
    if (life, spread, round(1/rate), size, round(gravity, 3)) != (50, 50, 100, 2.5, .1):
        raise ValueError('Unexpected Wii drip timing')
    grain = effects['Wm_ob_cmnboxgrain']
    if b'wmy_anm_smoke09' not in grain or unpack_from('>H', grain, 18)[0] != 15:
        raise ValueError('Unexpected ice fragment plume')
    sparkle = effects['Wm_ob_cmnicekira']
    smoke = effects['Wm_en_landsmoke_s']
    textures_used = ['wmy_water01']
    for emitter, prefix, amount in ((sparkle, 'kira', 10), (smoke, 'smoke', 9)):
        for i in range(1, amount+1):
            name = f'wmy_anm_{prefix}{i:02d}'
            if name.encode() + b'\0' not in emitter:
                raise ValueError('Missing effect animation frame')
            textures_used.append(name)
    # Downsample GX IA8 to a small, transient RGBA4 sheet (8 x 4 cells).
    sheet = bytearray(128*64*2)
    def texel(cell, j, pixel):
        x, y = cell % 8 * 16 + j % 16, cell // 8 * 16 + j // 16
        index = ((y >> 3)*16 + (x >> 3))*64
        for bit in range(3):
            index += ((x >> bit & 1) | (y >> bit & 1) << 1) << (bit*2)
        sheet[2*index:2*index+2] = pixel.to_bytes(2, 'little')
    for cell, name in enumerate(textures_used):
        blob = textures[name]
        if unpack_from('>HHIB', blob, 4) != (64, 64, 8192, 3):
            raise ValueError('Expected a 64 x 64 GX IA8 image')
        for j in range(256):
            tile = blob[64+32*j:96+32*j]
            alpha = sum(tile[::2])
            value = round(sum(a*i for a, i in zip(tile[::2], tile[1::2])) / (17*(alpha or 1)))
            pixel = value*0x1110 + round(alpha/(16*17))
            texel(cell, j, pixel)
    for cell, tile in enumerate(splinters(), len(textures_used)):
        for j, pixel in enumerate(tile):
            texel(cell, j, pixel)
    rows = [f'constexpr unsigned dripPeriod={round(1/rate)}, dripLife={life};',
            f'constexpr float dripSize={size:.1f}f, acceleration={gravity:.5f}f;',
            'alignas(128) static constexpr unsigned char frames[]={']
    rows.extend(','.join(map(str, sheet[i:i+64]))+',' for i in range(0, len(sheet), 64))
    return rows+['};']


def generate(out=OUTPUT):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    meshes, keys = [], []
    for kind, name in enumerate(SOURCES):
        archive = load(name)
        giant = kind == 2
        for suffix in (('',) if giant else ('_S', '_L')):
            index = len(meshes)
            meshes.append(geometry(out, archive[name+suffix], 'WiiIceSpire' + str(index),
                                   kind != 0, giant))
            if giant:
                meshes.append(geometry(out, archive[name], 'WiiIceSpire5', True, True, True))
            if kind:
                keys.extend(poses(archive, suffix, giant))
    rows = ['#pragma once', '#include "WiiIcicle.hpp"', 'namespace wii_icicle {',
            'struct Mesh { const char *name,*path; unsigned size,count; };',
            'constexpr Mesh meshes[]={', *meshes, '};',
            'constexpr short poses[][12]={', *keys, '};',
            'constexpr Point points[]={']
    for stage, area in ROOMS:
        wld, level = map(int, stage.split('-'))
        for t, x, y, d, zone in placements(stage, area):
            mesh = d if t == 201 else 2+d if t == 265 else 4
            rows.append('    {%d,%d,%d,%d,%d,%d,0x%x},' %
                        (x+8, y, (wld << 8) | level, area-1, zone, mesh, d))
    rows += ['};', *particles(), '} // namespace wii_icicle', '']
    save(out/'WiiIcicleData.hpp', '\n'.join(rows))


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('out', type=Path)
    generate(ap.parse_args().out)
