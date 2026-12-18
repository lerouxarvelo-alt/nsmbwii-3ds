"""Pose the red guest with the local Wii talking, jumping and distress tracks."""
from struct import pack
import subprocess

from events import Sheet
from host import ROOT,compile_cpp
from maps import mesh
from model import multiply
from patches import crop,rgba_png
from player.atlas import Part, read, rotation, skeleton
import motion

POSES = (
    [('run',t,51) for t in (1,16,31,46)] +
    [('KB_demo_talk',t,32) for t in (0,9)] +
    [('KB_trs_jump',t,23) for t in (9,20)] +
    [('KB_busy_wait',t,14) for t in range(0,51,7)]
)


def clips(arc,bank):
    for g,n,p in read(arc):
        if g.startswith('AnmChr') and any(key==n for key,_,_ in POSES):
            bank[n]=motion.Clip(mesh.data[p:],player=False)


def guest(out):
    bank={}
    clips('K_rcha',bank)
    clips('P_rcha',bank)
    sheet=Sheet(0)
    sheet.archive('MG_kinopio')
    bank['KB_trs_jump']=motion.Clip(mesh.data[sheet.tracks['KB_trs_jump']:],player=False)
    body=Part(sheet.models['KDB_model'],None,sheet.indices)
    head=Part(sheet.models['KDH_model'],None,sheet.indices)
    hat,_=skeleton(head.model,None,0)
    jump=bank['KB_trs_jump']
    root=jump.at('skl_root',0)[7]
    arc=[round(.68*(jump.at('skl_root',k)[7]-root)) for k in range(jump.end+1)]
    if len(POSES)!=16 or len(arc)!=30:
        raise ValueError('Unexpected guest animation lengths')
    for n,(key,t,yaw) in enumerate(POSES):
        rig,nodes=skeleton(body.model,bank[key],t,key=='run')
        cam=pack('<4f',.68,n%4*64+32,n//4*64+52,10.)
        view=rotation(yaw)
        sheet.layers.extend(body.draw(view,rig,cam))
        sheet.layers.extend(head.draw(multiply(view,nodes['face_1']),hat,cam))
    tex=sheet.scene.tex
    source=pack('<II',len(tex),len(sheet.layers))+b''.join(tex.values())+b''.join(sheet.layers)
    exe=compile_cpp(ROOT/'player'/'walker.cpp',ROOT/'raster.cpp',ROOT/'player'/'effects.hpp')
    pixels=subprocess.check_output([str(exe)],input=source)[:256*256*4]
    atlas=bytearray(128*128*4)
    for n in range(16):
        rows=(4*((n//4*64+j)*256+n%4*64) for j in range(64))
        p=crop(b''.join(pixels[i:i+256] for i in rows),64,64)
        if not p or max(p.w,p.h)>28 or min(p.x,p.y)<1 or p.y+p.h>=64:
            raise ValueError(f'Guest pose {n} lies outside its cell')
        dx=(32-p.w)//2 if n<8 else p.x-16
        if not 1<=dx<=31-p.w:
            raise ValueError('Wriggle pose outside the sprite cell')
        for j in range(p.h):
            i=4*((n//4*32+28-p.h+j)*128+n%4*32+dx)
            atlas[i:i+4*p.w]=p.rgba[j*4*p.w:(j+1)*4*p.w]
    (out/'Guest.png').write_bytes(rgba_png(128,128,atlas))
    return arc
