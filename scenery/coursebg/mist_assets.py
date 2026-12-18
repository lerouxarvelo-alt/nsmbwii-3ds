"""Extract the moving cloud patches in the private Wii stage data."""
import argparse
from pathlib import Path
from struct import pack_into, unpack_from

from backdrops import OBJECT, OUTPUT, wii, mesh


def texture(data):
    """Pack the three live IA8 sprites as an RGBA4 atlas with Wii TEV tint."""
    mesh.load(data)
    atlas = bytearray(128 * 128 * 2)
    for frame in range(3):
        pos = mesh.idx[f'wny_mist.{frame}']
        if mesh.get(pos + 28, 'HHI') != (64,64,3):
            raise ValueError('Expected a 64×64 IA8 mist sprite')
        start = pos + mesh.u(data,pos+16)
        for y in range(64):
            for x in range(64):
                tile = (y//4)*16+x//4
                sample = (y%4)*4+x%4
                a,v = unpack_from('BB', data, start + tile*32 + sample*2)
                # GX interpolates (0,100,255) to (250,250,255) by intensity.
                red, green = round(250*v/4335), round((100+150*v/255)/17)
                c = red<<12 | green<<8 | 0xf0 | round(a/17)
                col,row = x+64*(frame%2),y+64*(frame//2)
                at = (row//8*16+col//8)*64
                for bit in range(3):
                    at += (((col>>bit)&1) | (((row>>bit)&1)<<1)) << (2*bit)
                pack_into('<H', atlas, at*2, c)
    return bytes(atlas)


def sites(all_courses=False):
    if all_courses:
        stages = wii.iter_areas()
    else:
        source = wii.load_wii(wii.STAGE/'01-01.arc')['course/course1.bin']
        stages = [('01-01',1,wii.blocks(source),{})]
    for stage,area,b,_ in stages:
        key = int(stage[:2])*256 + int(stage[3:])
        for actor in wii.rows(b[7],16,b'\xff'*4):
            kind,flags,zone = unpack_from('>H6xIB',actor)
            if kind != 446:
                continue
            boxes = [unpack_from('>4H',row) for row in wii.rows(b[10],12)
                     if row[8] == (flags&255)]
            if len(boxes)!=1 or not all(boxes[0][2:]) or flags>255:
                raise ValueError(f'Unexpected cloud site in {stage}/{area}')
            yield key,area-1,zone,*boxes[0],flags


def generate(out=None, all_courses=False):
    target = Path(out) if out else OUTPUT.parents[2]
    target.mkdir(exist_ok=True,parents=True)
    data = wii.load_wii(OBJECT/'env_mist.arc')['g3d/env_mist.brres']
    atlas = texture(data)
    fields = list(sites(all_courses))
    if sum(site[0]==0x101 for site in fields)!=8:
        raise ValueError('Expected the eight opening cloud banks')
    lines = ['#pragma once', 'namespace wii_mist {',
             'static constexpr Site sites[]={']
    for entry in fields:
        lines.append('    {'+','.join(map(str,entry))+'},')
    lines.extend(['};','alignas(4) static const unsigned char pixels[]={'])
    lines.extend(','.join(map(str,atlas[k:k+32]))+',' for k in range(0,len(atlas),32))
    lines.extend(['};','}', ''])
    (target/'WiiMistData.hpp').write_text('\n'.join(lines),encoding='ascii')
    print(f'{len(fields)} moving cloud banks, {len(atlas)} texture bytes')
    return fields


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path)
    parser.add_argument('--all-courses',action='store_true')
    args = parser.parse_args()
    generate(args.output,args.all_courses)
