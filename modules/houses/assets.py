"""Adapt the player's Wii bonus rooms to native, single-screen Gold courses."""
import os
import sys
from collections import Counter
from pathlib import Path
from struct import pack_into,unpack_from
ROOT=Path(__file__).resolve().parents[2]
sys.path[:0]=[str(ROOT/'sprites'),str(ROOT/'course'),str(ROOT/'powerups/tools')]
import wii,gold,extras
import wii_mesh as mesh
from rider_config import OBJECT

CACHE=Path(os.environ['NSMB_DUAL_OUT'])
OUT=CACHE/'houses'
RED=os.environ.get('TWIN_PANELS')=='1'
GREEN=os.environ.get('TWIN_BLAST')=='1'

def actors(room,kind):
    return [r for r in wii.rows(room[7],16,extras.FF) if unpack_from('>H',r)[0]==kind]

def original(name):
    return wii.load_wii(wii.STAGE/(name+'.arc'))

def convert(name,green):
    # Preserve each original foyer, the actual area change, both music
    # selections and the local wallpaper. Use a native climbable fence.
    archive=gold.load_gold(CACHE/'course'/(name+'.sarc'))
    path='course/course2.bin'
    b=gold.blocks(archive[path])
    x,y,width,height=unpack_from('<4H',b[9])
    if (width,height)!=(320,192):raise ValueError(f'Unexpected dimensions in {name}')
    layer='course/course2_bgdatL1.bin'
    existing=gold.rows(archive[layer],16,b'\xff\xff')
    floor=next(z for z in existing if unpack_from('<H',z)[0]==4096)
    if (x,y)!=( (560,256) if green else (336,208) ):
        raise ValueError(f'Unexpected placement in {name}: {(x,y)}')
    objects=[floor]
    if not green:
        b[0]=b[0][:64]+b'S1_Kanaami'.ljust(32,b'\0')+b[0][96:]
        objects.append(extras.tile(0x2000,23,14,16,10))
    else:
        # Place a single player near the centre. No extra physics or
        # point-awarding actors remain from the native balloon challenge.
        start=bytearray(b[6])
        pack_into('<H',start,0,712)
        b[6]=bytes(start)
    # Keep the real door for leaving a room before playing.
    extras.actors(b,[k for k in gold.rows(b[7],24,extras.FF) if unpack_from('<H',k)[0]==287])
    archive[path]=gold.rebuild(b)
    archive[layer]=b''.join(objects)+b'\xff\xff'
    blob=gold.sarc(archive)
    if set(gold.load_gold(blob))!=set(archive):raise ValueError(name)
    (OUT/('W'+name+'.sarc')).write_bytes(blob)

def layouts(room):
    # Wii sprite 428 stores a position and six four-bit face indices.
    cells=[None]*18
    for row in actors(room,428):
        index=row[11]
        if index>=18 or cells[index] is not None:raise ValueError('Duplicate panel index')
        cells[index]=[(int.from_bytes(row[8:11],'big')>>shift)&15 for shift in range(20,-1,-4)]
    if any(c is None for c in cells):raise ValueError('Incomplete card grid')
    boards=list(zip(*cells))
    for board in boards:
        counts=Counter(board)
        if max(counts)>8 or counts[7]!=2 or counts[8]!=2 or any(v%2 for v in counts.values()):
            raise ValueError(f'Invalid panel pairs {counts}')
    return boards

def table(row):
    if isinstance(row,(list,tuple)):return '{'+','.join(table(a) for a in row)+'}'
    return str(row)

def panels(lines):
    files=sorted(f for f in wii.STAGE.glob('0?-??.arc') if 26<=int(f.stem[3:])<=29)
    ids=[];sets=[]
    for file in files:
        src=original(file.stem)
        if 'course/course2.bin' not in src:continue
        room=wii.blocks(src['course/course2.bin'])
        if not actors(room,428):continue
        convert(file.stem,False)
        w,s=map(int,file.stem.split('-'))
        grids=layouts(room)
        if grids not in sets:sets.append(grids)
        ids.append((256*w+s,sets.index(grids)))
    if len(ids)!=12:raise ValueError('Expected all twelve rooms with flip panels')
    lines.append('static constexpr unsigned short grids[][2]='+table(ids)+';')
    lines.append('static constexpr unsigned char cards[][6][18]='+table(sets)+';')
    print(len(ids),'wire rooms,',len(sets)*6,'unique-layout slots')

def load(name):
    b=wii.load_wii(OBJECT/(name+'.arc'))['g3d/'+name+'.brres']
    mesh.load(b)
    return b

def rgba(name):
    b=mesh.data
    v=mesh.idx[name]
    w,h,f=mesh.get(v+28,'HHI')
    base=v+mesh.u(b,v+16)
    if f not in (4,5,6):raise ValueError(f'Unsupported bonus-room texture {name}')
    def pixel(x,y):
        block=(y//4*(w//4)+x//4)*(64 if f==6 else 32)
        p=base+block+2*(y%4*4+x%4)
        if f==6:return b[p+1],b[p+32],b[p+33],b[p]
        c=mesh.H(b,p)
        if f==4:return ((c>>11)*255//31,(c>>5&63)*255//63,(c&31)*255//31,255)
        if c&32768:return tuple((c>>k&31)*255//31 for k in (10,5,0))+(255,)
        return tuple((c>>k&15)*17 for k in (8,4,0))+((c>>12)*255//7,)
    return [[pixel(x,y) for x in range(w)] for y in range(h)]

sys.path.insert(0,str(ROOT/'modules/engine'))
from atlas_rgba4 import Atlas

def generate():
    OUT.mkdir(parents=True,exist_ok=True)
    lines=['#pragma once','// Generated locally for a private build.']
    atlas=Atlas()
    if RED:
        panels(lines)
        load('MG_RotatePanel')
        for i in range(10):atlas.add(i,rgba(f'item_icon.{i}'))
        for i in range(3):atlas.add(10+i,rgba(f'panel.{i}'))
    if GREEN:
        sys.path.insert(0,str(ROOT/'modules/blast'))
        from blast_assets import blast
        blast(lines,atlas,sys.modules[__name__])
    atlas.add(31,[[(255,255,255,255)]*32]*32)
    atlas.header(lines)
    (OUT/'HouseData.hpp').write_text('\n'.join(lines)+'\n')

if __name__=='__main__':generate()
