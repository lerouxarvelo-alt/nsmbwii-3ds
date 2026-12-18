"""Build optional guest routes. Originals remain available until a request is active."""
from pathlib import Path
from struct import unpack_from as u
import os,sys

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT))
from modules.rescue import assets
from wii import iter_areas,rows
import gold,extras

def stops():
    seen=set()
    for name,area,blocks,_ in iter_areas():
        for b in rows(blocks[7],16,b'\xff'*4):
            profile,x,y=u('>3H',b)
            if profile!=422:continue
            if name in seen:raise ValueError('Multiple guests on '+name)
            seen.add(name)
            # Sprites can lie between columns. Shorten the eight-pixel
            # offset so Gold can use a real native item block on layer 1.
            yield name,area,x//16,y//16
    if len(seen)!=29:raise ValueError('Expected 29 rescue courses')

def branch(root,file,area,x,y,letter):
    table=gold.load_gold(root/file)
    name=f'course/course{area}_bgdatL1.bin'
    data=table.get(name,b'\xff\xff')
    tiles=[u('<5H',r) for r in rows(data,16,b'\xff\xff')]
    # The regular archive already contains the one-coin question block.
    # Swap its reward only on the rescue branch. Do not add a second tile
    # or search a neighbouring column (which can hold a different reward).
    matches=[j for j,tile in enumerate(tiles) if tile==(30,x,y,1,1)]
    if len(matches)!=1:
        raise ValueError('Expected exactly one ordinary guest block in '+file)
    off=16*matches[0]
    table[name]=data[:off]+extras.tile(32,x,y)+data[off+16:]
    assets.save(root/(letter+file[1:]),gold.sarc(table))
    return (x*16+8,(y+1)*16)

def generate(root,dest):
    dest.mkdir(exist_ok=True,parents=True)
    text=[]
    for name,area,x,y in stops():
        world,level=map(int,name.split('-'))
        result=branch(root,'W'+name+'.sarc',area,x,y,'F')
        if name=='03-05':
            other=branch(root,'X'+name+'.sarc',area,x,y,'H')
            if result!=other:raise ValueError('Red switch moved rescue block')
        text.append('    {0x%04x,%d,%d,%d},'%(world*256+level,area-1,*result))
    assets.save(dest/'GuestStops.inc','\n'.join(text)+'\n')
    m,_=assets.load('MG_kinopio')
    joints=assets.skeleton(m['KDB_model'])
    _,c=assets.load('K_rcha')
    text=[]
    for name,track,count in (('idle','wait',16),('held','busy_wait',12),('turn','roll_jump',16),
                             ('cheer','goal_glad',18),('crouch','stoop',10)):
        clip=c['KB_'+track]
        text.append('static constexpr short '+name+'[][11][12]={')
        for i in range(count):
            pose=joints.at(clip,clip.end*i//count)
            text.append('  {'+','.join('{'+assets.csv(assets.compact(pose[k]))+'}' for k in (*range(10),15))+'},')
        text.append('};')
    assets.save(dest/'GuestPoses.inc','\n'.join(text)+'\n')
    print('Built 29 guest stops, red-switch variant and 72 animation poses.')

if __name__=='__main__':
    generate(Path(sys.argv[1])/'Course',Path(sys.argv[2]))
