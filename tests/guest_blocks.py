"""Audit normal, red-switch and active Toad blocks against the provided courses."""
import argparse
from pathlib import Path
from struct import unpack_from
import sys

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'course'))
from placements import objects, records
import gold
import wii


def inspect(folder, headers, world_one=False):
    count=0
    targets=[]
    stops=records(headers,'GuestStops.inc')
    if world_one and stops is not None:
        stops=[v for v in stops if v[0]>>8==1]
    for stage,area,b,layers in wii.iter_areas(1 if world_one else None):
        for r in wii.rows(b[7],16,b'\xff'*4):
            t,x,y=unpack_from('>3H',r)
            if t!=422:
                continue
            assert not any(r[6:12]), (stage,'unexpected guest mode')
            col,row=x//16,y//16
            world,course=map(int,stage.split('-'))
            targets.append((world*256+course,area-1,col*16+8,row*16+16))
            for src,dst in ([('W','F'),('X','H')] if stage=='03-05' else [('W','F')]):
                regular=gold.load_gold(folder/(src+stage+'.sarc'))
                rescue=gold.load_gold(folder/(dst+stage+'.sarc'))
                layer=f'course/course{area}_bgdatL1.bin'
                assert set(regular)==set(rescue)
                assert {name for name in regular if regular[name]!=rescue[name]}=={layer}
                cells=list(objects(regular[layer],False))
                matching=[i for i,(slot,kind,tx,ty,w,h) in enumerate(cells)
                          if tx<=col<tx+w and ty<=row<ty+h]
                assert len(matching)==1, (stage,area,'overlap',matching)
                index=matching[0]
                assert cells[index]==(0,30,col,row,1,1),stage
                # Only the low byte of the object ID is permitted to differ.
                expected=bytearray(regular[layer])
                expected[16*index]=32
                assert rescue[layer]==bytes(expected), (stage,area,'changed another object')
                count+=1
    assert stops is not None and sorted(targets)==sorted(stops)
    if world_one:
        assert sorted(k for k,*_ in targets)==[0x101,0x102,0x103,0x105,0x106] and count==5
        print('PASS World 1: five request courses, exact block positions and no other layer changes')
    else:
        assert len(targets)==29 and count==30
        print('PASS 29 normal coin blocks, 29 rescue blocks and both red-switch versions')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--pack',type=Path,required=True)
    p.add_argument('--headers',type=Path,required=True)
    p.add_argument('--world-one',action='store_true',help='Check the five World 1 rescue branches')
    a=p.parse_args()
    inspect(a.pack/'romfs/Course',a.headers,a.world_one)
