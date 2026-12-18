"""Bake optional map route changes from Wii CHR0, in the same projection as render.py."""
import json
import math
import os
from dataclasses import replace

from sample import BASES, CACHE, CAMERAS, CLOUDS, CLOUD_TOP, clips, frame
from patches import crop, delta, pack
from render import png
from patches import rgba_png

DEST = CACHE / 'routes'
# Each key is a normal (1) or alternate (2) exit in the independently built course graph.
GATES = {
    'RW105W1C0': (5,1),
    'RKinoko1': (6,1), 'RW206W2W0': (6,2), 'RFd01W2C0': (4,2), 'RStair': (5,1),
    'RIce4': (5,2),
    'RFd01W6C0': (5,2), 'RCloud': (24,1),
    'RW7T0W706': (22,2), 'RW706W7C0': (6,1),
    'Rstone': (2,2), 'RW807W8A0': (7,1), 'RW803W8T0': (3,1), 'RW804W805': (4,1),
}
# Form-changing poses, in source frames. Rigid pieces use the full translation curves below.
TICKS = {
    'RW105W1C0': list(range(2,47,2))+[47],
    'RKinoko1': [4,8,12,16,20,24,28,32,36,42,51],
    'RW206W2W0': [4,8,12,16,20,24,28,32,38,44],
    'RFd01W2C0': [5,10,14,18,22,26,32,40,50,62,81],
    'RStair': [30,50,70,101],
    'RIce4': [3,6,9,12,15,18,21,24,27,30,34,38,41],
    'RFd01W6C0': [4,8,12,16,20,24,28,32,38,46,56,71],
}
# Vertical partitions of the final, projected tobiishi meshes, bottom to top.
# Do not move their submerged sections through an adjacent platform.
STONES = {'Rstone': (1,[818,791,763,728,689,652]), 'RW807W8A0': (11,[648,608,561])}
PIERS = {'RW803W8T0': (14,14,(197,720,388,746)), 'RW804W805': (25,5,(242,606,314,632))}


def segment(patch,box):
    """Subset of a patch in absolute screen coordinates, trimmed on transparent edges."""
    x,y,r,b=box
    x=max(x,patch.x)
    y=max(y,patch.y)
    r=min(r,patch.x+patch.w)
    b=min(b,patch.y+patch.h)
    if x>=r or y>=b:
        raise ValueError('Projected route moved outside its expected bounds')
    rgba=b''.join(patch.rgba[4*((j-patch.y)*patch.w+x-patch.x):
                            4*((j-patch.y)*patch.w+r-patch.x)] for j in range(y,b))
    out=crop(rgba,r-x,b-y)
    if not out:
        raise ValueError('Empty projected route segment')
    return replace(out,x=x+out.x,y=y+out.y)


class World:
    def __init__(self,world,render=frame,plate=None):
        self.world=world
        self.camera=CAMERAS[world]
        self.render=render
        self.base=render(world,plate=plate) if plate is not None and render is frame else render(world)
        self.patches={}
        self.ends=set()
        self.tracks=[]

    def track(self,name,clip,part=''):
        stage,gate=GATES[name]
        data=[]
        self.tracks.append(dict(clip=name,part=part,stage=stage,gate=gate,duration=clip.end,poses=data))
        return data

    def put(self,track,time,key,patch,final=True,dx=0,dy=0,left=0,width=None,height=None):
        """Record the visible portion of a texture at a source tick."""
        width=patch.w if width is None else width
        height=patch.h if height is None else height
        if not width or not height:
            return
        self.patches[key]=patch
        if final:
            self.ends.add(key)
        pos=(key,patch.x+dx+left,patch.y+dy,width,height,left)
        if not track or pos!=track[-1][1]:
            track.append((time,pos))

    def changed(self,name,tick):
        alt=self.render(self.world,{name:tick})
        return delta(self.base,alt,self.camera.width,self.camera.height)

    def grow(self,name,clip):
        track=self.track(name,clip)
        if TICKS[name][-1]!=clip.end:
            raise ValueError('Unexpected CHR0 duration: '+name)
        for tick in TICKS[name]:
            patch=self.changed(name,tick)
            if patch:
                # In W2 an animated cast shadow can extend over the other, independently
                # growing orange route. Keep the red route to its own side of the fork.
                if name=='RKinoko1':
                    patch=segment(patch,(285,285,342,442))
                self.put(track,tick,(name,tick),patch,tick==clip.end)

    def cloud(self,name,clip,bone,patch):
        track=self.track(name,clip,bone)
        end=self.camera.point(clip.at(bone,clip.end)[6:])
        for t in range(clip.end+1):
            x,y=self.camera.point(clip.at(bone,t)[6:])
            self.put(track,t,bone,patch,dx=round(x-end[0]),dy=round(y-end[1]))

    def stones(self,name,clip):
        full=self.changed(name,clip.end)
        first,edges=STONES[name]
        projection=self.camera.scale*math.cos(math.radians(self.camera.degrees))
        for j,(bottom,top) in enumerate(zip(edges,edges[1:])):
            bone='tobiishi%02d'%(first+j)
            patch=segment(full,(0,top,self.camera.width,bottom))
            track=self.track(name,clip,bone)
            y=clip.at(bone,clip.end)[7]
            for t in range(clip.end+1):
                dy=max(0,round((y-clip.at(bone,t)[7])*projection))
                if dy<patch.h:
                    self.put(track,t,bone,patch,dy=dy,height=patch.h-dy)

    def pier(self,name,clip):
        first,count,box=PIERS[name]
        patch=segment(self.changed(name,clip.end),box)
        track=self.track(name,clip)
        # Nested 40-unit segments extend sequentially. Their accumulated
        # local translation gives the position of the leading edge of the pier.
        def position(t):
            return sum(clip.at('sanbashi%02d'%(first-j),t)[6] for j in range(count))
        x0=position(0)
        distance=position(clip.end)-x0
        for t in range(clip.end+1):
            visible=round(patch.w*(position(t)-x0)/distance)
            self.put(track,t,name,patch,left=patch.w-visible if distance<0 else 0,width=visible)

    def sample(self):
        for name in BASES[self.world][1]:
            clip=clips(self.world)[name]
            if self.world==7:
                for cloud in CLOUDS[:1] if name=='RW7T0W706' else CLOUDS[1:]:
                    rgba=self.render(self.world,only_cloud=cloud)
                    p=crop(rgba,self.camera.width,self.camera.height,10)
                    if p.y<1:
                        raise ValueError('Raised cloud is still clipped')
                    self.cloud(name,clip,cloud[6:],replace(p,y=p.y-CLOUD_TOP))
            elif name=='RCloud':
                self.cloud(name,clip,'CloudLarge',self.changed(name,clip.end))
            elif name in STONES:
                self.stones(name,clip)
            elif name in PIERS:
                self.pier(name,clip)
            else:
                self.grow(name,clip)

    def bake(self,dest,compact=False):
        cam=self.camera
        w=self.world
        W=256
        H=256 if w==1 or w in (2,6) and not compact else 128
        placements,pixels,scale,end_scale=pack(W,H,self.patches,self.ends)
        tracks=[]
        for entry in self.tracks:
            poses=[]
            for time,(key,x,y,width,height,left) in entry['poses']:
                p=self.patches[key]
                u,v,uw,vh=placements[key]
                du=round(uw*left/p.w)
                sw=max(1,min(uw-du,round(uw*width/p.w)))
                sh=max(1,round(vh*height/p.h))
                poses.append([time,x,y,width,height,u+du,v,sw,sh])
            if not poses:
                raise ValueError('No poses for '+entry['clip'])
            tracks.append(dict(entry,poses=poses))
        print('W%d %d tracks, %d texture crops, %d source poses, scale %.2f (final %.2f)'%
              (w,len(tracks),len(placements),sum(len(t['poses']) for t in tracks),scale,end_scale))
        png(dest/f'Base{w}.png',cam.width,cam.height,self.base)
        (dest/f'Atlas{w}.png').write_bytes(rgba_png(W,H,pixels))
        return dict(width=cam.width,height=cam.height,sheet=[W,H],tracks=tracks)


def rows(name,typ,data):
    text=['static constexpr %s %s[] = {'%(typ,name)]
    for row in data:
        text.append('    {'+','.join(map(str,row))+'},')
    return text+['};']


def tables(worlds):
    """Emit fixed-width integer records only. The in-game path uses no heap or floating point."""
    scenes=[(0,0,0,0)]
    tracks=[]
    poses=[]
    for w in range(1,10):
        if str(w) not in worlds:
            scenes.append((0,0,0,0))
            continue
        scene=worlds[str(w)]
        scenes.append((len(tracks),len(scene['tracks']),*scene['sheet']))
        for t in scene['tracks']:
            tracks.append((len(poses),len(t['poses']),t['duration'],t['stage'],t['gate']))
            for pose in t['poses']:
                if any(not 0<=n<=255 for n in pose[3:]):
                    raise ValueError('Route pose exceeds packed field width')
                poses.append(pose)
    # World 1 has independent, mask-driven branches as well as a CHR0.
    roads=[]
    if 'roads' in worlds.get('1',{}):
        detail=worlds['1']['roads']
        roads.extend(rows('roads','Road',detail['paths']))
        roads.extend(rows('stops','Spot',detail['stops']+detail.get('lit',[])))
        roads.extend(rows('castle','Spot',[detail['peach']+[0,0]]))
        if os.environ.get('TWIN_GRASSLAND')=='1':
            from grassland import Island
            from grassland import motion_art, gates
            roads.append(f'static constexpr int towerLift={Island.tower_lift}, castleLift={Island.castle_lift};')
            roads.extend(motion_art.tables(worlds['1']['rhythm'],rows))
            roads.extend(gates.tables(worlds['1']['gates'],rows))
    return '\n'.join(['// Generated from local map resources. Rebuild together with the route atlases.']
                    +rows('maps','Map',scenes)+rows('tracks','Track',tracks)
                    +rows('poses','Pose',poses)+roads+[''])


def build(dest=DEST,render=frame,compact=False):
    dest.mkdir(parents=True,exist_ok=True)
    worlds={}
    for w in BASES:
        world=World(w,render,dest/f'Base{w}')
        world.sample()
        worlds[str(w)]=world.bake(dest,compact)
    from roads import bake
    worlds['1']['roads']=bake(dest)
    if os.environ.get('TWIN_GRASSLAND')=='1':
        from grassland import motion_art, gates
        worlds['1']['rhythm']=motion_art.bake(dest)
        worlds['1']['gates']=gates.bake(dest)
        from grassland import airship, lookout
        airship.bake(dest)
        lookout.bake(dest)
    manifest=dict(mapProps=os.environ.get('TWIN_MAP_PROPS')=='1',worlds=worlds)
    (dest/'routes.json').write_text(json.dumps(manifest,separators=(',',':'))+'\n')
    (dest/'RouteData.inc').write_text(tables(worlds))


if __name__=='__main__':
    build(compact=os.environ.get('TWIN_ROUTE_COMPACT')=='1')
