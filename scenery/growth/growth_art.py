"""Animate the mountain pipe segments and the cloud world's climbing vines."""
import json
import math
import os
from pathlib import Path
from struct import pack as binary
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE.parent / 'routes')]
from verify import read_png
from sample import BASES, RouteScene
from patches import crop, delta, pack, rgba_png
from route_art import rows, segment
from host import CACHE, ROOT, compile_cpp
from maps import load, mesh
from model import ID
from events import Sheet
from player.atlas import Part, rotation, skeleton
from projection import CAMERAS, nodes, parts, xyz
from render import PIPE_ENDS, png, render_plate
import motion

OUT = CACHE / 'growth'
ROUTES = CACHE / 'routes'

# Socket, stage, delay, direction (right, down, left) and projected footprint.
# Branches at 6-3 and 6-5 each extend in two places along the newly opened road.
PIPES = (
    ('DokanRoute00', 1, 11, 0, (210, 890, 268, 915)),
    ('DokanRoute01', 3, 8, 1, (266, 846, 288, 890)),
    ('DokanRoute02', 3, 43, 2, (166, 766, 267, 790)),
    ('DokanRoute03', 5, 14, 1, (140, 572, 162, 618)),
    ('DokanRoute05', 5, 39, 1, (117, 566, 140, 600)),
)


class ClosedPipes(RouteScene):
    """Keep fixed mountain plumbing in place. Only omit the five movable joints."""
    def __init__(self):
        super().__init__(6, {name: -1 if name == 'RCloud' else 0 for name in BASES[6]})
        self.variant = 'growth'

    def add_model(self, model, arc, camera, outer=ID):
        if arc != 'cobDokanRoute':
            super().add_model(model, arc, camera, outer)


def points(world):
    entries = load(f'CS_W{world}')
    return nodes(next(p for _, p in parts(world, entries)))


def pipe_art():
    scenery = ClosedPipes()
    high = OUT / 'Base6@2x.png'
    empty = render_plate(scenery.run(), CAMERAS[6], OUT / 'Base6')
    # Retain the route base outside the actual removals. This keeps 1x and 2x
    # lighting and motion masks aligned across every completed pipe transition.
    planes = [(3, bytearray(read_png(ROUTES / high.name, 1024, 2048)), read_png(high, 1024, 2048))]
    for suffix, stride in [('Motion@2x.rgba', 4), ('Far@2x.r8', 1)]:
        name = 'Base6' + suffix
        planes.append((stride, bytearray((ROUTES / name).read_bytes()), (OUT / name).read_bytes()))
    base = bytearray(read_png(ROUTES/'Base6.png', 512, 1024))
    # A distant soft shadow may widen a pipe by a single sample. Fit the
    # atlas by leaving the faint fringe in place, retaining the exact RGB
    # and one-pixel gutter of every moving texel in the selected window.
    for threshold in (5, 8, 12):
        changed = delta(empty, base, 512, 1024, threshold)
        trial = {name: segment(changed, box) for name, *_, box in PIPES}
        if pack(128, 64, trial, set(trial))[-1] == 1:
            break
    else:
        raise ValueError('Mountain pipe silhouettes exceed the texture budget')
    landmarks = points(6)
    clips = load('cobDokanRoute')
    pos = next(p for g, n, p in clips if g.startswith('AnmChr') and n == 'cobDokanRoute')
    anim = motion.Clip(mesh.data[pos:], player=False)
    patches, timing = {}, {}
    for name, stage, start, direction, box in PIPES:
        tile = segment(changed, box)
        patches[name] = tile
        # Preserve other animations and atmospheric layers byte-for-byte.
        for y in range(tile.h):
            for x in range(tile.w):
                p = 3 * ((y + tile.y) * 512 + x + tile.x)
                if tile.rgba[4 * (y*tile.w+x) + 3]:
                    base[p:p+3] = empty[p:p+3]
                    top = 2 * (tile.y + y) * 1024 + 2 * (tile.x + x)
                    for stride, full, closed in planes:
                        for row in (top, top+1024):
                            span = slice(row*stride, (row+2)*stride)
                            full[span] = closed[span]
        a, b = landmarks[name], landmarks[PIPE_ENDS[name]]
        length = math.hypot(b[3]-a[3], b[11]-a[11])
        size = tile.h if direction == 1 else tile.w
        keys = []
        for t in range(anim.end+1):
            extension = anim.at('joint2', t)[6]
            keys.append(min(size, round(size * extension/length)))
            if extension >= length:
                break
        if not keys or keys[-1] != size:
            raise ValueError(f'Incomplete opening curve for {name}')
        timing[name] = keys
    png(OUT/'Base6.png', 512, 1024, base)
    png(high, 1024, 2048, planes[0][1])
    (OUT / 'Base6Motion@2x.rgba').write_bytes(planes[1][1])
    (OUT / 'Base6Far@2x.r8').write_bytes(planes[2][1])
    layout, pixels, _, scale = pack(128, 64, patches, set(patches))
    if scale != 1:
        raise ValueError('Mountain pipe sheet exceeds its texture budget')
    (OUT/'Pipes.png').write_bytes(rgba_png(128, 64, pixels))
    pipes, lengths = [], []
    for name, stage, start, direction, box in PIPES:
        tile = patches[name]
        u, v, w, h = layout[name]
        pipes.append((tile.x, tile.y, u, v, w, h, stage, start, direction, len(lengths), len(timing[name])))
        lengths.extend(timing[name])
    return pipes, lengths


class GrowingClip:
    """Retain segment-scale compensation while newly appearing leaves have zero scale."""
    def __init__(self, clip):
        self.clip, self.bones = clip, clip.bones

    def at(self, joint, tick):
        v = self.clip.at(joint, tick)
        return tuple(s if abs(s)>1.e-6 else 1.e-6 for s in v[:3])+tuple(v[3:])


def stem_art():
    # The high castle entrance descends along the third climbing vine via F103.
    marks = points(7)
    camera = CAMERAS[7]
    anchors = []
    for low, high, stage, gate in (('K202', 'K203', 22, 2), ('K213', 'K212', 6, 1),
                                   ('F7C0', 'K254', 6, 2)):
        sx, sy, sz = xyz(marks[low])
        ex, ey, ez = xyz(marks[high])
        if (sx, sz) != (ex, ez) or round(ey-sy) != 210:
            raise ValueError('Unexpected World 7 vine attachment')
        anchors.append((*camera.pixel((sx, sy, sz)), stage, gate))
    animator = Sheet(0)
    animator.archive('cobTsuta')
    model = animator.models['cobTsuta']
    part = Part(model, None, animator.indices)
    exe = compile_cpp(ROOT/'player'/'walker.cpp', ROOT/'raster.cpp', ROOT/'player'/'effects.hpp')
    pixels = {}
    keys = []
    for name, ticks in [('cobTsuta_up', (2, 6, 10, 14, *range(18, 211, 6))),
                        ('cobTsuta_wait', tuple(range(0, 32, 4)))]:
        raw = motion.Clip(mesh.data[animator.tracks[name]:], player=False)
        clip = GrowingClip(raw)
        for t in ticks:
            rig, joints = skeleton(model, clip, t)
            # The archive allows a 448-unit stalk. The authored ledges are
            # 210 units apart. Anchor the idle loop to the last growing pose.
            wait = name.endswith('wait')
            shift = 210 - joints['body01'][7] if wait else 0
            offset = shift * camera.scale * math.cos(math.radians(camera.degrees))
            view = binary('<4f', camera.scale, 128, 128-offset, camera.degrees)
            layers = list(part.draw(rotation(0), rig, view))
            textures = animator.scene.tex
            packet = (binary('<II', len(textures), len(layers))+
                      b''.join(textures.values())+b''.join(layers))
            frame = subprocess.check_output([str(exe), '256'], input=packet)
            patch = crop(frame[:256*130*4], 256, 130, 5)
            if not patch:
                raise ValueError(f'No visible vine at {name} {t}')
            pixels[len(keys)] = patch
            keys.append((t, wait))
    layout, image, _, scale = pack(128, 128, pixels, set(pixels))
    if scale != 1:
        raise ValueError('World 7 sheet exceeds its texture budget')
    (OUT/'Stems.png').write_bytes(rgba_png(128, 128, image))
    sequence = [(tick, pixels[i].x-128, pixels[i].y-128, *layout[i])
                for i, (tick, _) in enumerate(keys)]
    count = sum(not wait for _, wait in keys)
    return anchors, sequence, count


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    source = json.loads((ROUTES/'routes.json').read_text())
    if source['mapProps'] != (os.environ.get('TWIN_MAP_PROPS') == '1'):
        raise ValueError('Rebuild routes and growth with the same map props setting')
    pipes, curve = pipe_art()
    anchors, poses, count = stem_art()
    text = (rows('pipes', 'Pipe', pipes)
            + ['static constexpr unsigned char lengths[] = {' + ','.join(map(str, curve)) + '};']
            + rows('anchors', 'Anchor', anchors)
            + rows('stems', 'Stem', poses)
            + [f'static constexpr int growing={count};', ''])
    (OUT/'GrowthData.inc').write_text('\n'.join(text))
    (OUT/'growth.json').write_text(json.dumps(dict(
        pipes=pipes, lengths=curve, anchors=anchors, stems=poses, growing=count), indent=2)+'\n')
    print(f'{len(pipes)} pipe segments, {len(curve)} joint samples, {count} growth and {len(poses)-count} idle poses')


if __name__ == '__main__':
    main()
