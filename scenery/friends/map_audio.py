"""Append map cues after the existing suite, retaining its IDs and cache format."""


import argparse
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent.parent/'sprites'))
import ambient_audio as ambient
from ambient_audio import mixer


def events(Event):
    # Each index and each branch location belongs to the unmodified local
    # BRSAR. The ambient compiler checks programs and 24-bit relocations.
    normal = (0x109,16)
    short = (1,16)
    return (
        Event("HelpMark",1596,30,(0,)),
        Event("HelpAway",1597,46,(0,)),
        # The last track ends with a branch to an earlier track. Append
        # its one-byte terminator again for the bounded score check.
        Event("HouseAppear",1594,54,(9,),(2,51),(0x5b8,1)),
        Event("HouseAway",1595,65,(12,47),(2,7,42)),
        Event("GoombaShow",1598,74,(17,53),(2,7,49)),
        Event("GoombaLook",1599,23,(0,)),
        Event("GoombaGrab",1600,6,(0,)),
        Event("StepRock",1542,6,(0,),(3,),normal),
        Event("StepRockL",1543,6,(0,),(3,),normal),
        Event("StepCliff",1544,6,(0,),(3,),normal),
        Event("StepCliffL",1545,6,(0,),(3,),normal),
        Event("StepSand",1546,8,(0,),(5,),normal),
        Event("StepSandL",1547,8,(0,),(5,),normal),
        Event("StepSnow",1548,10,(0,),(7,),normal),
        Event("StepSnowL",1549,10,(0,),(7,),normal),
        Event("StepWater",1550,8,(2,),(5,),normal),
        Event("StepWaterL",1551,6,(0,),(3,),normal),
        Event("StepCloud",1552,14,(8,),(11,),normal),
        Event("StepCloudL",1553,14,(8,),(11,),normal),
        Event("StepWood",1556,6,(0,),(3,),short),
        Event("StepWoodL",1557,6,(0,),(3,),short),
        Event("StepPenguin",1558,16,(10,),(13,),normal),
        Event("StepPenguinL",1559,43,(6,),(20,24),normal),
        Event("StepRope",1562,32,(0,)),
        Event("StepRopeL",1563,32,(0,)),
        Event("StepIron",1564,6,(0,),(3,),short),
        Event("StepIronL",1565,6,(0,),(3,),short),
        Event("StepVine",1572,4,(4,),(1,),(0x163e,11)),
        Event("MapJump",1566,30,(0,)),
        Event("MapJumpSmall",1567,6,(6,),(3,),(0x4af,30)),
        Event("MapJumpMini",1568,32,(2,)),
        Event("MapLand",1590,6,(0,),(3,),(0x568,17)),
        Event("MapLandPenguin",1591,19,(0,)),
        Event("MapSwitch",1618,24,(3,8,13,18)),
        Event("MapBlocks",1619,27,(4,27),(1,),(0x25e,17)),
        Event("MapBlocksOff",1620,20,(4,20),(1,),(0x25e,17)),
        Event("MapThorns",1621,108,(21,),(2,7,12,81,93,105),(0x33b,1)),
        Event("PipeGrow",1623,78,(10,24,51),(2,7)),
        Event("DoorPush",1574,14,(0,)),
    )


def split(archive, bank, number, key):
    """Resolve the note range in one of the Wii key-split instrument banks."""
    start, size, _, _ = archive.bank(bank)
    data = archive.raw[start:start+size]
    base = mixer.u(data,16)+8
    row = base+4+number*8
    address = base+mixer.u(data,row+4)
    if data[row+1]!=2 or data[address] not in (2,3):
        raise ValueError(f'Unknown key map for bank {bank} program {number}')
    for part in range(data[address]):
        if key<=data[address+1+part]:
            pointer=base+mixer.u(data,address+8+8*part)
            return mixer.u(data,pointer),data[pointer+4:pointer+20]
    raise ValueError('Unmapped key in Wii instrument')


def score(archive, event, meta, seq, program):
    # Gold's sound packer accepts one sample per added bank program.
    # Keep both key ranges when a single phrase plays both notes.
    if event.index not in (1558,1559,1619,1620,1623):
        return ambient.compile_event(archive,event,meta,seq,program)
    pos,bank=meta['position'],meta['bank']
    extra,size=event.fragment
    code = bytearray(seq[pos:pos+event.length]+seq[extra:extra+size])
    if len(code)!=event.length+size or code[-1] not in (0xfd,0xff):
        raise ValueError('Unexpected score length for '+event.name)
    refs=list(event.references)
    patches=list(event.programs)
    for ref in refs:
        value=int.from_bytes(code[ref:ref+3],'big')
        if extra<=value<extra+size:
            value=pos+event.length+value-extra
        if code[ref-1] not in (0x89,0x8a) and code[ref-2]!=0x88:
            raise ValueError('Unexpected map score branch')
        if not pos<=value<pos+len(code):
            raise ValueError('External score target '+event.name)
        code[ref:ref+3]=value.to_bytes(3,'big')

    def choose(index,key):
        if code[index]!=0x81:
            raise ValueError('Expected a patchable map program')
        number=code[index+1]
        params=archive.instrument(bank,number) if key is None else split(archive,bank,number,key)
        code[index+1]=program(bank,*params)

    if event.index in (1558,1559):
        choose(patches[0],60)
        if event.index==1559:
            # One branch chooses note 61. The other still points to its
            # shared 60 phrase, now two bytes later in the same sequence.
            if code[39]!=61 or code[55]!=60:
                raise ValueError('Unexpected Penguin steps')
            code[27:27]=bytes((0x81,69))
            choose(27,61)
            patches.append(27)
            code[24:27]=(pos+45).to_bytes(3,'big')
    elif event.index in (1619,1620):
        choose(4,None)
        index=event.length
        choose(index,59)
        if code[index+4]!=59 or code[index+9]!=60:
            raise ValueError('Unexpected block switch notes')
        code[index+9:index+9]=bytes((0x81,33))
        choose(index+9,60)
        patches.append(index+9)
    else:
        # Each pipe track has only one explicit note. The original random
        # transpose and pitch modulation stay in the score.
        choose(10,None)
        choose(24,60)
        choose(51,60)
    return dict(meta,commands=code.hex(),patches=patches,relocs=refs)


# Keep headroom when long effects overlap a second map event and the music.
GAIN = {
    'PipeGrow':58, 'MapThorns':78, 'DoorPush':90,
    'MapBlocks':83, 'MapBlocksOff':83,
    'MapJump':78, 'MapJumpSmall':78, 'MapJumpMini':78,
}


def additions(archive,cues,program):
    cache={}
    def cached(bank,wave,params):
        key=bank,wave,params
        if key not in cache:
            cache[key]=program(*key)
        return cache[key]

    ambient.additions(archive,cues,cached)
    names = {pair[0]:name for name,pair in archive.events.items()}
    for event in events(ambient.Event):
        if event.name in cues:
            raise ValueError('Duplicate map event '+event.name)
        meta,seq=archive.event(names[event.index])
        cue=score(archive,event,meta,seq,cached)
        gain=GAIN.get(event.name,100)
        cue['volume']=(cue['volume']*gain+50)//100
        cues[event.name]=cue
    # rider_audio checks the assembled instrument count across all features
    # once the exact sample and CBNK parameter bytes are known.


def build(mount=True, output=mixer.OUTPUT,
          original=mixer.GOLD/'Sound'/'BigRedSound.bcsar', sound=mixer.WII_SOUND):
    output=Path(output)
    output.mkdir(exist_ok=True,parents=True)
    with TemporaryDirectory(dir=output) as temp:
        data,names=mixer.make(Path(original).read_bytes(),Path(sound).read_bytes(),
                              Path(temp),mount=mount,extra=additions)
    before=26 if mount else 0
    expected=tuple(e.name for e in ambient.EVENTS+events(ambient.Event))
    if names[before:]!=expected:
        raise ValueError('Unexpected map event order')
    start=mixer.FIRST_NEW+before
    base=ambient.ambient_header(start)
    first=start+len(ambient.EVENTS)
    rows=['#define WII_MAP_SOUNDS 1','namespace wii_ambient {','enum : unsigned {']
    rows.extend(f'    {e.name}=0x{first+i:08X},' for i,e in enumerate(events(ambient.Event)))
    rows.extend(['};','}',''])
    files={'BigRedSound.bcsar':data,'WiiAmbientSounds.hpp':base+'\n'.join(rows).encode()}
    if mount:
        files['WiiRiderSounds.hpp']=mixer.mount_header(names[:before])
    for name,raw in files.items():
        temp=output/(name+'.tmp')
        temp.write_bytes(raw)
        temp.replace(output/name)
    print(f'Verified {(start & 0xffffff)+len(ambient.EVENTS)} prior events and '
          f'{len(events(ambient.Event))} new map cues in {len(data)} bytes')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--no-mount', action='store_true')
    parser.add_argument('--output',type=Path,default=mixer.OUTPUT)
    parser.add_argument('--gold',type=Path,default=mixer.GOLD/'Sound'/'BigRedSound.bcsar')
    parser.add_argument('--wii',type=Path,default=mixer.WII_SOUND)
    args=parser.parse_args()
    build(not args.no_mount,args.output,args.gold,args.wii)
