"""Build the eight quads at the entrance to Wii 1-4 from local art only."""
from hashlib import sha256
from struct import pack, unpack_from
import sys

if __package__:
    from .rider_assets import OBJECT, OUTPUT, PROJECT, load_wii, save, w
else:
    from rider_assets import OBJECT, OUTPUT, PROJECT, load_wii, save, w
import wii, tiles
sys.path.insert(0, str(PROJECT/'modules'/'engine'))
from atlas_rgba4 import Atlas

SOURCES = {
    'obj_hana': 'e940c5a495e7b26fff5d0e9bbf17b65b07d1112719199e9b2ecb412e4d01ad8e',
    'obj_kusa': '0fec1e83b153c946a8c6197b5072b347df22ed40b4e7728d1aa2aac8c496f19d',
}


def positions():
    source = load_wii(wii.STAGE/'01-04.arc')
    blocks = wii.blocks(source['course/course1.bin'])
    names = tiles.name_list(blocks[0])
    if names[1]!='Pa1_nohara':
        raise ValueError('Expected the grassland entrance to Wii 1-4')
    zone = next(row for row in wii.rows(blocks[9],24) if row[12]==0)
    zx,zy,zw,zh = unpack_from('>4H',zone)
    sites = []
    for slot,item,x,y,width,height in tiles.wii_rows(wii.layers(source,1)[1]):
        if slot!=1 or not 41<=item<=51:
            continue
        point = (x*16+8, (y+1)*16)
        if (width,height)!=(1,1) or not (zx<=point[0]<zx+zw and zy<=point[1]<zy+zh):
            raise ValueError('Unexpected plant region in Wii 1-4')
        sites.append((*point,item))
    if sorted(i for x,y,i in sites)!=[41,42,45,48,50]:
        raise ValueError('Expected two flowers and three grass tiles')
    return sorted(sites)


def rgba(node):
    if w.get(node+28,'HHI')!=(32,32,5):
        raise ValueError('Expected 32 by 32 RGB5A3')
    base = node+w.u(w.data,node+16)
    def pixel(x,y):
        addr = base+32*((y//4)*8+x//4)+2*(4*(y%4)+x%4)
        value, = w.get(addr,'H')
        if value&0x8000:
            return tuple(round(((value>>i)&31)*255/31) for i in (10,5,0))+(255,)
        return tuple(((value>>i)&15)*17 for i in (8,4,0))+(round(((value>>12)&7)*255/7),)
    return [[pixel(x,y) for x in range(32)] for y in range(32)]


def generate(out=OUTPUT):
    out.mkdir(parents=True,exist_ok=True)
    sheet = Atlas()
    # The middle of the four-tile lawn is object 50. It contributes both
    # the third grass image and the pink flower above it. Keep the stem on
    # its own quad so the blossom follows the deformed end.
    for name,digest in SOURCES.items():
        raw = (OBJECT/(name+'.arc')).read_bytes()
        if sha256(raw).hexdigest()!=digest:
            raise ValueError('Expected the supplied USA Rev 2 '+name+'.arc')
        w.load(load_wii(raw)['g3d/'+name+'.brres'])
        cells = ((0,'01'),(1,'02'),(2,'03'),(3,'05')) if name=='obj_kusa' else (
                 (4,'_kuki'),(5,'03'),(6,'02'))
        for index,suffix in cells:
            sheet.add(index,rgba(w.idx[name+suffix]))
    # One 256x32 row, one unoccupied cell. No animation frames in the ARM image.
    save(out/'Meadow.bin',pack('<4I',0x31544853,256,32,32)+sheet.data[:16384])
    sites = positions()
    lawn = [(x,y,{41:0,42:1,50:2,45:3}[i]) for x,y,i in sites if i!=48]
    blooms = [(x,y,{48:5,50:6}[i]) for x,y,i in sites if i in (48,50)]
    def row(name,points):
        return 'static constexpr Site '+name+'[]={' + ','.join('{%d,%d,%d}'%v for v in points) + '};\n'
    save(out/'WiiFloraData.hpp','#pragma once\nnamespace wii_flora {\n'+
         row('lawn',lawn)+row('blooms',blooms)+'}\n')
    print('Wii 1-4 entrance, 4 grass patches, 2 flower and stem pairs, 16384 bytes')


if __name__=='__main__':
    generate()
