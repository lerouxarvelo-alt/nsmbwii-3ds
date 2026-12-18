"""Extract the World 5 bramble layouts and sample their 90-tick Wii transitions."""
import csv
import json
import math
import subprocess
import sys
from collections import deque
from pathlib import Path

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/'routes'))
from sample import CAMERAS, CACHE, ROOT, Scene, compile_cpp, load, mesh, motion, pose, trs
from maps import routes
from model import Model, ID
from patches import crop, pack, rgba_png
from route_art import rows

DEST=CACHE/'vines'
SEQUENCES=('AB','AC','BC','CA','CB')
STATES='ABC'
CAMERA=CAMERAS[5]
ANGLES=12
CENTER=25
STRIDE=46


def resource():
    items=load('CS_W5')
    offsets={n:o for group,n,o in items if group.startswith('3D')}
    model=Model(offsets['CS_W5_Ibara'])
    bank={n[-2:]:motion.Clip(mesh.data[o:],player=False)
          for g,n,o in items if g.startswith('AnmChr') and n.startswith('CS_W5_Ibara_')}
    if set(bank)!=set(SEQUENCES) or any(clip.end!=90 for clip in bank.values()):
        raise ValueError('Unexpected World 5 animation set')
    return model,bank


def branches(model):
    result=[]
    for mid,poly,bone,translucent in model.calls():
        if translucent:
            continue
        name=model.group[1][bone][0]
        material=model.material(mid)[0]
        if not material.startswith('mtIbara_'):
            raise ValueError(material)
        states=material.split('_')[-1]
        result.append((name,states))
    if len(result)!=22:
        raise ValueError('Unexpected bramble mesh count')
    return result


class VineScene(Scene):
    """Draw each posed vine at a known atlas position using the main map renderer."""
    def __init__(self,angle):
        super().__init__(5,'vines')
        self.angle=angle

    def pose(self,name,offset,items):
        model,bank=resource()
        clip=bank['AB']
        pose(model,clip,lambda b:True,0)
        lookup={bone:i for i,(bone,_) in model.bones.items()}
        for i,(bone,states) in enumerate(branches(model)):
            vals=list(clip.at(bone,0))
            vals[3]=self.angle
            vals[6:]=((CENTER+i*STRIDE-CAMERA.originX)/CAMERA.scale,
                      (CAMERA.originY-64)/(CAMERA.scale*math.cos(math.radians(CAMERA.degrees))),0.)
            model.bones[lookup[bone]]=bone,trs(vals)
        calls=[c for c in model.calls() if not c[3]]
        model.calls=lambda:iter(calls)
        return model

    def add_model(self,model,arc,camera,outer=ID):
        if arc=='CS_W5':
            super().add_model(model,arc,camera,outer)


def panels():
    model,bank=resource()
    vines=branches(model)
    sprites={}
    exe=compile_cpp(ROOT/'routes'/'cloud.cpp',ROOT/'raster.cpp')
    for angle in range(ANGLES):
        scene=VineScene(angle*360/ANGLES)
        raw=subprocess.check_output([str(exe),str(scene.run())])
        if len(raw)!=CAMERA.width*CAMERA.height*4:
            raise ValueError('Incorrect overlay size')
        for i,(bone,states) in enumerate(vines):
            start=CENTER+i*STRIDE-STRIDE//2
            rgb=b''.join(raw[4*(start+y*CAMERA.width):4*(start+STRIDE+y*CAMERA.width)]
                         for y in range(32,96))
            patch=crop(rgb,STRIDE,64,12)
            if not patch or patch.x==0 or patch.x+patch.w==STRIDE:
                raise ValueError('Bramble geometry no longer fits the sample grid')
            sprites[i,angle]=patch
    return sprites


def map_links():
    """Read the campaign link order and find a valid Wii path per vine state."""
    sys.path.insert(0,str(ROOT.parent/'select'))
    from routes import graph, suffix, Land
    nodes,links,_,_=graph(5)
    level=Land(5)
    names={stage:('W5'+suffix[stage] if stage else 'W5S0') for stage,x,y in nodes}
    stops=set(names.values())
    rows5=csv.reader(routes()['W5/routeW5.csv'].decode('shift_jis').splitlines())
    adjacent={}
    blocked={}
    for row in rows5:
        if not row:continue
        a,b=row[0][1:5],row[0][5:]
        adjacent.setdefault(a,[]).append(b)
        adjacent.setdefault(b,[]).append(a)
        blocked[frozenset((a,b))]=row[2] if len(row)>2 else ''
    def shortest(a,b,state,through=False):
        todo=deque([[a]])
        visited={a}
        while todo:
            path=todo.popleft()
            for nxt in adjacent[path[-1]]:
                edge=frozenset((path[-1],nxt))
                if nxt in visited or state in blocked[edge]:continue
                visited.add(nxt)
                if nxt==b:return path+[nxt]
                if nxt not in stops or through:todo.append(path+[nxt])
        return []
    points=[]
    roads=[]
    saved={}
    for a,b,gate,_ in links:
        routes5=[shortest(names[a],names[b],state) for state in STATES]
        # 5-5 to the third bonus house uses the junction on the ghost-house stop.
        if not any(routes5):
            routes5=[shortest(names[a],names[b],state,True) for state in STATES]
        if not any(routes5):
            raise ValueError('No valid vine state for a campaign link')
        road=dict(source=a,target=b,gate=gate,paths=routes5,lookup=[])
        for state,path in enumerate(routes5):
            key=tuple(path)
            if key not in saved:
                saved[key]=len(points)
                for n in path:
                    points.append([*level.points[n],0])
            road['lookup'].append([saved[key],len(path)])
        roads.append(road)
    return roads,points


def compile_poses(sprites):
    model,bank=resource()
    vines=branches(model)
    labels={}
    shape={}
    for k,p in sprites.items():
        labels.setdefault(p,len(labels))
        shape[k]=labels[p]
    cells={index:patch for patch,index in labels.items()}
    atlas,pixels,scale,_=pack(256,512,cells,set(cells))
    if scale<1 or len(cells)>255:
        raise ValueError('Bramble cells no longer fit the 256 by 512 sheet')
    cuts=[]
    for index,p in cells.items():
        u,v,width,height=atlas[index]
        cuts.append([u,v,p.x-STRIDE//2,p.y-32,width,height])
    matrix={b:m for b,m in model.bones.values()}
    parent=matrix['CS_W5_Ibara'][3::4]
    def center(v):
        return CAMERA.point([a+b for a,b in zip(parent,v[6:])])
    curves={}
    plants=[]
    for i,(name,states) in enumerate(vines):
        mask=sum(1<<STATES.index(s) for s in states)
        fixed=None
        motion_ids=[]
        for pair in SEQUENCES:
            clip=bank[pair]
            a,b=pair[0] in states,pair[1] in states
            v0=clip.at(name,0)
            v1=clip.at(name,90)
            if a or b:
                rest=v0 if a else v1
                x,y=center(rest)
                key=[round(x),round(y),round(rest[3]*ANGLES/360)%ANGLES]
                if fixed:
                    if max(abs(key[j]-fixed[j]) for j in range(2))>1 or key[2]!=fixed[2]:
                        raise ValueError('Inconsistent resting vine transform')
                else:fixed=key
            if a==b:
                motion_ids.append(-1)
                continue
            axis=8 if name.startswith(('N','S')) else 6
            start,end=v0[axis],v1[axis]
            keys=[]
            for tick in range(91):
                value=clip.at(name,tick)
                angle=round(value[3]*ANGLES/360)%ANGLES
                f=min(1.,max(0.,(value[axis]-start)/(end-start)))
                coverage=round((1-f if a else f)*64)
                keys.append((angle,coverage))
            key=tuple(keys)
            curves.setdefault(key,len(curves))
            motion_ids.append(curves[key])
        x,y,rest=fixed
        plants.append(dict(name=name,states=states,mask=mask,x=x,y=y,rest=rest,axis='EWNS'.index(name[0]),
                           cells=[shape[i,j] for j in range(ANGLES)],curves=motion_ids))
    return cuts,list(curves),plants,pixels


def data_files(roads,points,cuts,curves,plants):
    route_rows=[]
    for e in roads:
        route_rows.append([e['source'],e['target'],e['gate'],*[q for pair in e['lookup'] for q in pair]])
    routes_inc=rows('points','Point',points)+['static constexpr Road roads[] = {']
    for r in route_rows:
        routes_inc.append('    {'+','.join(map(str,r[:3]))+',{'+','.join(map(str,r[3:]))+'}},')
    routes_inc+=['};']
    motion_inc=rows('cells','Cell',cuts)
    motion_inc+=rows('keys','Key',[key for curve in curves for key in curve])
    motion_inc+=['static constexpr Plant plants[] = {']
    for p in plants:
        fields=','.join(str(p[n]) for n in ('x','y','rest','mask','axis'))
        cells=','.join(map(str,p['cells']))
        paths=','.join(map(str,p['curves']))
        motion_inc.append('    {'+fields+',{'+cells+'},{'+paths+'}},')
    motion_inc+=['};']
    return '\n'.join(routes_inc+['']),'\n'.join(motion_inc+[''])


def build():
    DEST.mkdir(parents=True,exist_ok=True)
    roads,points=map_links()
    cuts,curves,plants,pixels=compile_poses(panels())
    geometry,motion_data=data_files(roads,points,cuts,curves,plants)
    (DEST/'VinePaths.inc').write_text(geometry)
    (DEST/'VineData.inc').write_text(motion_data)
    (DEST/'Atlas.png').write_bytes(rgba_png(256,512,pixels))
    (DEST/'vines.json').write_text(json.dumps(dict(roads=roads,points=points,cells=cuts,curves=curves,
                                                    plants=plants,sequences=SEQUENCES),separators=(',',':'))+'\n')
    print(f'World 5 rendered {len(plants)} vines, {len(cuts)} cells, {len(curves)} curves and {len(roads)} routes')


if __name__=='__main__':
    build()
