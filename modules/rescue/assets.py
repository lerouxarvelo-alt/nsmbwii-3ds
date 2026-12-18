"""Build the optional enemy-course collectibles, chest, NPC and prize from a local game."""
from pathlib import Path
from struct import unpack_from
import os,sys

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'sprites'))
from rider_assets import OBJECT,load_wii,w,motion,Rig,model_blob,transform,compact,csv,save
from wii import iter_areas,rows
import gold,extras
ROOT_OUT=Path(os.environ['NSMB_DUAL_OUT'])
OUT=ROOT_OUT/'rescue'

def locations(text):
    count=0
    for name,area,blocks,_ in iter_areas():
        world,stage=map(int,name.split('-'))
        if not (1<=world<=8 and 33<=stage<=35 and area==1):continue
        positions={203:[],185:[]}
        for off in range(0,len(blocks[7])-15,16):
            actor,x,y=unpack_from('>3H',blocks[7],off)
            if actor in positions:positions[actor].append((x+8,y+(8 if actor==185 else 16)))
        if len(positions[203])!=1 or len(positions[185])!=8:
            raise ValueError('Unexpected chest and balloon layout in '+name)
        text.append('    {0x%04x,{%s},{%s}},'%(world*256+stage,csv(positions[203][0]),
                    ','.join('{'+csv(p)+'}' for p in positions[185])))
        count+=1
        # The independent courses preset uses a red ring. Remove only those
        # nine proxies when our game logic owns the collectibles.
        d=gold.load_gold(ROOT_OUT/'course'/(name+'.sarc'))
        b=gold.blocks(d['course/course1.bin'])
        recs=list(rows(b[7],24,extras.FF))
        filtered=[r for r in recs if unpack_from('<H',r)[0] not in (61,205)]
        if len(recs)-len(filtered)!=9:raise ValueError('Expected nine proxy actors in '+name)
        extras.actors(b,filtered)
        d['course/course1.bin']=gold.rebuild(b)
        save(OUT/('W'+name+'.sarc'),gold.sarc(d))
    if count!=24:raise ValueError('Expected 24 ambushes')

def load(name):
    raw=load_wii(OBJECT/(name+'.arc'))
    b=next(v for k,v in raw.items() if v[:4]==b'bres')
    w.load(b)
    m={n:k for g,n,k in w.brres(b) if g.startswith('3DModels')}
    clips={n:motion.Clip(b[k:],player=False) for g,n,k in w.brres(b) if g.startswith('AnmChr')}
    return m,clips

def skeleton(model):
    rig=Rig.__new__(Rig)
    rig.joints=[]
    for name,p in w.groups(model,1).items():
        j=w.u(w.data,p+16)
        q=w.s(w.data,p+92)
        parent=w.u(w.data,p+q+16) if q else None
        rig.joints.append((name,j,parent,w.u(w.data,p+20),w.get(p+32,'9f'),w.get(p+112,'12f')))
    return rig

def track(clip,names):
    return [[clip.at(n,t) for n in names] for t in range(clip.end+1)]
def image_of(name):
    p=w.idx[name]
    fmt=w.get(p+28,'HHI')[2]
    return w.rgb5a3(name) if fmt==5 else w.cmpr(name)

def record(text,key,verts,faces,tex):
    data,offset=model_blob(verts,faces,tex)
    save(OUT/(key+'.bcres'),data)
    text.append(f'static constexpr Asset {key}={{"{key}","Item/{key}",{len(data)},{len(verts)},{offset}}};')
    return offset

def single(text,key,model,poly,texture,uv_clamp=True):
    verts,tri=w.vertices(model,poly)
    stream=[]
    for _,p,n,c,uv in verts:
        uv=tuple(min(.995,max(.005,1-abs((v%2)-1) if uv_clamp else v))for v in uv)
        stream.append((p,n,uv,c))
    record(text,key,stream,[(a,c,b)for a,b,c in tri],texture)
def matrices(text,name,rig,clip,bones):
    text.append('static constexpr short '+name+'[]['+str(len(bones))+'][12]={')
    for j in range(clip.end+1):
        pose=rig.at(clip,j)
        text.append('  {'+','.join('{'+csv(compact(pose[k]))+'}'for k in bones)+'},')
    text.append('};')

def balloon(text):
    models,clips=load('kinopio_balloon')
    m=models['kinopio_balloon']
    tex=image_of('kinopio_mark.0')
    # The retail shader blends a decal over the balloon body. Flatten the
    # transparent border into cyan for Gold's opaque single-texture item.
    t=w.idx['kinopio_mark.0']
    raw=t+w.u(w.data,t+16)
    for v in range(64):
        for u in range(64):
            idx=(v//4*16+u//4)*16+v%4*4+u%4
            c=w.H(w.data,raw+idx*2)
            alpha=7 if c&0x8000 else c>>12
            bg=(65,181,248)
            tex[v][u]=tuple((a*alpha+b*(7-alpha))//7 for a,b in zip(tex[v][u],bg))
    single(text,'RescueOrb',m,0,tex,False)
    matrices(text,'bob',skeleton(m),clips['wait'],[0])
def chest(text):
    models,clips=load('treasure_box')
    m=models['treasure_box']
    tex=image_of('treasure_box')
    single(text,'RescueBox',m,0,tex)
    single(text,'RescueTop',m,1,tex)
    for n in ('open','shake'):matrices(text,'lid'+n.title(),skeleton(m),clips[n],[0,1])
    models,_=load('I_kinoko')
    single(text,'RescuePrize',models['I_kinoko'],0,image_of('I_kinoko.0'))
def guest(text):
    models,clips=load('MG_kinopio')
    body=models['KDB_model']
    head=models['KDH_model']
    joints=skeleton(body)
    bones=[*range(10),15]
    start=joints.at(clips['KB_trs_open'],40)
    texture=[[(255,255,255)]*256 for _ in range(128)]
    mesh=[];tris=[]
    text.append('static constexpr Vertex bind[]={')
    for model,poly,key,dx,dy in ((body,0,'player_body',0,0),(head,0,'player_head',128,0),(head,1,'player_eye.0',128,64)):
        page=w.cmpr(key)
        size=len(page)
        for j,line in enumerate(page):texture[j+dy][dx:dx+size]=line
        v,t=w.vertices(model,poly)
        base=len(mesh)
        for bone,p,n,col,(u,v) in v:
            if model==head:bone=15
            matrix=start[bone]
            uv=((dx+u*size)/256,(dy+v*size)/128)
            mesh.append((transform(matrix,p),transform(matrix,n,False),uv,col))
            text.append('    {'+csv([*(round(k*1024)for k in p+n),bones.index(bone)])+'},')
        tris.extend((a+base,c+base,b+base) for a,b,c in t)
    text.append('};')
    record(text,'RescueToad',mesh,tris,texture)
    matrices(text,'toadOpen',joints,clips['KB_trs_open'],bones)
    matrices(text,'toadHop',joints,clips['KB_trs_jump'],bones)
def generate():
    OUT.mkdir(parents=True,exist_ok=True)
    text=['#pragma once','static constexpr Arena rooms[]={']
    locations(text)
    text.append('};')
    balloon(text)
    chest(text)
    guest(text)
    save(OUT/'RescueData.hpp','\n'.join(text)+'\n')
    print('Converted 24 enemy rooms, 192 balloons, five models and five animation tracks.')
if __name__=='__main__':generate()
