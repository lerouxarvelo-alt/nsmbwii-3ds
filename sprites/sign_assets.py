"""Read Wii direction signs, including the individual arrow bone poses."""
from collections import Counter
from hashlib import sha256
from math import sqrt
from pathlib import Path
from struct import unpack_from

if __package__:
    from .rigid_assets import rigid_blob
    from .rider_assets import OBJECT, OUTPUT, load_wii, motion, save, w
else:
    from rigid_assets import rigid_blob
    from rider_assets import OBJECT, OUTPUT, load_wii, motion, save, w
import wii

NAME = 'kanban_yajirushi'
SOURCE = 'fb406410e035fbe92740c3295db9ecf0988237145efa329e4d9d4d29920dd5a6'


def locations():
    for name,area,blocks,_ in wii.iter_areas():
        world,stage=map(int,name.split('-'))
        for record in wii.rows(blocks[7],16,b'\xff'*4):
            actor,x,y,data,zone=unpack_from('>3H2xIB',record)
            if actor!=310:
                continue
            if data&~0x17:
                raise ValueError("Unknown direction-sign settings")
            # The course stores the upper left of a tile. The Wii spawn
            # offset is (+8,-16) and the sign root is the foot of the post.
            yield (world*256+stage,area-1,zone,x+8,y+16,data)


def geometry():
    archive=(OBJECT/(NAME+'.arc')).read_bytes()
    if sha256(archive).hexdigest()!=SOURCE:
        raise ValueError('Unexpected Wii USA Rev 2 Object/'+NAME+'.arc')
    raw=next(data for data in load_wii(archive).values() if data[:4]==b'bres')
    w.load(raw)
    # The texture, animation and model have the same name. Access them
    # by resource group so the last BRRES entry cannot mask the others.
    groups={g.split('(')[0]:p for g,n,p in w.brres(raw) if n==NAME}
    w.idx[NAME]=groups['Textures']
    texture=w.cmpr(NAME)
    clip=motion.Clip(raw[groups['AnmChr']:],player=False)
    if clip.end!=8 or set(clip.bones)!={'kanban','yajirushi'}:
        raise ValueError("Wrong sign rig")
    model=groups['3DModels']
    parts=[w.vertices(model,i) for i in range(2)]
    for frame in range(8):
        vertices,faces=[],[]
        for (source,triangles),bone in zip(parts,('kanban','yajirushi')):
            pose=clip.at(bone,frame)
            basis=motion.matrix(motion.quaternion(pose[3:6]))
            offset=len(vertices)
            for _,p,n,color,uv in source:
                rotated=motion.vector(basis,[p[i]*pose[i] for i in range(3)])
                pos=tuple(rotated[i]+pose[6+i] for i in range(3))
                normal=motion.vector(basis,[n[i]/pose[i] for i in range(3)])
                length=sqrt(sum(v*v for v in normal))
                vertices.append((pos,tuple(v/length for v in normal),uv,color))
            faces.extend((a+offset,c+offset,b+offset) for a,b,c in triangles)
        if len(vertices)!=107 or len(faces)!=71 or abs(min(p[1] for p,*_ in vertices))>.001:
            raise ValueError("Sign bind pose does not meet the ground")
        yield frame,rigid_blob(vertices,faces,texture)[0],len(vertices)


def generate(out=OUTPUT):
    out=Path(out)
    out.mkdir(exist_ok=True,parents=True)
    rows=sorted(locations())
    if not rows:
        raise ValueError("No sign placements")
    starts=Counter(row[:3] for row in rows)
    source=['#pragma once','namespace wii_sign {','static constexpr Art art[]={']
    for frame,data,count in geometry():
        key='WiiArrowPost'+str(frame)
        save(out/(key+'.bcres'),data)
        source.append('    {"%s","Item/%s",%d,%d},' % (key,key,len(data),count))
    source+=['};', 'static constexpr Site sites[]={']
    source.extend('    {'+','.join(map(str,row))+'},' for row in rows)
    source+=['};','constexpr unsigned maxSigns='+str(max(starts.values()))+';',
             '} // namespace wii_sign','']
    save(out/'WiiSignData.hpp','\n'.join(source))
    print('Direction signs',len(rows),'in',len(starts),'zones, max',max(starts.values()))


if __name__=='__main__':
    generate()
