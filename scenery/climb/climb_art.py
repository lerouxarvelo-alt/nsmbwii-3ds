"""Sample local Wii climbing motions and reuse transparent space in the map character atlas."""
import csv
import json
import os
from pathlib import Path
from struct import pack
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE.parent / 'player'), str(HERE.parent / 'routes')]
from hero import ACTORS, FORMS, illuminate, layout, load, read_png
from atlas import PREFIX, Part, read, rotation, skeleton
from host import CACHE, ROOT, compile_cpp
from maps import mesh, routes
from model import Model, multiply

from render import Scene
from patches import Patch, Rect, crop, resize, rgba_png
import motion

DEST = CACHE/'climb'
CLIPS = ('net_walk1', 'tree_climb', 'P_net_walk1', 'P_tree_climb')


def frames(actor, name='net_walk1', phase=.25):
    entries = read('P_rcha')
    clips = {n: motion.Clip(mesh.data[p:],player=False) for g,n,p in entries
             if g.startswith('AnmChr') and n in CLIPS}
    entries = read(actor)
    models = {n: Model(p) for g,n,p in entries if g.startswith('3DModels')}
    scene = Scene(0)
    scene.textures(entries, actor)
    tex = {n: i for i, (_, n) in enumerate(scene.tex)}
    layers = []
    for k, form in enumerate(FORMS):
        prefix = PREFIX.get(form, '') + actor[0]
        body = Part(models[prefix+'B_model'], form, tex)
        head = Part(models[prefix+'H_model'], form, tex)
        clip = clips[('P_' if form == 'penguin' else '') + name]
        rig, nodes = skeleton(body.model, clip, phase*clip.end, actor=='Luigi' or form=='small',
                              root_height=8 if form=='penguin' else 11.06)
        helmet, _ = skeleton(head.model, None, 0, rotor=32)
        scale = {'small':1.03, 'propeller':.85, 'penguin':.92}.get(form,.94)
        if actor == 'Luigi':
            scale *= .965
        x, y = k%3*80+40, k//3*90+60
        camera = pack('<4f', scale, x, y, 12.)
        view = rotation(180)
        layers.extend(body.draw(view, rig, camera))
        layers.extend(head.draw(multiply(view, nodes['face_1']), helmet, camera))
    stream = pack('<II', len(scene.tex), len(layers))+b''.join(scene.tex.values())+b''.join(layers)
    exe = compile_cpp(ROOT/'player'/'walker.cpp', ROOT/'raster.cpp', ROOT/'player'/'effects.hpp')
    raw = subprocess.check_output([str(exe)],input=stream)[:256*256*4]
    out = []
    for k in range(len(FORMS)):
        x, y = k%3*80+40, k//3*90+60
        rows = (4*(r*256+x-24) for r in range(y-44,y+4))
        out.append(b''.join(raw[p:p+48*4] for p in rows))
    return out


def common(actors):
    packs = []
    for pair in zip(*actors):
        a, b = (crop(actor, 48, 48) for actor in pair)
        x, y = min(a.x,b.x), min(a.y,b.y)
        w, h = max(a.x+a.w,b.x+b.w)-x, max(a.y+a.h,b.y+b.h)-y
        pixels = []
        for actor in pair:
            starts = (4*((y+j)*48+x) for j in range(h))
            pixels.append(b''.join(actor[s:s+4*w] for s in starts))
        packs.append((x-24, y-44, w, h, pixels))
    return packs


def subtract(free, rect):
    parts = set(part for area in free for part in area.split(rect))
    return sorted(part for part in parts if not any(
        other != part and other.contains(part) for other in parts))


def holes():
    # Preserve every existing UV and a 1 px gutter, including the flags and
    # ship at the foot of this atlas. Both characters use identical crops.
    areas = subtract([Rect(0, 0, 255, 447)], Rect(128, 415, 255, 447))
    boxes = load()
    for (_, _, _, _, w, h), (u, v) in zip(boxes, layout(boxes)):
        areas = subtract(areas, Rect(u-1, v-1, u+w, v+h))
    return areas


def fit(packs):
    # First fit at native scale. The ladder spread has wider arms than the
    # vine grip, so downsample it if needed and restore its size at draw time.
    base = holes()
    for pct in range(100, 84, -1):
        sizes = [(round(w*pct/100), round(h*pct/100)) if i < len(FORMS) else (w,h)
                 for i, (_, _, w, h, _) in enumerate(packs)]
        for key in (lambda a:a[0]*a[1], max, sum, lambda a:a[0], lambda a:a[1]):
            for longest in (False, True):
                free = base
                result = {}
                for k in sorted(range(len(sizes)), key=lambda i:key(sizes[i]), reverse=True):
                    w, h = sizes[k]
                    fits = []
                    for a in free:
                        x, y = a.right-a.left-w-1, a.bottom-a.top-h-1
                        if min(x,y) >= 0:
                            score = sorted((x,y), reverse=longest)
                            fits.append((score, a.top, a.left))
                    if not fits:
                        break
                    _, y, x = min(fits)
                    result[k] = (x+1, y+1, w, h)
                    free = subtract(free, Rect(x, y, x+w+1, y+h+1))
                else:
                    return [result[i] for i in range(len(sizes))]
    raise ValueError('Climbing poses exceed the available character atlas')


def segments():
    points = {}
    for name, data in sorted(routes().items()):
        if '/route' not in name or not name.endswith('.csv'):
            continue
        world = int(name[1])
        if world not in points:
            path = CACHE/'out'/f'W{world}.json'
            points[world] = json.loads(path.read_text())['points']
        p = points[world]
        for row in csv.reader(data.decode('cp932').splitlines()):
            if len(row)<2 or len(row[0])!=9:
                continue
            vine = 'ツタ' in row[1]
            if not vine and 'はしご' not in row[1]:
                continue
            ids = [row[0][i:i+4] for i in (1,5)]
            if name.endswith('b.csv'):
                ids = ['b_'+k if 'b_'+k in p else k for k in ids]
            (x, y), (x2, y2) = (p[k] for k in ids)
            if x!=x2 or y==y2:
                raise ValueError(f'Unexpected climb geometry on {name}, {ids}')
            yield (x, min(y,y2), max(y,y2), world, int(vine)), row[0]


def overlay(actor, index, packs, slots):
    pixels = bytearray(256*448*4)
    for (x, y, w, h, pair), (u, v, sw, sh) in zip(packs, slots):
        part = resize(Patch(x,y,w,h,pair[index]), sw, sh)
        for r in range(sh):
            dst = 4*((r+v)*256+u)
            pixels[dst:dst+4*sw] = part[4*sw*r:4*sw*(r+1)]
    original = read_png(CACHE/'hero'/f'{actor}.png', 256, 416, 4)
    if os.environ.get('TWIN_MAP_PROPS')=='1':
        original += read_png(CACHE/'events'/'Props.png', 256, 96, 4)
    if any(a and b for a,b in zip(pixels[3::4],original[3::4])):
        raise ValueError(f'Climbing and existing map art overlap for {actor}')
    return rgba_png(256, 448, illuminate(pixels))


def main():
    DEST.mkdir(exist_ok=True, parents=True)
    packs = []
    for clip, phase in (('net_walk1', .25), ('tree_climb', .5)):
        packs.extend(common([frames(actor, clip, phase) for actor in ACTORS]))
    slots = fit(packs)
    for index, actor in enumerate(ACTORS):
        (DEST/f'{actor}.png').write_bytes(overlay(actor,index,packs,slots))
    lines = ['// Generated by climb_art.py', 'static constexpr Grip grips[] = {']
    for (x,y,w,h,_), (u,v,sw,sh) in zip(packs,slots):
        lines.append(f'    {{{u},{v},{x},{y},{sw},{sh},{w},{h}}},')
    lines.extend(['};', 'static constexpr Rung rungs[] = {'])
    roads = list(segments())
    for coords, name in roads:
        lines.append('    {' + ','.join(map(str,coords)) + '}, // ' + name)
    lines.append('};')
    (DEST/'ClimbData.inc').write_text('\n'.join(lines)+'\n')
    print(f'{len(packs)} grips per avatar, {len(roads)} climbing segments')


if __name__ == '__main__':
    main()
