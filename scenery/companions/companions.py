"""Bake four playable credits companions from local Wii rigs and CHR0 keyframes."""
import json
from pathlib import Path
from struct import pack
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE.parent/'player'), str(HERE.parent/'routes'),
                str(HERE.parent.parent/'modules'/'engine')]
from atlas_rgba4 import Atlas
from atlas import Part, read, rotation, skeleton
from hero import illuminate
from host import CACHE, ROOT, compile_cpp
from maps import mesh
from model import Model, multiply
from patches import crop, resize, rgba_png
from render import Scene
import motion

OUT = CACHE/'companions'
WIDTH, HEIGHT = 256, 512
# Texture 3 is Yellow Toad's ordinary palette. Texture 0 is Blue Toad's.
ACTORS = (('Mario', 0, .789), ('Luigi', 0, .765), ('Kinopio', 3, .835), ('Kinopio', 0, .835))


def poses():
    def group(clip, yaw, times):
        return [(clip,t,yaw) for t in times]
    return (group('wait', 48, (0,95)) +
            group('run', 42, (1,11,21,31,41,51)) +
            group('jump_d', 54, (1,6,11.5)) +
            group('jumped', 54, (3,)) +
            group('balloon_wait', 39, (4,36,64,96)) +
            group('star_roll', 56, (0,2.5,5,7.5)) +
            group('coin_comp', 0, (0,19,38,57,76,95,114,133)) +
            group('dm_glad', 10, (2,9,22,34)))


def bank():
    entries = read('P_rcha')
    names = {key for key,_,_ in poses()}
    return {n: motion.Clip(mesh.data[p:], player=False) for g,n,p in entries
            if g.startswith('AnmChr') and n in names}


def frames(actor, palette, scale, animations):
    entries = read(actor)
    models = {n: Model(p) for g,n,p in entries if g.startswith('3DModels')}
    scene = Scene(0)
    scene.textures(entries,actor)
    tex = {n:i for i,(_,n) in enumerate(scene.tex)}
    for key in ('player_body.', 'player_head.'):
        tex[key+'0'] = tex[key+str(palette)]
    body = Part(models[actor[0]+'B_model'], 'super', tex)
    head = Part(models[actor[0]+'H_model'], 'super', tex)
    hat,_ = skeleton(head.model, None, 0)
    exe = compile_cpp(ROOT/'player'/'walker.cpp', ROOT/'raster.cpp', ROOT/'player'/'effects.hpp')
    textures = b''.join(scene.tex.values())
    # Work in groups of 16, leaving ample room for limbs and the aerial rolls.
    for offset in (0, 16):
        layers = []
        for k,(key,t,yaw) in enumerate(poses()[offset:offset+16]):
            clip = animations[key]
            if t>clip.end:
                raise ValueError(f'Missing source tick {key} at {t}')
            rig,nodes = skeleton(body.model, clip, t, actor!='Mario')
            cam = pack('<4f', scale, k%4*64+32, k//4*64+51, 12.)
            view = rotation(yaw)
            layers.extend(body.draw(view, rig, cam))
            layers.extend(head.draw(multiply(view,nodes['face_1']), hat, cam))
        source = pack('<II', len(scene.tex), len(layers)) + textures + b''.join(layers)
        raster = subprocess.check_output([str(exe)], input=source)[:256*256*4]
        if len(raster)!=256*256*4:
            raise ValueError('Expected the full RGBA companion render')
        for k in range(16):
            x,y = k%4*64,k//4*64
            rows = (4*(j*256+x) for j in range(y,y+64))
            patch = crop(b''.join(raster[s:s+256] for s in rows),64,64)
            if (not patch or min(patch.x,patch.y)<1 or
                    max(patch.x+patch.w,patch.y+patch.h)>=64):
                raise ValueError(f'Clipping in {actor} cell {offset+k}')
            yield patch


def page(actor, palette, scale, animations):
    pixels = bytearray(WIDTH*128*4)
    bounds = []
    for n, patch in enumerate(frames(actor, palette, scale, animations)):
        factor = min(1., 29/patch.h, 30/patch.w)
        w,h = round(patch.w*factor), round(patch.h*factor)
        x = 16+round((patch.x-32)*factor)
        if 12<=n<20:
            x = (32-w)//2
        x = max(1,min(31-w,x))
        y = 30-h
        if 16<=n<20:
            y = (32-h)//2
        reduced = resize(patch,w,h)
        for j in range(h):
            dest = 4*((n//8*32+y+j)*WIDTH+n%8*32+x)
            pixels[dest:dest+4*w] = reduced[j*4*w:(j+1)*4*w]
        bounds.append([x,y,w,h])
    pixels = illuminate(pixels)
    atlas = Atlas(32)
    for n in range(32):
        cells = []
        for j in range(32):
            p = 4*((n//8*32+j)*WIDTH+n%8*32)
            cells.append([pixels[i:i+4] for i in range(p,p+128,4)])
        atlas.add(n,cells)
    return bytes(pixels), atlas.data, bounds


def main():
    OUT.mkdir(exist_ok=True, parents=True)
    animations = bank()
    images = []
    meta = {'poses':poses(), 'width':WIDTH,'height':HEIGHT, 'pivot':[16,30], 'actors':[]}
    header = Atlas(32)
    header.data.clear()
    for actor,palette,scale in ACTORS:
        pixels,data,bounds = page(actor,palette,scale,animations)
        images.append(pixels)
        header.data.extend(data)
        meta['actors'].append({'model':actor, 'palette':palette, 'bounds':bounds})
    if len(header.data)!=WIDTH*HEIGHT*2:
        raise ValueError('Unexpected credit sprite byte count')
    (OUT/'Cast.png').write_bytes(rgba_png(WIDTH,HEIGHT,b''.join(images)))
    (OUT/'Cast.json').write_text(json.dumps(meta,indent=2)+'\n')
    lines = []
    header.header(lines)
    lines[0] = 'alignas(128) static const unsigned char partyAtlas[]={'
    (OUT/'Cast.inc').write_text('\n'.join(lines)+'\n')
    print('128 companion poses, 256 x 512 RGBA4')


if __name__=='__main__':
    main()
