"""Render map avatars from the local Wii player archive and CHR0 motion bank."""
import argparse
import json
import os
from pathlib import Path
from struct import pack
import subprocess
import sys
import zlib

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from host import CACHE, ROOT, compile_cpp
from maps import wii, mesh, brres, get, s, u
from model import ID, Model, multiply, point, vector
from pose import trs
from render import Scene
import motion

OBJECT = Path(os.environ.get('NSMBW_OBJECT', ROOT.parent / 'private' / 'Object'))
OUT = CACHE / 'player' / 'out'
FORMS = ('small', 'super', 'fire', 'ice', 'penguin', 'propeller')
PREFIX = {'small': 'S', 'penguin': 'P', 'propeller': 'PL'}
DIRECTIONS = [('front', 0.), ('right', 69.), ('back', 180.)]
CLIPS = ('wait_select', 'walk', 'jump', 'P_wait', 'P_run', 'P_jump')


def read(name):
    data = wii.load_wii(OBJECT / f'{name}.arc')['g3d/model.brres']
    mesh.load(data)
    return list(brres(data))


def clips():
    entries = read('P_rcha')
    return {name: motion.Clip(mesh.data[pos:], player=False)
            for group, name, pos in entries if group.startswith('AnmChr') and name in CLIPS}


def cycle(bank, form):
    idle, step, jump = CLIPS[3:] if form == 'penguin' else CLIPS[:3]
    return ([(bank[idle], t) for t in (0., 58. if form == 'penguin' else 111.5)] +
            [(bank[step], bank[step].end * t / 8.) for t in range(8)] +
            [(bank[jump], t) for t in (3., 11.5)])


def rotation(yaw):
    return trs((1, 1, 1, 0, yaw, 0, 0, 0, 0))


def skeleton(model, clip, t, adjust=False, rotor=0, root_height=11.06):
    """Build joint transforms, including segment-scale compensation and NodeMix."""
    transforms = {}
    scales = {}
    positions = {}
    bind_inverse = {}
    by_name = {}
    for name, p in model.group[1]:
        joint = u(mesh.data, p + 16)
        parent = s(mesh.data, p + 92)
        bind = get(p + 32, '9f')
        values = clip.at(name, t) if clip and name in clip.bones else bind
        if adjust:
            # The small and Luigi rigs have different bone lengths.
            shift = bind[6:]
            if name == 'skl_root':
                shift = tuple(v * (bind[7] / root_height) for v in values[6:])
            values = values[:6] + shift
        local = trs(values)
        if parent:
            if u(mesh.data, p + 20) & 32:
                scale = scales[p + parent]
                local = tuple(v / scale[i // 4] if i % 4 != 3 else v
                              for i, v in enumerate(local))
            local = multiply(positions[p + parent], local)
        if name == 'player_plp':
            local = multiply(local, rotation(rotor))
        positions[p] = transforms[joint] = by_name[name] = local
        scales[p] = values[:3]
        bind_inverse[joint] = get(p + 160, '12f')

    # The Propeller jacket has a vertex envelope between pelvis and spine.
    for group, cursor in model.group[0]:
        if group != 'NodeMix':
            continue
        relative = {}
        while mesh.data[cursor] != 1:
            tag = mesh.data[cursor]
            if tag == 5:
                j, node = get(cursor + 1, 'HH')
                index = u(mesh.data, model.group[1][node][1] + 16)
                relative[j] = multiply(transforms[index], bind_inverse[index])
                cursor += 5
            elif tag == 3:
                j, count = get(cursor + 1, 'HB')
                cursor += 4
                terms = [get(cursor + 6 * k, 'Hf') for k in range(count)]
                cursor += 6 * count
                transforms[j] = tuple(sum(relative[idx][i] * weight for idx, weight in terms)
                                      for i in range(12))
            else:
                raise ValueError(f'Unknown NodeMix command {tag}')
    return transforms, by_name


class Part:
    def __init__(self, model, form, tex_index, omit=()):
        self.model = model
        self.shapes = []
        for mat, poly, _, _ in model.calls():
            material, textures = model.material(mat)
            if material in omit:
                continue
            name, wrap_s, wrap_t = textures[0]
            if name in ('player_head.0', 'player_body.0') and form in ('ice', 'fire'):
                name = name[:-1] + ('2' if form == 'ice' else '1')
            uv_scale = get(model.group[8][mat][1] + 0x1b0, '2f')
            vertices, tris = model.shape(poly)
            vert = [(j, pos, norm, color, (uv[0]*uv_scale[0], uv[1]*uv_scale[1]))
                    for j, pos, norm, color, uv, uv1 in vertices]
            head = pack('<i5I', tex_index[name], wrap_s, wrap_t, 0, len(vert), len(tris))
            index = b''.join(pack('<3I', *ix) for ix in tris)
            self.shapes.append((head, vert, index))

    def draw(self, view, matrices, camera):
        joints = {j: multiply(view, m) for j, m in matrices.items()}
        for head, vertices, indices in self.shapes:
            v = b''.join(pack('<8f4B', *point(joints[j], pos), *vector(joints[j], norm),
                              *uv, *color) for j, pos, norm, color, uv in vertices)
            yield head + camera + v + indices


def encode(size, rgba):
    def chunk(tag, data):
        return pack('>I', len(data)) + tag + data + pack('>I', zlib.crc32(tag + data))
    if len(rgba) != 4 * size * size:
        raise ValueError('Unexpected RGBA buffer length')
    rows = b''.join(b'\0' + rgba[y*size*4:(y+1)*size*4] for y in range(size))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', pack('>IIBBBBB', size, size, 8, 6, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


def bounds(rgba):
    points = [[] for _ in range(36)]
    for i, alpha in enumerate(rgba[3::4]):
        if alpha:
            x, y = i % 256 - 3, i // 256 - 3
            col, row = (x+1)//42, (y+1)//42
            if not (0 <= col < 6 and 0 <= row < 6):
                raise ValueError(f'Out of sheet at {x}, {y}')
            points[row*6+col].append((x-42*col, y-42*row))
    boxes = []
    for pts in points:
        if len(pts) < 110:
            raise ValueError('Empty frame in player sheet')
        xs, ys = zip(*pts)
        boxes.append([min(xs), min(ys), max(xs), max(ys)])
    return boxes


def sheet(actor, form, models, textures, bank):
    prefix = PREFIX.get(form, '') + actor[0]
    tex_index = {name: i for i, (_, name) in enumerate(textures)}
    body = Part(models[prefix+'B_model'], form, tex_index)
    head = Part(models[prefix+'H_model'], form, tex_index)
    scale = {'small': 1.03, 'propeller': .85, 'penguin': .92}.get(form, .94)
    if actor == 'Luigi':
        scale *= .965

    layers = []
    for d, (_, yaw) in enumerate(DIRECTIONS):
        view = rotation(yaw)
        for k, (clip, t) in enumerate(cycle(bank, form)):
            frame = 12*d + k
            x = 3 + (frame % 6) * 42 + 20
            y = 3 + (frame // 6) * 42 + 36 - (1 if form == 'small' else 0)
            camera = pack('<4f', scale, x, y, 12.)
            adjust = form == 'small' or actor == 'Luigi'
            rig, nodes = skeleton(body.model, clip, t, adjust,
                                  root_height=8.0 if form == 'penguin' else 11.06)
            helmet, _ = skeleton(head.model, None, 0, rotor=(k*45 + 10))
            layers.extend(body.draw(view, rig, camera))
            layers.extend(head.draw(multiply(view, nodes['face_1']), helmet, camera))

    binary = (pack('<II', len(textures), len(layers))
              + b''.join(textures.values()) + b''.join(layers))
    exe = compile_cpp(HERE / 'walker.cpp', ROOT / 'raster.cpp', HERE / 'effects.hpp')
    data = subprocess.run([str(exe)], input=binary, stdout=subprocess.PIPE, check=True).stdout
    rgba, large = data[:256*256*4], data[256*256*4:]
    boxes = bounds(rgba)
    print(actor, form, 'bounds', [f(c) for f, c in zip((min, min, max, max), zip(*boxes))],
          'outside frame', [i for i, b in enumerate(boxes)
                            if min(b[:2]) < 0 or max(b[2:]) > 39], flush=True)
    for prefix, buf, size in [('', rgba, 256), ('@2x', large, 512)]:
        (OUT / f'{actor}_{form}{prefix}.png').write_bytes(encode(size, buf))
    return boxes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--actor', choices=['Mario', 'Luigi'], default='Mario')
    parser.add_argument('forms', nargs='*', metavar='FORM')
    options = parser.parse_args()
    forms = options.forms or FORMS
    if set(forms) - set(FORMS):
        parser.error('Unknown form. Choose from ' + ', '.join(FORMS))
    OUT.mkdir(exist_ok=True, parents=True)
    actor = options.actor
    bank = clips()
    entries = read(actor)
    scene = Scene(0)
    scene.textures(entries, actor)
    models = {n: Model(p) for g, n, p in entries if g.startswith('3DModels')}
    records = {form: sheet(actor, form, models, scene.tex, bank) for form in forms}
    info = dict(width=256, height=256, frameSize=[40, 40], origin=[3, 3],
                stride=[42, 42], anchor=[20, 36], columns=6,
                directions={name: 12*i for i, (name, _) in enumerate(DIRECTIONS)},
                mirrorLeft='right', clips={'idle':[0, 1], 'walk':list(range(2, 10)), 'jump':[10, 11]},
                outfits=list(forms), bounds=records)
    dst = 'atlas.json' if actor == 'Mario' else 'Luigi_atlas.json'
    (OUT / dst).write_text(json.dumps(info, indent=2)+'\n')


if __name__ == '__main__':
    main()
