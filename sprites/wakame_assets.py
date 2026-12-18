"""Compile the animated sea plants from the supplied Wii Object archive.

The USA Rev 2 room actor adds (+8, -16) to the stage coordinates and seeds
its CHR0 phase with the integral X coordinate. Keep the original wait track
and MDL0 weighted vertices in an auxiliary part of the model, never in code.
"""
from collections import defaultdict
from hashlib import sha256
from struct import pack, pack_into, unpack_from

if __package__:
    from .flying_assets import Skeleton, pack_pose
    from .rider_assets import OBJECT, OUTPUT, clips, load_wii, save, w
    from .rigid_assets import rigid_blob
else:
    from flying_assets import Skeleton, pack_pose
    from rider_assets import OBJECT, OUTPUT, clips, load_wii, save, w
    from rigid_assets import rigid_blob
import wii

DIGEST = '93284157cf31f9e4a16ceaf8cb03821b519274c45470aef9c85586ec2a7f7e5b'
NAME = 'obj_sea_wakame'
KEY = 'WiiWakame'


def locations():
    for course, area, blocks, _ in wii.iter_areas():
        world, stage = map(int, course.split('-'))
        for row in wii.rows(blocks[7], 16, b'\xff'*4):
            actor, x, y, kind, zone = unpack_from('>3H2xIB', row)
            if actor == 453:
                if kind > 4:
                    raise ValueError('Unknown sea plant variant')
                yield world*256+stage, area-1, zone, x+8, y+16, kind


def capacity(sites):
    """At most six plants intersect a 640-unit view with 85-unit margins."""
    groups = defaultdict(list)
    for level, area, zone, x, _, _ in sites:
        groups[level, area, zone].append(x)
    return max(sum(x <= p <= x+810 for p in xs) for xs in groups.values() for x in xs)


def texture():
    # The GX sampler mirrors both axes. Keep the full UV span of triangles
    # crossing the seams by tiling out the complete image before ETC encoding.
    node = w.idx['obj_wakame']
    if w.get(node+28, 'HHI') != (64, 64, 5):
        raise ValueError('Expected the original RGB5A3 plant texture')
    start = node+w.u(w.data, node+16)

    def sample(x, y):
        x = x%64 if x&64 else 63-x%64
        y = y%64 if y&64 else 63-y%64
        block = (y//4)*16 + x//4
        word, = w.get(start+block*32+2*(4*(y%4)+x%4), 'H')
        if word&0x8000:
            color=tuple(((word>>shift)&31)*255//31 for shift in (10, 5, 0))
            # Restore the green reflected by the secondary light map.
            return tuple(min(255,round(c*g)) for c,g in zip(color,(1.14,1.5,.64)))
        return tuple(((word>>shift)&15)*17 for shift in (8, 4, 0))

    return [[sample(x, y) for x in range(256)] for y in range(128)]


def model(slots):
    source = (OBJECT/(NAME+'.arc')).read_bytes()
    if sha256(source).hexdigest() != DIGEST:
        raise ValueError('Expected the Wii USA Rev 2 obj_sea_wakame.arc')
    data = load_wii(source)['g3d/'+NAME+'.brres']
    w.load(data)
    mdl = next(p for g, _, p in w.brres(data) if g.startswith('3DModels'))
    rig = Skeleton(mdl)
    clip = clips(data)['wait']
    points, triangles = w.vertices(mdl, 0)
    count = len(points)
    joints = max(v[0] for v in points)+1
    if (count, len(triangles), joints, clip.end) != (253, 220, 22, 100):
        raise ValueError('Unexpected sea plant rig')
    # The rest of the site list, and every unoccupied instance in the
    # shared model, starts with all triangles collapsed on the same point.
    mesh = [((0., 0., 0.), n, ((u+1)/4, (v+1)/2), color)
            for _, _, n, color, (u, v) in points]
    faces = [(a+i*count, c+i*count, b+i*count)
             for i in range(slots) for a, b, c in triangles]
    # mat_wakame disables back-face culling. Keep both sides visible
    # without changing the native item renderer's culling state.
    faces += [(a,c,b) for a,b,c in faces]
    # Select the prelit leaf colour for both windings. The Gold item
    # lighting pass darkens the reversed side almost to black.
    payload, vertex = rigid_blob(mesh*slots, faces, texture(), prelit=True)
    model = bytearray(payload)
    model.extend(bytes(-len(model)%32))
    rest = len(model)
    for j, p, n, _, _ in points:
        model.extend(pack('<6hH', *(round(x*128) for x in p),
                          *(round(x*16384) for x in n), j))
    model.extend(bytes(-len(model)%32))
    track = len(model)
    for frame in range(0, clip.end, 2):
        palette = rig.sample(clip, frame)
        for j in range(joints):
            model.extend(pack_pose(palette[j]))
    model.extend(bytes(-len(model)%128))
    pack_into('<I', model, 12, len(model))
    pack_into('<I', model, 0x4b7c, len(model)-0x4b78)
    return bytes(model), (len(model), slots, count, vertex, rest, track, joints, clip.end)


def generate():
    sites = sorted(locations())
    blob, values = model(capacity(sites))
    OUTPUT.mkdir(exist_ok=True, parents=True)
    save(OUTPUT/(KEY+'.bcres'), blob)
    lines = ['#pragma once', 'namespace wii_wakame {',
             'static constexpr Mesh mesh={"%s","Item/%s",%s};' %
             (KEY, KEY, ','.join(map(str, values))),
             'static constexpr Site sites[]={']
    lines.extend('    {'+','.join(map(str, row))+'},' for row in sites)
    lines.extend(['};', '} // namespace wii_wakame', ''])
    save(OUTPUT/'WiiWakameData.hpp', '\n'.join(lines))
    print('Sea plants', len(sites), 'sites,', values[1], 'slots,', len(blob), 'bytes')


if __name__ == '__main__':
    generate()
