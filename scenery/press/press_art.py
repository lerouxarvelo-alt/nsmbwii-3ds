"""Bake the World 3 switch model, its moving course stop and red/wireframe materials."""
import json
import subprocess
import sys
from pathlib import Path

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/'routes'))
from sample import CACHE, ROOT, Scene, get, mesh, load, motion, pose, raster, trs, u
from maps import group
from model import ID, Model, multiply
from projection import W3B
from render import png

DEST=CACHE/'press'


def chr_bank(items):
    return {name:motion.Clip(mesh.data[pos:],player=False) for g,name,pos in items
            if g.startswith('AnmChr') and name in ('cobHatenaSwitch','SwitchOn','SwitchOff','W304')}


def visibility(items,action,tick):
    offset=next(p for g,k,p in items if g.startswith('AnmClr') and k==action)
    frame=min(tick,get(offset+32,'H')[0])
    channels={}
    for material,ptr,_ in group(mesh.data,offset+u(mesh.data,offset+16)):
        if u(mesh.data,ptr+8)!=0xffffff00:
            raise ValueError('Unexpected switch alpha channel')
        keys=ptr+12+u(mesh.data,ptr+12)
        channels[material]=mesh.data[keys+4*frame+3]
    return channels


class PressScene(Scene):
    def __init__(self,mode='On',tick=0,button=None):
        super().__init__(3,'press')
        self.mode=mode
        self.tick=tick
        self.button=button
        self.alpha={}

    def pose(self,name,offset,items):
        obj=super().pose(name,offset,items)
        if name!='CS_W3b':
            return obj
        bank=chr_bank(items)
        action='Switch'+self.mode
        self.alpha=visibility(items,action,self.tick)
        pose(obj,bank[action],lambda b:b.startswith(self.mode),self.tick)
        pose(obj,bank['W304'],lambda b:b in ('W304','shadow'),self.tick)
        self.anchor=next(m for b,m in obj.bones.values() if b=='Fs00')
        opacity={poly:self.alpha.get(obj.material(mid)[0],255) for mid,poly,bone,tr in obj.calls()}
        original=obj.transformed
        def transformed(poly,outer=ID):
            verts,tris=original(poly,outer)
            a=opacity[poly]
            if a<255:
                verts=[(pos,nrm,(*color[:3],round(color[3]*a/255)),uv,uv1)
                       for pos,nrm,color,uv,uv1 in verts]
            return verts,tris
        obj.transformed=transformed
        return obj

    def material(self,name,tex,xlu):
        if name in ('mtOnRedBlock','mtOnWireframe','mtOffRedBlock','mtOffWireframe'):
            if not self.alpha.get(name):return
            return super().material('mtOnRedBlock',tex,True)
        return super().material(name,tex,xlu)

    def add_model(self,m,arc,camera,outer=ID):
        super().add_model(m,arc,camera,outer)
        if arc!='CS_W3' or camera!=W3B or self.button is None:
            return
        saved=mesh.data
        items=load('cobHatenaSwitch')
        self.textures(items,'cobHatenaSwitch')
        obj=Model(next(o for g,n,o in items if g.startswith('3D') and n=='cobHatenaSwitch'))
        clip=chr_bank(items)['cobHatenaSwitch']
        pose(obj,clip,lambda _:True,self.button)
        transform=multiply(self.anchor,trs((1.5,1.5,1.5,0,0,0,0,0,0)))
        super().add_model(obj,'cobHatenaSwitch',camera,transform)
        mesh.load(saved)


def frame(mode,tick,button=None):
    scene=PressScene(mode,tick,button)
    raw=subprocess.check_output([str(raster()),str(scene.run())])
    return raw[:W3B.width*W3B.height*3]


TICKS=(0,3,7,10,12,15,18,21,25,28,31)
BRIDGE=(808,176)
BUTTON=(964,144)
WIDTH,HEIGHT=128,256
CELL_W,CELL_H=40,32


def read_cell(picture,origin):
    x,y=origin
    return b''.join(picture[3*(i*W3B.width+x):3*(i*W3B.width+x+CELL_W)] for i in range(y,y+CELL_H))


def build():
    DEST.mkdir(parents=True,exist_ok=True)
    atlas=bytearray(WIDTH*HEIGHT*3)
    cells={}
    def put(pic):
        if pic in cells:return cells[pic]
        i=len(cells)
        if i>=24:raise ValueError('Switch cells do not fit')
        cells[pic]=i
        x,y=(i%3)*CELL_W,(i//3)*CELL_H
        for j in range(CELL_H):
            start=3*((y+j)*WIDTH+x)
            atlas[start:start+3*CELL_W]=pic[3*j*CELL_W:3*(j+1)*CELL_W]
        return i
    clips=chr_bank(load('CS_W3'))
    if any(clips[name].end!=31 for name in ('SwitchOn','SwitchOff','W304')):
        raise ValueError('Unknown switch clip duration')
    offsets=[round(W3B.point(clips['W304'].at('W304',t)[6:])[1]-W3B.originY) for t in range(32)]
    visible={}
    for mode in ('Off','On'):
        keys={t:put(read_cell(frame(mode,t),BRIDGE)) for t in TICKS}
        visible[mode]=[keys[min(TICKS,key=lambda u:abs(t-u))] for t in range(32)]
    buttons=[put(read_cell(frame('On',31,t),BUTTON)) for t in (0,1,2)]
    if len(set(buttons))!=3 or visible['On'][0]!=visible['Off'][-1] or visible['Off'][0]!=visible['On'][-1]:
        raise ValueError('The visible and pressed switch poses disagree')
    def table(name,typ,values):
        return 'static constexpr '+typ+' '+name+'[] = {'+','.join(map(str,values))+'};'
    content=[table('onCells','unsigned char',visible['On']),
             table('offCells','unsigned char',visible['Off']),
             table('buttonCells','unsigned char',buttons),
             table('stopHeights','signed char',offsets)]
    (DEST/'SwitchData.inc').write_text('\n'.join(content)+'\n')
    png(DEST/'Press.png',WIDTH,HEIGHT,atlas)
    desc=dict(frames=visible,buttons=buttons,offsets=offsets,bridge=BRIDGE,button=BUTTON,ticks=TICKS)
    (DEST/'press.json').write_text(json.dumps(desc,separators=(',',':'))+'\n')
    print(f'Switch transitions: {len(cells)} cells, {len(offsets)} stop poses, {len(buttons)} button poses')


if __name__=='__main__':
    build()
