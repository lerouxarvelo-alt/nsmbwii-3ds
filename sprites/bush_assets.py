"""Convert the two independently swaying leaf meshes of each fruit bush."""
from collections import Counter, defaultdict
from hashlib import sha256
from math import radians, cos, sin
from pathlib import Path
from struct import unpack_from

if __package__:
    from .clamp_assets import rgb565
    from .rigid_assets import rigid_blob
    from .rider_assets import OBJECT, OUTPUT, load_wii, motion, save, w
else:
    from clamp_assets import rgb565
    from rigid_assets import rigid_blob
    from rider_assets import OBJECT, OUTPUT, load_wii, motion, save, w
import wii

SOURCES = (
    ('fruits_kusa', '01108bdfe0cb6030f11f4363aefa5669307b7df2ee6553dbbb2a5da45a9e63de'),
    ('fruits_kusa_gake', 'f25dbdb6299d108f62c82359d36fdc19d88f9fb35f272e79742f3c1626ca399c'),
)
RADIUS = (22, 32, 43, 56)
MAX_WIDTH = 640


def locations():
    for name, area, blocks, _ in wii.iter_areas():
        world, stage = map(int, name.split('-'))
        for record in wii.rows(blocks[7], 16, b'\xff'*4):
            actor, x, y, data, zone = unpack_from('>3H2xIB', record)
            if actor == 387:
                if data & ~0x13:
                    raise ValueError('Unsupported fruit bush')
                kind = (data >> 4)*4 + (data & 3)
                yield (world*256+stage, area-1, zone, x+8, y+16, kind)


def capacity(sites):
    """Reserve separate instances only for plants that fit in one camera."""
    groups = defaultdict(list)
    for stage, area, zone, x, y, kind in sites:
        groups[stage, area, zone, kind].append(x)
    peak = Counter()
    for (*_, kind), xs in groups.items():
        span = MAX_WIDTH + 2*RADIUS[kind % 4]
        peak[kind] = max(peak[kind], max(sum(x <= v <= x+span for v in xs) for x in xs))
    return peak


def parts():
    for base, (stem, digest) in enumerate(SOURCES):
        raw = (OBJECT/(stem+'.arc')).read_bytes()
        if sha256(raw).hexdigest() != digest:
            raise ValueError('Unexpected bush source '+stem)
        data = next(blob for blob in load_wii(raw).values() if blob[:4] == b'bres')
        w.load(data)
        resource = {(g.split('(')[0], n):p for g,n,p in w.brres(data)}
        image = rgb565('happa')
        for size, suffix in enumerate(('S','M','L','LL')):
            name = stem+'_'+suffix
            model = resource['3DModels', name]
            clip = motion.Clip(data[resource['AnmChr', name]:], player=False)
            root, left, right = clip.bones
            origin = clip.at(root, 0)
            if root != name or clip.end != 120 or tuple(origin[:6]) != (1,1,1,0,0,0):
                raise ValueError('Unexpected rig for '+name)
            for part, bone in enumerate((left, right)):
                transforms = [clip.at(bone, i) for i in range(120)]
                pivot = transforms[0][6:]
                if any(tuple(t[:5]) != (1,1,1,0,0) or t[6:] != pivot or
                       clip.at(root,i) != origin for i,t in enumerate(transforms)):
                    raise ValueError('Non-rigid bush motion')
                turns = [radians(t[5])*(-1 if part else 1) for t in transforms]
                offsets = tuple(p+q for p,q in zip(origin[6:],pivot))
                vertices, indices = w.vertices(model, part)
                geometry = [(p,n,uv,color) for _,p,n,color,uv in vertices]
                faces = [(a,c,b) for a,b,c in indices]
                yield base*4+size, part, offsets, turns, geometry, faces, image


def generate(out=OUTPUT):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    sites = sorted(locations())
    peak = capacity(sites)
    source = ['#pragma once','namespace wii_bush {', 'static constexpr Art art[][2]={']
    if sorted(peak) != list(range(7)):
        raise ValueError('Unexpected bush variants')
    angles = None
    for kind, part, offset, turns, vertices, faces, texture in parts():
        if not peak[kind]:
            continue
        if angles is None:
            angles = turns
        if any(abs(a-b) > .000001 for a,b in zip(angles,turns)):
            raise ValueError('Different sway timing')
        key = 'WiiShrub%d%d' % (kind,part)
        data, _ = rigid_blob(vertices,faces,texture,prelit=False)
        save(out/(key+'.bcres'), data)
        if not part:
            source.append('  {')
        source.append('    {"%s","Item/%s",%d,%d,%.6ff,%.6ff,%.6ff},' %
                      (key,key,len(data),len(vertices),*offset))
        if part:
            source.append('  },')
    source.extend(['};','static constexpr Band bands[]={'])
    slots = 0
    for kind in sorted(peak):
        source.append('    {%d,%d,%d},' % (slots,peak[kind],RADIUS[kind%4]))
        slots += peak[kind]
    source.extend(['};','static constexpr unsigned slots=%d;' % slots,
                   'static constexpr Turn turns[]={'])
    source.extend('    {%d,%d},' % (round(cos(a)*32767),round(sin(a)*32767)) for a in angles)
    source.extend(['};','static constexpr Site sites[]={'])
    source.extend('    {'+','.join(map(str,row))+'},' for row in sites)
    source.extend(['};','} // namespace wii_bush',''])
    save(out/'WiiBushData.hpp','\n'.join(source))
    print('Fruit bushes',len(sites),'in',len(set(r[:3] for r in sites)),'zones,',slots,'instance pairs')


if __name__=='__main__':
    generate()
