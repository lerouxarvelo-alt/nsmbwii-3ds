"""Trim the local map character poses into one native page per outfit.

The last 8 rows remain unused by the GPU. 68 eight-byte placement records
fit there, so the page is still the same 512 KiB, including its UV table.
"""
import os
from pathlib import Path
import subprocess
from struct import pack, pack_into
import sys

ROOT=Path(__file__).resolve().parents[2]
sys.path[:0]=[str(ROOT/'scenery'),str(ROOT/'scenery/routes')]
from host import CACHE,compile_cpp
from patches import arrange,crop,rgba_png
from player.atlas import (FORMS,PREFIX,CLIPS,DIRECTIONS,Part,clips,read,Model,
                          Scene,skeleton,multiply,rotation)

def morton(v):
    return (v&1)+((v&2)<<1)+((v&4)<<2)
def sheet(data):
    # Brighten midtones for the small display. Preserve the actor's
    # transparency, especially at the brim and between fingers.
    lut=[min(15,round(15.65*(k/255)**.77)) for k in range(256)]
    off=[((x//8)*64+morton(x))*2 for x in range(512)]
    out=bytearray(512*512*2)
    for y in range(512):
        row=(y//8*64*64+morton(y)*2)*2
        for x in range(512):
            idx=4*(y*512+x)
            if not data[idx+3]:continue
            r,g,b,a=data[idx:idx+4]
            pack_into('<H',out,row+off[x],(lut[r]<<12)|(lut[g]<<8)|(lut[b]<<4)|((a+8)//17))
    return out

WIDTH,HEIGHT=512,504
COUNT=68
MAGIC=0x32525641
WORLD_ONE=os.getenv('TWIN_WORLD_ONE')=='1'
GRASSLAND=WORLD_ONE and os.getenv('TWIN_GRASSLAND')=='1'


def poses(bank,form):
    idle,walk,jump=(bank[key] for key in (CLIPS[3:] if form=='penguin' else CLIPS[:3]))
    if form!='penguin' and WORLD_ONE:
        # Preserve the Wii jogging stride at the overworld travel speed.
        walk=bank['run']
    # Full 160-frame wait_select. A brief blink falls between the glances.
    for i in range(20):
        yield (145. if GRASSLAND else 0.), idle, i*idle.end/20., 2 if i==9 else 0, 18.*i
    for facing,yaw in DIRECTIONS:
        if GRASSLAND and facing=='right':
            yaw=81.
        for i in range(12):
            yield yaw, walk, i*walk.end/12., 0, 30.*i
        for i,t in enumerate((1.,4.,7.,11.5)):
            yield yaw, jump, t, 3 if i in (1,2) else 0, 40.*i


def motion_bank():
    if not WORLD_ONE:
        return clips()
    from player.atlas import motion,mesh
    entries=read('P_rcha')
    return {n:motion.Clip(mesh.data[p:],player=False) for g,n,p in entries
            if g.startswith('AnmChr') and n in (*CLIPS,'run')}


def sample(actor,form,models,textures,bank,exe):
    prefix=PREFIX.get(form,'')+actor[0]
    ids={name:i for i,(_,name) in enumerate(textures)}
    body=Part(models[prefix+'B_model'],form,ids)
    # The capless hair is an alternate head surface. Drawing both meshes
    # exposes a brown patch through the crown at the raised camera angle.
    omit=('mat_player_hair',) if GRASSLAND else ()
    heads={i:Part(models[prefix+'H_model'],form,
             dict(ids,**{'player_eye.0':ids['player_eye.'+str(i)]}),omit=omit) for i in (0,2,3)}
    update_bones=form=='small' or actor=='Luigi'
    zoom={'small':1.06 if WORLD_ONE else .95, 'propeller':.79, 'penguin':.82}.get(form,.84)
    if actor=='Luigi':zoom*=.965
    pitch=19. if form=='propeller' else (9. if WORLD_ONE else 12.)
    if GRASSLAND:
        # Face into the road and look down slightly, leaving the face,
        # shoulders and near foot readable beside the gold inset.
        pitch=23.
    pivot=37 if form=='small' else 38
    rows=list(poses(bank,form))
    # A 48x48 logical cell includes the entire spinning blade. Work in
    # batches; the host rasterizer returns 1x and 2x from the same sample.
    frames=[]
    if WORLD_ONE:
        from footprints import heel
    command=[str(exe)]+(['portrait'] if WORLD_ONE else [])
    for start in range(0,len(rows),25):
        layers=[]
        cells=[]
        for i,(yaw,clip,time,eye,angle) in enumerate(rows[start:start+25]):
            x,y=8+48*(i%5),8+48*(i//5)
            camera=pack('<4f',zoom,x+24,y+pivot,pitch)
            rig,nodes=skeleton(body.model,clip,time,update_bones,
                               root_height=8.0 if form=='penguin' else 11.06)
            head=heads[eye]
            hat,_=skeleton(head.model,None,0,rotor=angle)
            view=rotation(yaw)
            layers.extend(body.draw(view,rig,camera))
            layers.extend(head.draw(multiply(view,nodes['face_1']),hat,camera))
            cells.append((2*x,2*y))
        packet=pack('<II',len(textures),len(layers))+b''.join(textures.values())+b''.join(layers)
        raw=subprocess.check_output(command,input=packet)[4*256*256:]
        if len(raw)!=512*512*4:
            raise ValueError('Wrong map avatar viewport')
        for left,top in cells:
            rgba=b''.join(raw[(y*512+left)*4:(y*512+left+96)*4] for y in range(top,top+96))
            if WORLD_ONE:
                rgba=heel(rgba,len(frames),pivot)
            mask=crop(rgba,96,96,6)
            if not mask or min(mask.x,mask.y)<1 or max(mask.x+mask.w,mask.y+mask.h)>=96:
                raise ValueError('Map avatar escaped its cell')
            # All anchors are whole map coordinates and all cells are at
            # 2x. Even trims keep the feet fixed between successive poses.
            x,y=mask.x&~1,mask.y&~1
            w,h=((mask.x+mask.w+1)&~1)-x,((mask.y+mask.h+1)&~1)-y
            patch=b''.join(rgba[(j*96+x)*4:(j*96+x+w)*4] for j in range(y,y+h))
            frames.append((x//2-24,y//2-pivot,w,h,patch))
    if len(frames)!=COUNT:
        raise ValueError('Unexpected map pose count')
    return frames


def layout(frames):
    sizes=[(i,w-1,h-1) for i,(_,_,w,h,_) in enumerate(frames)]
    for key in (lambda e:e[2],lambda e:max(e[1:]),lambda e:e[1]*e[2],lambda e:e[1]):
        slots=arrange(WIDTH-1,HEIGHT-1,sorted(sizes,key=key,reverse=True))
        if slots:return slots
    raise ValueError('Avatar poses exceed one native page')


def encode(frames,proof=None):
    slots=layout(frames)
    pixels=bytearray(WIDTH*512*4)
    table=bytearray()
    for i,(dx,dy,w,h,src) in enumerate(frames):
        u,v=slots[i][:2]
        for row in range(h):
            p=4*((v+row)*WIDTH+u)
            pixels[p:p+4*w]=src[4*w*row:4*w*(row+1)]
        table.extend(pack('<HHbbBB',u,v,dx,dy,w,h))
    if proof:proof.write_bytes(rgba_png(WIDTH,512,pixels))
    result=sheet(pixels)
    # One complete tile row at the end. The table is CPU data, not a texture.
    if len(table)>WIDTH*8*2:raise ValueError('UV table overflow')
    offset=WIDTH*HEIGHT*2
    result[offset:offset+len(table)]=table
    return result


def build(proofs=False):
    dest=CACHE/'avatars'
    dest.mkdir(exist_ok=True,parents=True)
    exe=compile_cpp(ROOT/'scenery/player/walker.cpp',ROOT/'scenery/raster.cpp',
                    ROOT/'scenery/player/effects.hpp')
    bank=motion_bank()
    for actor in ('Mario','Luigi'):
        entries=read(actor)
        scene=Scene(0)
        scene.textures(entries,actor)
        models={n:Model(p) for g,n,p in entries if g.startswith('3DModels')}
        for i,form in enumerate(FORMS):
            frames=sample(actor,form,models,scene.tex,bank,exe)
            key=f'{actor[0]}{i}'
            data=encode(frames,dest/(key+'.png') if proofs else None)
            header=pack('<4I',MAGIC,int(actor=='Luigi'),i,len(data))
            (dest/(key+'.bin')).write_bytes(header+data)
            print(actor,form,len(frames),'map poses',len(data),'bytes',flush=True)


if __name__=='__main__':
    build('--proofs' in sys.argv)
