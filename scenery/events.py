"""Bake 128-pixel map encounter sheets and project the source patrol markers."""
from pathlib import Path
import csv
import json
import math
import os
from struct import pack
import subprocess
import sys

from host import CACHE, ROOT, compile_cpp
from maps import mesh, brres, routes, load, SOURCE, wii
from model import Model, ID, multiply
from projection import camera, nodes, parts, xyz, OUT
from render import Scene
from player.atlas import OBJECT, Part, encode, rotation, skeleton
import motion

DEST = CACHE / "events"

# One common layout for the game. Each cell has a one-pixel guard on all sides.
FRAME = 30
SIZE = 128
FOOT = (15, 27)
POLE = (5, 27)


def center(i, anchor):
    return (1 + (i % 4) * 32 + anchor[0], 1 + (i // 4) * 32 + anchor[1])


class Sheet:
    def __init__(self, world):
        self.world = world
        self.scene = Scene(0)
        self.layers = []

    def archive(self, name):
        if name.startswith('cob'):
            items = load(name)
        else:
            files = wii.load_wii(OBJECT / f'{name}.arc')
            data = files[f'g3d/{name}.brres']
            mesh.load(data)
            items = list(brres(data))
        self.scene.textures(items, name)
        self.models = {n: Model(p) for g, n, p in items if g.startswith('3D')}
        self.tracks = {n: p for g, n, p in items if g.startswith('AnmChr')}
        self.indices = {nm: i for i, (actor, nm) in enumerate(self.scene.tex) if actor == name}

    def animate(self, model, clip, scale, yaw, offset, tilt, start=0, count=8,
                span=None, clock=None, tex=None, anchor=FOOT, rotate=False):
        part = Part(self.models[model], None, {**self.indices, **{
            key: self.indices[value] for key, value in (tex or {}).items()}})
        if model == 'bubble':
            # The eye pass uses the material's dark TEV constant in the game.
            header, vertices, indices = part.shapes[1]
            part.shapes[1] = header, [(j, p, n, (12, 8, 5, 255), uv)
                                      for j, p, n, _, uv in vertices], indices
        anim = motion.Clip(mesh.data[self.tracks[clip]:], player=False) if clip else None
        for i in range(count):
            t = clock(i) if clock else ((span or (anim.end if anim else 0)) * i / count)
            rig, _ = skeleton(part.model, anim, t)
            x, y = center(start + i, anchor)
            view = rotation(yaw + (i * 360. / count if rotate else 0))
            dx, dy = offset(i) if callable(offset) else offset
            sc = scale(i) if callable(scale) else scale
            cam = pack('<4f', sc, x + dx, y + dy, tilt)
            self.layers.extend(part.draw(view, rig, cam))

    def encounter(self):
        w = self.world
        if w == 1:
            self.archive('kuribo')
            self.animate('kuribo', 'walk', 1.20, 30., (0., 0.), 12., span=60)
        if w == 2:
            self.archive('cobAntlion')
            self.animate('cobAntlion', 'cobAntlionAppear', lambda i: .354+.04*math.sin(i*math.pi/4), 0., (0., -9.), 44.,
                         clock=lambda i: 50., rotate=True)
        if w == 3:
            self.archive('bros')
            self.animate('bros', 'walk', .60, 44., (0., -1.), 11.,
                         tex={'bros_all.0': 'bros_all.3'})
        if w == 4:
            self.archive('pukupuku')
            self.animate('pukupuku', 'fly', 1.10, 60., (0., -10.), 11., span=30)
        if w == 5:
            self.archive('pakkun_walk')
            self.animate('pakkun_walk', 'walk', .63, 78., (0., -1.), 24.)
        if w == 6:
            self.archive('killer')
            self.animate('killer', 'search', 1.04, 58., (-1., -8.), 12.)
        if w == 7:
            self.archive('jugem')
            self.animate('jugem', 'cs_wait', .54, 28., (0., -6.), 9.)
            self.animate('cloud', 'cloud_wait', .69, 28., (0., -7.), 9.)
        if w == 8:
            self.archive('bubble')
            self.animate('bubble', None, 1.19, 14.,
                         lambda i: (0., -11. + .7*math.cos(i*math.pi/4)), 10.)

    def flag(self):
        self.archive('cobSurrender')
        self.animate('cobSurrender', 'cobSurrenderFlap', .28, 6., (0., 0.), 24.,
                     start=8, count=4, anchor=POLE)

    def render(self):
        self.encounter()
        self.flag()
        textures = self.scene.tex
        data = (pack('<II', len(textures), len(self.layers))
                + b''.join(textures.values()) + b''.join(self.layers))
        exe = compile_cpp(ROOT / 'player' / 'walker.cpp', ROOT / 'raster.cpp', ROOT / 'player' / 'effects.hpp')
        raw = subprocess.run([str(exe), str(SIZE), str(self.world)], input=data, stdout=subprocess.PIPE,
                             check=True).stdout
        for suffix, size, pixels in [('', SIZE, raw[:SIZE*SIZE*4]),
                                     ('@2x', SIZE*2, raw[SIZE*SIZE*4:])]:
            (DEST/f'W{self.world}{suffix}.png').write_bytes(encode(size, pixels))



# The point groups come from the disc's RouteInfo CSVs. Switch conditions and
# patrol speeds below are integration suggestions for the native campaign.
GROUPS = {
    1: [('kuribo2', [4], 'loop')],
    2: [('trap1', [5, 6], 'trap')],
    3: [('Hbros1', [2], 'loop')],
    4: [('Puku1', [1], 'bounce')],
    5: [('Pak1', [1], 'bounce'), ('Pak2', [21, 5], 'loop'), ('Pak3', [21, 5], 'bounce')],
    6: [],
    7: [('Jug1', [21], 'loop')],
    8: [],
    9: [],
}
KIND = ('', 'Goomba', 'Quicksand', 'Ice Bro', 'Cheep Cheep',
        'Stalking Piranha Plant', 'Bullet Bill', 'Lakitu', 'Lava Bubble', 'None')
AMBIENT = ('', 'cloud', 'sand', 'snow', 'ripple', 'firefly', 'cloud', 'cloud',
           'ember', 'sparkle')


def landmarks(world):
    """Project flags on the model roof, independent of the level entrance dot."""
    flags = {}
    for name, model in parts(world):
        cam = camera(world, name)
        matrices = nodes(model)
        for key, target, rooftop in (
                ('cobToride', 22, (0, 125, -17.5)),
                ('cobCastle', 24, (0, 233.25, 6)),
                ('cobKoopaCastle', 24, (0, 380.25, -37.5))):
            if key in matrices:
                spot = [v + d for v, d in zip(xyz(matrices[key]), rooftop)]
                flags[str(target)] = cam.pixel(spot)
    return flags


def describe(world):
    source = json.loads((OUT / f'W{world}.json').read_text())
    points = source['points']
    anchors = source['landmarks']
    marked = {}
    for file, data in routes().items():
        if not file.startswith(f'W{world}/point'):
            continue
        for row in csv.reader(data.decode('shift_jis').splitlines()):
            for tag in row[2].split(','):
                marked.setdefault(tag, []).append(row[1])

    patrols = []
    for tag, gates, motion_mode in GROUPS[world]:
        ids = sorted(marked[tag])
        route = ids
        if world == 3:
            # Include all authored bend points around the frozen pool.
            route = ('Fa00 K201 K202 Fa01 K203 K204 K205 Fa02 K206 K207 K208 '
                     'Fa03 K209 K210 Fa04 K306 K305 K304 Fa05 K303 K302 K301').split()
        patrols.append(dict(group=tag, clearAny=gates, motion=motion_mode, nodes=ids,
                            triggers=[points[k] for k in ids], path=[points[k] for k in route]))
    if world == 6:
        # Fk00 is the early cannon. The three pivoting cannons fire across
        # the climbing path near the castle at Fk01, Fk02 and Fk03.
        for i in range(4):
            node = f'Fk{i:02d}'
            emitter = f'cobRotary{i:02d}' if i else 'cobKiller00'
            start = anchors[emitter]
            x, y = points[node]
            end = [x + 26, round(y + 26 * (y - start[1]) / (x - start[0]))]
            patrols.append(dict(group=node, clearAny=[6 if i else 3], motion='shot',
                                nodes=[node], triggers=[[x, y]], path=[start, [x, y], end]))
    if world == 8:
        # The bubble markers sit in lava below the paths. Intersect each
        # vertical launch line with the correct path span, in map pixels.
        for i in range(3):
            node = f'cobBubble{i:02d}'
            x, y = anchors[node]
            a, b = ('K013', 'K014') if i == 2 else ('K021', 'K022')
            (ax, ay), (bx, by) = points[a], points[b]
            cross = round(ay + (by - ay) * (x - ax) / (bx - ax))
            patrols.append(dict(group=node, clearAny=[1 if i == 2 else 2], motion='leap',
                                nodes=[node], triggers=[[x, cross]],
                                path=[[x, y], [x, cross - 21], [x, y]]))
    return dict(kind=KIND[world], ambient=AMBIENT[world], flags=landmarks(world),
                patrols=patrols, encounterLevels=[33, 34, 35] if patrols else [])


def main():
    DEST.mkdir(exist_ok=True, parents=True)
    index = dict(width=SIZE, height=SIZE, origin=[1, 1], stride=[32, 32], columns=4,
                 frameSize=[FRAME, FRAME], clips={
                     'enemy': dict(first=0, count=8, anchor=FOOT),
                     'flag': dict(first=8, count=4, anchor=POLE),
                     'ambient': dict(first=12, count=4, anchor=[15, 15]),
                 }, worlds={})
    for world in range(1, 10):
        print('Map events', world, KIND[world], flush=True)
        Sheet(world).render()
        index['worlds'][str(world)] = describe(world)
    (DEST / 'events.json').write_text(json.dumps(index, indent=2) + '\n')


if __name__ == '__main__':
    main()
