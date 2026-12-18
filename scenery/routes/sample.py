"""Apply Wii CHR0 poses to individual route branches of an assembled world."""
from dataclasses import replace
from functools import lru_cache
from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from host import CACHE, ROOT, compile_cpp
from maps import mesh, get, s, u, load
from projection import CAMERAS
from model import multiply, ID
from pose import trs
from applyanim import TRACKS
from render import Scene, raster, render_plate
import motion

BASES = {
    1: ('CS_W1', ('RW105W1C0',)),
    2: ('CS_W2a', ('RKinoko1', 'RW206W2W0', 'RFd01W2C0', 'RStair')),
    3: ('CS_W3b', ('RIce4',)),
    6: ('CS_W6a', ('RFd01W6C0', 'RCloud')),
    7: ('CS_W7', ('RW7T0W706', 'RW706W7C0')),
    8: ('CS_W8', ('Rstone', 'RW807W8A0', 'RW803W8T0', 'RW804W805')),
}
CLOUD_TOP = 56
CLOUDS = ('CS_W7_MoveCloud01','CS_W7_MoveCloud02','CS_W7_MoveCloud03')


@lru_cache(maxsize=1)
def clips(world):
    saved = getattr(mesh,"data",b"")
    items = load('CS_W%d' % world)
    bank = {name:motion.Clip(mesh.data[p:],player=False)
            for group,name,p in items if group.startswith('AnmChr') and name in BASES[world][1]}
    if saved: mesh.load(saved)
    return bank


def pose(model, clip, targets, time, omit=False):
    """Leave transforms on all other route branches, castles and node markers intact."""
    built = {}
    for bone,p in model.group[1]:
        parent = s(mesh.data,p+92)
        selected = bone in clip.bones and targets(bone)
        values = clip.at(bone,time) if selected else get(p+32,'9f')
        mat = trs(values)
        if omit and selected:
            # Move the unrevealed cloud road outside the map and its shadow map.
            mat = mat[:3] + (5000.,) + mat[4:]
        if parent:
            previous, affected = built[p+parent]
            mat = multiply(previous,mat)
            selected = selected or affected
        built[p] = mat,selected
        if selected:
            model.bones[u(mesh.data,p+16)] = bone,mat


class RouteScene(Scene):
    def __init__(self, world, poses=None, only_cloud=None):
        super().__init__(world,'route')
        self.states = poses or {}
        self.only_cloud = only_cloud
        self.open_road = None
        self.clips = clips(world)

    def material(self, name, tex, xlu):
        if self.w == 1:
            from roads import GATES
            if name in GATES and GATES[name] != self.open_road:
                # Only the secret route has a zero-alpha mask in its waiting pose.
                if not self.island or GATES[name]==(3,2):
                    return None
        return super().material(name,tex,xlu)

    def pose(self, name, offset, items):
        model = super().pose(name,offset,items)
        model.region = name
        if name != BASES[self.w][0]:
            return model
        for key,clip in self.clips.items():
            if key not in self.states:
                continue
            select = re.compile(dict(TRACKS[name])[key]).match
            tick = self.states[key]
            pose(model,clip,select,max(tick,0),tick<0)
        return model

    def add_model(self, model, arc, camera, outer=ID):
        region = getattr(model,'region',None)
        if self.only_cloud:
            if region != self.only_cloud:
                return
            # Keep the top of cloud 03 even when its final anchor is above the screen.
            camera = replace(camera,originY=camera.originY+CLOUD_TOP)
        elif region in CLOUDS:
            return
        super().add_model(model,arc,camera,outer)


def frame(world, change=None, only_cloud=None, plate=None):
    # An unopened route is the first source pose. The moving runway and
    # clouds are continuous rigid translations and get their own sprites.
    states = {name:(-1 if name=='RCloud' else 0) for name in BASES[world][1]}
    if only_cloud:
        states = {}
    elif change:
        states.update(change)
    scene = RouteScene(world,states,only_cloud)
    if only_cloud:
        exe = compile_cpp(HERE/'cloud.cpp',ROOT/'raster.cpp')
    else:
        exe = raster()
    if plate is not None:
        if only_cloud:
            raise ValueError('A transparent sprite cannot be used as a map plate')
        return render_plate(scene.run(),CAMERAS[world],plate)
    raw = subprocess.check_output([str(exe),str(scene.run())])
    cam = CAMERAS[world]
    if only_cloud:
        if len(raw)!=cam.width*cam.height*4:
            raise ValueError('Wrong cloud render size')
        return raw
    return raw[:cam.width*cam.height*3]
