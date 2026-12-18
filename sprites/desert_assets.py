"""Build palm trees and Pokeys from the supplied Wii object archives.

Objects are separate at runtime. The compiler imports rider_assets only for
its generic CGFX packer and joint transforms. Neither feature requires Yoshi.
"""
from hashlib import sha256
from pathlib import Path
from math import floor
import argparse

if __package__:
    from .rider_config import OBJECT
    from .rider_assets import Rig, transform, compact, model_blob, save
else:
    from rider_config import OBJECT
    from rider_assets import Rig, transform, compact, model_blob, save

from wii import load_wii
import wii_mesh as w
import motion

PALM = "047d8e55004efa5b203864b9c8a0fe08a1c572fdc15b82397302ad00bd65368c"
POKEY = "6e22dfb0501a9c40b7d01f69d05e5fdeea85a2a809c1a30955c57c91dc6f6297"


def load(name, digest):
    archive = (OBJECT / (name + ".arc")).read_bytes()
    if sha256(archive).hexdigest() != digest:
        raise ValueError("Unexpected Wii Object/" + name + ".arc")
    model, = load_wii(archive).values()
    w.load(model)
    return model, {n: p for g, n, p in w.brres(model) if g.startswith('3DModels')}


def rgb565(name):
    """GX RGB565, in 4 x 4 pixel tiles."""
    p = w.idx[name]
    width, height, kind = w.get(p + 28, 'HHI')
    if kind != 4 or (width | height) & 3:
        raise ValueError("Expected a block-aligned RGB565 texture")
    src = p + w.u(w.data, p + 16)
    pixels = [[None] * width for _ in range(height)]
    for y in range(0, height, 4):
        for x in range(0, width, 4):
            for i in range(16):
                v = w.H(w.data, src)
                src += 2
                pixels[y + i // 4][x + (i & 3)] = (
                    round((v >> 11) * 255 / 31),
                    round(((v >> 5) & 63) * 255 / 63),
                    round((v & 31) * 255 / 31),
                )
    return pixels


def mirror(x):
    return 1 - abs((x % 2) - 1)


def part(out, name, mesh, texture, bones=None, matrix=None, repeat=None):
    """Convert only complete triangles, preserving the Wii material seams."""
    verts, tris = mesh
    vertices, indices, faces = [], {}, []
    if repeat == "v":
        texture = texture * 2
    elif repeat == "u":
        texture = [row * 2 for row in texture]
    for tri in tris:
        if bones is not None:
            mask = [verts[i][0] in bones for i in tri]
            if not any(mask):
                continue
            if not all(mask):
                raise ValueError("A split would cut a triangle")
        # Re-centre a repeated coordinate per triangle, never interpolate
        # back through the middle of a texture across a wrapped edge.
        wrap = floor(min(verts[i][-1][1] for i in tri)) if repeat == "v" else 0
        face = []
        for i in tri:
            bone, pos, normal, color, uv = verts[i]
            key = i, wrap
            if key not in indices:
                if matrix is not None:
                    pos = transform(matrix[bone], pos)
                    normal = transform(matrix[bone], normal, False)
                if repeat == "v":
                    uv = mirror(uv[0]), (uv[1] - wrap) * 0.5
                elif repeat == "u":
                    uv = (uv[0] - 3) * 0.5, uv[1]
                else:
                    uv = tuple(mirror(x) for x in uv)
                if any(not -0.001 <= x <= 1.001 for x in uv):
                    raise ValueError(("Unexpected texture range", name, uv))
                uv = tuple(min(.999, max(.001, x)) for x in uv)
                # The Wii uses two fill lights and an environment pass.
                # Gold's item material already supplies its own key light.
                # Retain the baked shade without double-darkening it.
                lift = .58 if name.startswith("WiiSanbo") else .43
                color = tuple(round(x + lift * (255 - x)) for x in color)
                indices[key] = len(vertices)
                vertices.append((pos, normal, uv, color))
            face.append(indices[key])
        faces.append((face[0], face[2], face[1]))
    if not vertices or not faces:
        raise ValueError("Empty model " + name)
    payload, _ = model_blob(vertices, faces, texture)
    save(out / (name + ".bcres"), payload)
    print(f"{name}: {len(vertices)} vertices, {len(faces)} triangles, {len(payload)} bytes")
    return '    {"%s","Item/%s",%d,%d},' % (name, name, len(payload), len(vertices))


def rig(p):
    result = Rig.__new__(Rig)
    result.joints = []
    for n, a in w.groups(p, 1).items():
        i = w.u(w.data, a + 16)
        offset = w.s(w.data, a + 92)
        parent = w.u(w.data, a + offset + 16) if offset else None
        result.joints.append((n, i, parent, w.u(w.data, a + 20),
                              w.get(a + 32, '9f'), w.get(a + 112, '12f')))
    worlds = result.at(None, 0)
    for n, i, _, _, _, bind in result.joints:
        if max(abs(a - b) for a, b in zip([v for row in worlds[i] for v in row], bind)) >= .001:
            raise ValueError("Inconsistent bind transform for " + n)
    return result


def start(namespace):
    return ['#pragma once', 'namespace ' + namespace + ' {',
            'struct Mesh {const char *name,*path;unsigned bytes,vertices;};',
            'static constexpr Mesh meshes[]={']


def build_palms(out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    blob, models = load("obj_yashi", PALM)
    model = models['obj_yashi']
    tree = rig(model)
    rest = tree.at(None, 0)
    leaves = w.vertices(model, 0)
    stem = w.vertices(model, 1)
    texture = rgb565('M_yashi')
    rows = start('wii_palms')
    rows.extend([
        part(out, 'WiiYashiA', leaves, texture, {3}, repeat="v"),
        part(out, 'WiiYashiB', leaves, texture, {4}, repeat="v"),
        part(out, 'WiiYashiC', leaves, texture, {1, 2}, rest, "v"),
        part(out, 'WiiYashiD', stem, rgb565('M_yashi_kuki'), {0, 1}, rest, "u"),
        '};',
        'static constexpr short crown[][2][12]={'
    ])
    clips = {n: p for g, n, p in w.brres(blob) if g.startswith('AnmChr')}
    for name, frames in (('wait', 60), ('normal', 47), ('hipD', 47)):
        track = motion.Clip(blob[clips['obj_yashi_' + name]:], player=False)
        if track.end != frames:
            raise ValueError('Unexpected palm clip length')
        for tick in range(frames):
            mats = tree.at(track, tick)
            pair = ['{' + ','.join(map(str, compact(mats[j]))) + '}' for j in (3, 4)]
            rows.append('    {' + ','.join(pair) + '},')
    rows += ['};', '} // namespace wii_palms', '']
    save(out / 'WiiPalmData.hpp', '\n'.join(rows))


def build_pokeys(out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    _, models = load("sanbo", POKEY)
    # Two material animations reuse texture names in the BRRES root.
    w.idx.update({n: p for g, n, p in w.brres(w.data) if g.startswith("Textures")})
    rows = start('wii_pokey')
    for name, dest in (('sanbo_head', 'WiiSanboH'), ('sanbo_body', 'WiiSanboB'),
                       ('sanbo_head_orange', 'WiiSanboOH'), ('sanbo_orange', 'WiiSanboOB')):
        rows.append(part(out, dest, w.vertices(models[name], 0), w.rgb5a3(name)))
    rows += ['};', '} // namespace wii_pokey', '']
    save(out / 'WiiPokeyData.hpp', '\n'.join(rows))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out', type=Path)
    parser.add_argument('--only', choices=('palms', 'pokey'))
    args = parser.parse_args()
    if args.only != 'pokey':
        build_palms(args.out)
    if args.only != 'palms':
        build_pokeys(args.out)
