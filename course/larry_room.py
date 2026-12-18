"""Translate the supplied 1-Castle battle room into the Gold Larry donor.

Call apply(parts,out,key) in boss.donor for Wii 01-24, area 2, before the
optional scenery alias. The controller trigger and door entrance remain
Gold-native. The central floor belongs to the five moving Wii blocks.
"""
from struct import pack,unpack_from

import gold
import wii


UNIT='Pa1_shiro_boss1'
SOURCE=(1568,1408,1456,224)
OFFSET=(-131,-68)
FF=b'\xff'*4


def geometry():
    arc=wii.load_wii(wii.STAGE/'01-24.arc')
    blocks=wii.blocks(arc['course/course2.bin'])
    layers=wii.layers(arc,2)
    if (gold.names(blocks[0])!=['Pa0_jyotyu_yougan',UNIT,'',''] or
            unpack_from('>4H',blocks[9])!=SOURCE or set(layers)!={1,2}):
        raise ValueError('Unexpected 1-Castle arena')
    larry=[unpack_from('>HH',r,2) for r in wii.rows(blocks[7],16,FF)
           if unpack_from('>H',r)[0]==192]
    if larry!=[(2560,1408)]:
        raise ValueError('Unexpected OBJ_LARRY controller origin')
    result={}
    for layer,raw in layers.items():
        placed=[]
        for row in wii.rows(raw,10,FF[:2]):
            obj,x,y,width,height=unpack_from('>HhhHH',row)
            x+=OFFSET[0]
            y+=OFFSET[1]
            # The native corridor starts partway down the Wii corridor.
            # Keep its rear wall in phase by trimming the left margin.
            if x<0:
                width+=x
                x=0
            # The separate after-battle tableau starts beyond Gold's
            # active zone. Its own exit controller is outside this room.
            width=min(width,79-x)
            if width>0:
                placed.append((obj,x,y,width,height))
        result[layer]=placed
    # The source includes an invisible safety floor 32 units under the
    # resting surface. It sits below the lowest point of the moving floor.
    if (1,31,33,22,2) not in result[1]:
        raise ValueError('Missing safety floor')
    return result


def apply(parts,out,key):
    import tilepacks
    units=gold.names(parts[0])
    if units!=['J_Chika','M_Shiro_Boss','',''] or not key.endswith('course2'):
        raise ValueError('Unexpected 1-Castle donor')
    units[1]=tilepacks.NAMES[UNIT]
    actors=[]
    counts={}
    for row in wii.rows(parts[7],24,FF):
        kind,x,y=unpack_from('<3H',row)
        counts[kind]=counts.get(kind,0)+1
        if kind in (253,283):
            continue
        if kind==216:
            x={496:464,816:848}[x]
        if kind==141:
            x,y=744,480
        actors.append(pack('<3H',kind,x,y)+row[6:])
    if counts!={30:1,141:1,216:2,253:3,283:4}:
        raise ValueError('Unexpected Larry controllers')
    parts[0]=gold.encode_names(units)
    parts[7]=b''.join(actors)+FF
    parts[8]=b''.join(pack('<H2x',k) for k in (30,141,216))
    for layer,objects in geometry().items():
        out[key+f'_bgdatL{layer}.bin']=b''.join(pack('<5H6x',*r) for r in objects)+FF[:2]
