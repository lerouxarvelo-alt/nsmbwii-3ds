"""Translate the supplied POW and Player Block resources.

The five Wii model parts use all original MDL0 faces, TEX0 surfaces and
per-vertex colours. Only the container, vertex layout and material bindings
use the Gold format. The two CHR0 clips are sampled in their native ticks.
"""
from pathlib import Path
from struct import unpack_from
import os
import sys
from rider_assets import OBJECT, OUTPUT, load_wii, model_blob, save, w, clips
import wii

def read(file):
    raw,=(v for v in load_wii(OBJECT/(file+'.arc')).values() if v[:4]==b'bres')
    w.load(raw)
    # The PAT0 and MDL0 for remo_block share the same name.
    return {n:p for _,n,p in w.brres(raw) if raw[p:p+4]==b'MDL0'},clips(raw)

def rgb565(name):
    tex=w.idx[name]
    width,height,fmt=w.get(tex+28,'HHI')
    assert fmt==4
    pos=tex+w.u(w.data,tex+16)
    def pixel(x,y):
        a=w.H(w.data,pos+2*((y//4*(width//4)+x//4)*16+y%4*4+x%4))
        return (round((a>>11)*255/31),round((a>>5&63)*255/63),round((a&31)*255/31))
    return [[pixel(x,y) for x in range(width)] for y in range(height)]

def section(model,polys,tex,key,face=0,axis=False,joint=None):
    verts=[];faces=[]
    for p in polys:
        vertices,indices=w.vertices(model,p)
        start=len(verts)
        if joint is not None:
            chosen=[j for j,v in enumerate(vertices) if v[0]==joint]
            rev={j:i for i,j in enumerate(chosen)}
            if any(len({vertices[j][0] for j in tri})!=1 for tri in indices):
                raise ValueError("Expected rigid groups on player block")
            vertices=[vertices[i] for i in chosen]
            indices=[tuple(rev[j] for j in tri) for tri in indices if tri[0] in rev]
        for bone,(x,y,z),(a,b,c),color,(s,t) in vertices:
            if axis:
                # Convert the Wii local X-forward basis to Z-forward.
                x,z=-z,x
                a,c=-c,a
                if bone and face:z+=face
            verts.append(((x,y,z),(a,b,c),(s,t),color))
        faces.extend((start+a,start+c,start+b) for a,b,c in indices)
    assert verts and faces and max(max(row)for row in faces)<len(verts)
    data,_=model_blob(verts,faces,tex)
    save(OUTPUT/(key+'.bcres'),data)
    print(key,len(verts),'vertices,',len(faces),'triangles',len(data),'bytes')
    return '    {"%s","Item/%s",%d,%d},'%(key,key,len(data),len(verts))

def placements():
    results=[]
    for arc in sorted(wii.levels()):
        world,stage=map(int,arc.stem.split('-'))
        for path,raw in sorted(load_wii(arc).items()):
            if path not in ('course/course1.bin','course/course2.bin','course/course3.bin','course/course4.bin'):continue
            area=int(path[-5])
            for row in wii.rows(wii.blocks(raw)[7],16,b'\xff'*4):
                kind,x,y=unpack_from('>3H',row)
                if kind!=386:continue
                results.append('    {0x%02x%02x,%d,%d,%d,%d},'%(world,stage,area-1,row[12],x,y))
    if len(results)!=31:raise ValueError('POW source data changed')
    return results

def generate(mode,rom):
    OUTPUT.mkdir(parents=True,exist_ok=True)
    parts=[]
    if mode=='pow':
        models,seq=read('block_pow')
        parts.append(section(models['block_pow'],[0],w.rgb5a3('block_pow_all'),'TwinPow'))
        anim=seq['down']
        assert anim.end==19
        transforms=[anim.at('pow_block_model',i)for i in range(anim.end+1)]
        detail=['static constexpr Pulse recoil[]={']+[
            '    {%d,%d},'%(round(row[0]*1024),round(row[7]*1024))for row in transforms]+['};']
        detail+=['static constexpr Place places[]={',*placements(),'};']
        title='Pow'
    elif mode=='tilt':
        models,seq=read('remo_lift_soroban')
        lift=models['remo_lift_soroban']
        parts.append(section(lift,[2],rgb565('remo_lift_soro_wood'),'TwinDeck',axis=True))
        for i in range(3):
            tex=w.rgb5a3('remo_lift_soroban.'+str(i))
            parts.append(section(lift,[1],tex,'TwinRim'+str(i),axis=True))
            parts.append(section(lift,[0],tex,'TwinDial'+str(i),face=0,axis=True))
            tex=w.rgb5a3('remo_lift_soroban_block.'+str(i))
            parts.append(section(models['remo_block'],[0],tex,'TwinButton'+str(i),axis=True,joint=0))
            parts.append(section(models['remo_block'],[0],tex,'TwinEmblem'+str(i),face=0,axis=True,joint=1))
        anim=seq['change_mark_A']
        assert anim.end==10
        values=[round(anim.at('mark',i)[0]*1024)for i in range(11)]
        detail=['static constexpr short grow[]={'+','.join(map(str,values))+'};']
        title='Tilt'
    else:raise ValueError(mode)
    dest=rom/'Model/Item'
    dest.mkdir(parents=True,exist_ok=True)
    for line in parts:
        name=line.split('"')[1]+'.bcres'
        if (dest/name).exists():raise ValueError('Duplicate model '+name)
        save(dest/name,(OUTPUT/name).read_bytes())
    lines=['#pragma once','namespace wii_'+mode+' {',
           'static constexpr campaign_prop::Mesh models[]={',*parts,'};',*detail,'}']
    save(OUTPUT/('Wii'+title+'Data.hpp'),'\n'.join(lines)+'\n')

if __name__=='__main__':generate(sys.argv[1],Path(sys.argv[2]))
