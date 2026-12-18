"""Build the two castle ice trains from the supplied Wii stage and object."""
import argparse
from hashlib import sha256
from pathlib import Path
from struct import unpack_from

if __package__:
    from .rider_assets import OBJECT, OUTPUT, w, model_blob, save
else:
    from rider_assets import OBJECT, OUTPUT, w, model_blob, save

import wii


def routes():
    raw = wii.load_wii(wii.STAGE/'03-24.arc')['course/course1.bin']
    data = wii.blocks(raw)
    paths = {}
    for record in wii.rows(data[12], 8):
        key, first, count = unpack_from('>BxHH', record)
        paths[key] = [unpack_from('>2H', data[13], k*16) for k in range(first, first+count)]
    found = []
    for record in wii.rows(data[7], 16, b'\xff'*4):
        kind, x, y, flags, zone = unpack_from('>3H2xIB', record)
        if kind != 166:
            continue
        if flags not in (0x2010011f, 0x2010022f):
            raise ValueError('Unknown snake block settings')
        rail = paths[(flags >> 4) & 15]
        cells = []
        for (x0, y0), (x1, y1) in zip(rail, rail[1:]):
            dx, dy = x1-x0, y1-y0
            if (dx and dy) or dx%16 or dy%16:
                raise ValueError('Unexpected ice train step')
            count = (abs(dx)+abs(dy))//16
            for k in range(count):
                cells.append((x0+8+k*dx//count, y0+8+k*dy//count))
        cells.append((rail[-1][0]+8, rail[-1][1]+8))
        found.append((zone, (flags&15)+3, (.5, 1., 1.4)[(flags>>8)&3], cells))
    if len(found)!=2 or sum(len(r[-1]) for r in found)<400:
        raise ValueError('Incomplete World 3 castle train tracks')
    return found


def texture():
    # I8 and IA8 use 32-byte GX tiles in the original BRRES.
    def sample(name, x, y):
        p = w.idx[name]
        width, height, fmt = w.get(p+28, 'HHI')
        if fmt not in (1, 3):
            raise ValueError('Unexpected ice train texture')
        u, v = int(x*width)%width, int(y*height)%height
        size = 2 if fmt==3 else 1
        span = 8//size
        offset = p+w.u(w.data, p+16)+32*((v//4)*(width//span)+u//span)
        offset += size*((v%4)*span+u%span)
        return w.data[offset+size-1], w.data[offset]

    out = []
    for y in range(64):
        row = []
        for x in range(64):
            u, v = (x+.5)/64, (y+.5)/64
            i, a = sample('block_snake_ice', u, v)
            glow = sample('lm_01mo', u, v)[0]
            edge = max(0., max(abs(u-.5), abs(v-.5))-.37)*5
            red = (.24*i + .08*a + glow*.08)*(1-edge*.52)
            green = (.80*i + 21 + .23*a + glow*.11)*(1-edge*.48)
            blue = .48*i + 183
            row.append(tuple(max(0, min(255, round(c))) for c in (red, green, blue)))
        out.append(row)
    return out


def highlights(track):
    # The original SRT0 uses a 200-frame clip with a 20-tick sweep.
    start, slope, stop, end = w.get(track+196, '4f')
    if w.H(w.data, track+32)!=200 or slope!=.0625 or stop!=20 or abs(end-start-1.25)>.001:
        raise ValueError('Unexpected ice train reflection')
    p=w.idx['block_snake_ice_env']
    if w.get(p+28,'HHI')!=(32,32,1):
        raise ValueError('Expected an I8 map')
    base=p+w.u(w.data,p+16)
    pixels=bytearray(64*64*2)
    for frame in range(16):
        for j in range(16):
            for i in range(16):
                u=int(((i+.5)*.75/16+start+slope*frame*20/16)*32)%32
                v=2*j+1
                mask=w.data[base+32*((v//4)*4+u//8)+8*(v%4)+u%8]
                x=16*(frame%4)+i
                y=16*(frame//4)+j
                offset=((y//8)*8+x//8)*64
                for k in range(3):
                    offset+=((x>>k&1)|((y>>k&1)<<1))<<(k*2)
                if not (i in (0,15) or j in (0,15)):
                    texel=0xaff0+round(mask/17)
                    pixels[2*offset:2*offset+2]=texel.to_bytes(2,'little')
    return ['alignas(128) constexpr unsigned char shine[]={']+[
        ','.join(str(c) for c in pixels[k:k+64])+',' for k in range(0,len(pixels),64)]+['};']


def generate(out=OUTPUT):
    out = Path(out)
    out.mkdir(exist_ok=True, parents=True)
    raw = (OBJECT/'block_snake_ice.arc').read_bytes()
    if sha256(raw).hexdigest() != '8929724687beceb5138d3bf2f77ce951b6a0e36cf195fc5f655fca4822becb78':
        raise ValueError('Unexpected Object/block_snake_ice.arc')
    blob, = wii.load_wii(raw).values()
    w.load(blob)
    ids = {}
    for group, name, offset in w.brres(blob):
        if group.startswith('Textures'):
            w.idx[name]=offset
        elif group.startswith('3DModels'):
            model=offset
        elif group.startswith('AnmTexSrt'):
            track=offset
        elif group.startswith('AnmClr'):
            ids[name]=offset
    vertices, triangles=w.vertices(model,0)
    if (len(vertices),len(triangles))!=(24,38):
        raise ValueError('Unexpected ice train model')
    mesh,_=model_blob([(p,n,t,c) for _,p,n,c,t in vertices],
                      [(i,k,j) for i,j,k in triangles], texture())
    save(out/'WiiIceTrain.bcres', mesh)
    lines=['#pragma once','#include "WiiIceSnake.hpp"','namespace wii_snake {',
           f'constexpr unsigned bytes={len(mesh)}, vertices={len(vertices)};']
    for name in ('create','ridden'):
        p=ids[name]
        count=w.H(blob,p+32)+1
        line=blob[p+97:p+97+4*count:4]
        if len(line)!=count or count not in (76,11):
            raise ValueError('Unexpected ice train color track')
        lines.append('constexpr unsigned char '+name+'[]={'+','.join(map(str,line))+'};')
    lines.extend(highlights(track))
    rows=[]
    for zone, links, speed, points in routes():
        lines.append('constexpr Node rail'+str(zone)+'[]={')
        for i in range(0,len(points),8):
            lines.append('    '+''.join('{%d,%d},'%p for p in points[i:i+8]))
        lines.append('};')
        rows.append(f'    {{rail{zone},{len(points)},{links},{zone},{speed}f}},')
    lines.extend(['constexpr Route routes[]={',*rows,'};','} // namespace wii_snake',''])
    save(out/'WiiIceSnakeData.hpp','\n'.join(lines))


if __name__ == '__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('out',type=Path)
    generate(ap.parse_args().out)
