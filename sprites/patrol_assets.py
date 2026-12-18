"""Build the four independent World 1 patrol actors from the supplied Wii archive."""
from hashlib import sha256
from pathlib import Path
from struct import pack, pack_into, unpack_from

if __package__:
    from .flying_assets import Skeleton, pack_pose, pose, rgba8
    from .rider_assets import OBJECT, OUTPUT, clips, load_wii, model_blob, save, w
else:
    from flying_assets import Skeleton, pack_pose, pose, rgba8
    from rider_assets import OBJECT, OUTPUT, clips, load_wii, model_blob, save, w

SOURCE = '448dd1e3997e3bc9bec7349c2fd21916de67c6b9a55a4a0cacf5263586f17197'
NAMES = tuple('WiiMarch' + c for c in 'ABCD')
CLIPS = ('walk', 'walk_mini', 'damage', 'split')


def pattern(data, name):
    # Fixed archive hash above. The single eye-material track has one
    # variable sampler and indexes the PAT0 texture-name table.
    if name == 'split':
        return [0] * 30
    start = next(p for g, n, p in w.brres(data) if g.startswith('AnmTexPat') and name == n)
    duration, materials, count = unpack_from('>HHH', data, start+48)
    assert materials == 1 and count == 5
    table = start + w.u(data, start+20)
    names = [w.string(data, table+w.u(data, table+i*4)) for i in range(count)]
    assert names == ['kuriboBig_eye.' + str(i) for i in range(count)]
    track = start + 100
    channel = track + w.u(data, track+8)
    result = [0] * duration
    for i in range(w.H(data, channel)):
        onset, eye = unpack_from('>fH', data, channel+8+i*8)
        assert 0 <= onset < duration and eye < 5
        result[int(onset):] = [eye] * (duration-int(onset))
    return result


def atlas():
    body = rgba8('kuriboBig_body')
    eyes = [w.cmpr('kuriboBig_eye.'+str(i)) for i in range(5)]
    rows = []
    for y in range(256):
        row = body[y-128 if y >= 128 else 127-y]
        row = row[::-1][:16] + row + row[::-1][-16:]
        for x in range(3):
            row = row + eyes[(x+3*(y//128)) % 5][y % 128]
        rows.append(row)
    assert len(rows[0]) == 256
    return rows


def mesh(model):
    points, triangles = [], []
    for part in [0, 1]:
        raw, faces = w.vertices(model, part)
        start = len(points)
        for joint, p, n, color, (s, t) in raw:
            if part:
                # The body uses GX_MIRROR on both axes. The atlas stores
                # mirrored rows on either side of t=0 to preserve the lip.
                x = 16+32*(1-abs(s % 2 - 1))
                y = 128+128*(t if t >= -1 else -2-t)
            else:
                x = 64+max(.5, min(63.5, 64*s))
                y = max(.5, min(127.5,128*t))
            assert 0 <= x <= 128 and 0 <= y <= 256
            points.append((joint,p,n,(x/256,y/256),color))
        triangles.extend((start+a,start+c,start+b) for a,b,c in faces)
    return points, triangles


def generate(output=OUTPUT):
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    raw = (OBJECT/'kuriboBig.arc').read_bytes()
    if sha256(raw).hexdigest() != SOURCE:
        raise ValueError('Expected USA revision 2 Object/kuriboBig.arc')
    data = load_wii(raw)['g3d/kuriboBig.brres']
    w.load(data)
    model = next(p for g,_,p in w.brres(data) if g.startswith('3DModels'))
    rig = Skeleton(model)
    anim = clips(data)
    points, triangles = mesh(model)
    eye_count = len(w.vertices(model,0)[0])
    assert max(p[0] for p in points) == 5
    sample = rig.sample(anim['walk'],0)
    model_bytes, vertex = model_blob(pose(points,sample), triangles, atlas())
    full = bytearray(model_bytes)
    rest = len(full)
    for j,p,n,(u,v),_ in points:
        full.extend(pack('<3h3hHhh', *(round(a*128) for a in p),
                         *(round(a*16384) for a in n), j,round(u*16384),round(v*16384)))
    full.extend(bytes(-len(full)%32))
    headers = []
    for name in CLIPS:
        clip = anim[name]
        eyes = pattern(data,name)
        assert clip.end == len(eyes)
        eyelid = len(full)
        full.extend(bytes(eyes))
        full.extend(bytes(-len(full)%32))
        motion = len(full)
        for frame in range(clip.end):
            sample = rig.sample(clip,frame)
            for j in range(6):
                full.extend(pack_pose(sample[j]))
        headers.append((motion,eyelid,clip.end))
    full.extend(bytes(-len(full)%128))
    pack_into('<I', full, 12, len(full))
    pack_into('<I', full, 0x4b7c, len(full)-0x4b78)
    lines = ['#pragma once','namespace patrol_goomba {',
             'struct Mesh {const char* key;const char* path;unsigned bytes;};',
             'static constexpr Mesh models[]={']
    for i,key in enumerate(NAMES):
        # Only one copy of the immutable rig and animation stream. The four
        # model resources each have their own GPU-visible vertex buffer.
        payload = bytes(full) if not i else model_bytes
        lines.append(f'    {"{"}"{key}","Item/{key}",{len(payload)}{"}"},')
        save(output/(key+'.bcres'),payload)
    lines.extend(['};','struct Clip {unsigned matrix,eyes,frames;};',
        'static constexpr Clip motion[]={'])
    lines.extend('    {%d,%d,%d},'%clip for clip in headers)
    lines.extend(['};',f'constexpr unsigned vertexStart={vertex}, vertexCount={len(points)}, eyeCount={eye_count}, rest={rest};','}',''])
    save(output/'PatrolGoombaData.hpp','\n'.join(lines))
    print('W1 patrol', len(points),'vertices,',len(triangles),'faces,',len(full)+3*len(model_bytes),'bytes')
    return NAMES


if __name__ == '__main__':
    generate()
