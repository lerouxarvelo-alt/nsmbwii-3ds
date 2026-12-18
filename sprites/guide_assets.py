"""Build static guide meshes from the supplied Wii rail.arc and Pa3_rail layouts.

The Wii emits these in a separate 3D pass. The texture sheet has transparent
control tiles, so drawing it as terrain loses the tracks. Each generated
model contains original indexed faces in a bounded region of one area.
"""
from collections import defaultdict, Counter
from pathlib import Path
import sys

from prop_assets import model_blob, read, save, w, OUTPUT
from rail_shapes import from_layer
import wii

def models():
    table,_=read('rail')
    result={}
    for name,model in table.items():
        raw,indices=w.vertices(model,0)
        ptr,=w.groups(model,1).values()
        sx,sy,sz,rx,ry,rz,dx,dy,dz=w.get(ptr+32,'9f')
        assert abs(rx)+abs(ry)+abs(rz)<.0001
        points=[]
        for bone,(x,y,z),normal,color,uv in raw:
            assert bone==0
            points.append(((dx+x*sx,dy+y*sy,dz+z*sz),normal,uv,color))
        result[name]=(points,[(a,c,b) for a,b,c in indices])
    return result,w.cmpr('white')

def surface(original,pale):
    # Bake the normal lookup into the material. Standard and snowy tracks
    # have different tints. Samples are calibrated against the clean bar
    # under the high pipe in the 7-4 Wii recording.
    def pixel(i,j):
        nx=i/7.5-1
        ny=1-j/7.5
        t=max(-1,min(1,ny-.18*nx))
        mid,shadow,light=((179,204,230),(99,122,161),(250,254,255)) if pale else (
            (197,153,109),(116,73,44),(255,230,196))
        end=light if t>0 else shadow
        return tuple(max(0,min(255,round((start+(stop-start)*abs(t))*v/255)))
                     for start,stop,v in zip(mid,end,original[j][i]))
    return [[pixel(i,j) for i in range(16)]for j in range(16)]

def build_chunk(parts,bodies,tex):
    points=[];faces=[];used={}
    left=min(p.x for p in parts)
    right=max(p.x for p in parts)
    top=min(p.y for p in parts)
    bottom=max(p.y for p in parts)
    cx=(left+right)//2
    cy=(top+bottom)//2
    def add(name,a,b,xs=1,ys=1):
        remap=[]
        verts,idx=bodies[name]
        for (x,y,z),(nx,ny,nz),uv,c in verts:
            # A Wii environment map is replaced by a lookup on the
            # original normals. Retain the separate bands on each joint.
            uv=(.5+nx*.46,.5-ny*.46)
            item=((a+xs*x-cx,cy-b+ys*y,z),(nx,ny,nz),uv,c)
            if item not in used:
                used[item]=len(points);points.append(item)
            remap.append(used[item])
        faces.extend(tuple(remap[i] for i in row) for row in idx)
    for p in parts:
        if p.model=='tama_00':
            (x,y),(a,b)=p.points
            if x==a:add('rail_00',x,max(b,y),1,.5)
            else:add('rail_01',min(x,a),y,.5,1)
        add(p.model,p.x,p.y)
    assert len(points)<65536 and len(faces)>0
    result,_=model_blob(points,faces,tex)
    return result,len(points),cx,cy,(right-left)//2+42,(bottom-top)//2+42

def generate(rom):
    out=rom/'Model'/'Item'
    out.mkdir(parents=True,exist_ok=True)
    data,base=models()
    lines=[]
    counts=Counter()
    sizes=Counter()
    total=0
    for name,area,b,ll in wii.iter_areas():
        if b'Pa3_rail' not in b[0]:continue
        tex=surface(base,b'Pa3_rail_white' in b[0])
        by_region=defaultdict(list)
        for piece in from_layer(ll.get(1,b'\xff\xff')):
            by_region[piece.x//672,piece.y//464].append(piece)
            total+=1
        world,index=map(int,name.split('-'))
        for chunk in sorted(by_region):
            parts=by_region[chunk]
            result,n,x,y,dx,dy=build_chunk(parts,data,tex)
            key='TwinGuide%03d'%len(lines)
            save(out/(key+'.bcres'),result)
            lines.append('    {0x%02x%02x,%d,%d,%d,%d,%d,%d,{"%s","Item/%s",%d,%d}},'%
                  (world,index,area-1,counts[name],x,y,dx,dy,key,key,len(result),n))
            counts[name]+=1;sizes[name]+=len(result)
    if total<3000 or len(counts)<10:raise ValueError('Missing Wii rail course layers')
    save(OUTPUT/'WiiGuideData.hpp','\n'.join(['#pragma once','namespace wii_guide {',
        'static constexpr unsigned capacity='+str(max(counts.values()))+';',
        'static constexpr Chunk tracks[]={',*lines,'};','}'])+'\n')
    print('Track geometry',total,'original parts,',len(lines),'groups,',len(counts),
          'courses, largest',max(sizes.values()),'bytes')

if __name__=='__main__':generate(Path(sys.argv[1]))
