"""Render the castle patrol from the local map ship and its two joint clips."""
from struct import pack
from subprocess import check_output
from zlib import crc32
from mapchips.props import Frames, Part, Sheet, mesh, motion
from host import ROOT, compile_cpp
from patches import rgba_png

SIDE=512
MAGIC=0x31534641  # AFS1
PITCH=23.
ZOOM=.300
CELLS=24
NAME='cobKoopaShip'

def bake(directory):
    ship=Sheet(0)
    ship.archive(NAME)
    model=ship.models[NAME]
    part=Part(model,None,ship.indices)
    renderer=Frames()
    prop=motion.Clip(mesh.data[ship.tracks[NAME]:],player=False)
    if not all(n in prop.bones for n in ('propellerFront','propellerRear','propellerCenter','screwRight','screwLeft')):
        raise ValueError('The castle ship needs all five rotating joints')
    # The body is bilaterally symmetric. Two screw phases share each view
    # angle. Reflection happens at the bow and stern, never across a broadside.
    sheet=bytearray(SIDE*SIDE*4)
    for i in range(CELLS):
        for phase in range(2):
            index=2*i+phase
            u,v=(index%6)*84,(index//6)*64
            packet=renderer.draw(ship,part,model,prop,15*phase,ZOOM,180*i/(CELLS-1),PITCH)
            raw=check_output([str(renderer.exe),'256'],input=packet)
            if len(raw)!=256*256*4*5:
                raise ValueError('Missing ship render')
            used=0
            for j,a in enumerate(raw[3:256*256*4:4]):
                if a<=3:continue
                x,y=j%256-128+42,j//256-128+40
                if not (0<x<83 and 0<y<63):
                    raise ValueError(f'Ship clips at {i} / {phase} / ({x},{y})')
                pos=((v+y)*SIDE+u+x)*4
                for k in range(3):
                    sheet[pos+k]=min(255,6+(328*raw[4*j+k]+128)//256)
                sheet[pos+3]=a
                used+=1
            if used<440:raise ValueError('Incomplete hull pose')
    (directory/'Airship.png').write_bytes(rgba_png(SIDE,SIDE,sheet))
    for offset in range(0,len(sheet),4):
        a=sheet[offset+3]
        if a==0 or a==255:continue
        for k in range(3):
            sheet[offset+k]=(sheet[offset+k]*a+127)//255
    encoder=compile_cpp(ROOT.parent/'select/encode.cpp',ROOT.parent/'tiles/bake.cpp')
    payload=check_output([str(encoder),str(SIDE),str(SIDE),'1'],input=sheet)
    if len(payload)!=SIDE**2:raise ValueError('Invalid airship page')
    (directory/'B1.bin').write_bytes(pack('<4I',MAGIC,1,len(payload),crc32(payload))+payload)
    print(f'W1 castle ship: {2*CELLS} views, {len(payload)} bytes')
