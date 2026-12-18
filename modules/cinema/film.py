"""Compile private cutscene timing, skinned geometry and textures for the handheld renderer."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
from struct import pack, unpack_from
HERE=Path(__file__).resolve().parent
ROOT=HERE.parent.parent
sys.path[:0]=[str(ROOT/n) for n in ('scenery','course','sprites','powerups/tools')]
import model,render,wii,wii_mesh as mesh,motion
from bosses.build import Skeleton
from host import compile_cpp,CACHE
sys.path.insert(0,str(ROOT))
from music.bcstm import WiiStream

SRC=Path(os.environ.get('NSMBW_MOVIE',ROOT/'private/MovieDemo'))
DEST=CACHE.parent/'opening'
SOUND=Path(os.environ.get('NSMBW_SOUND_DIR',ROOT/'private/Sound'))

def commands(file='demodata.bin'):
    data=wii.load_wii(SRC/'moviedata.arc')['moviedata/'+file]
    out=[]
    for cue in struct.iter_unpack('>9i',data):
        if cue[1]==0:break
        out.append(cue)
    return out

def opened(p):
    raw=wii.load_wii(p)['g3d/model.brres']
    mesh.load(raw)
    return raw,list(mesh.brres(raw))

def string(s):
    v=s.encode('utf-8')
    return pack('<i',len(v))+v

def pose_bytes(skel,c,n,step,phase=0):
    result=bytearray()
    result+=pack('<2i',len(skel.joints),len(skel.weights))
    frames=list(range(phase,n+step,step))
    for name,j,parent,flags,rest,bind in skel.joints:
        tracks=c.bones.get(name)
        # Store constant curves once, even on an animated object.
        values=[pack('<9f',*(fn(min(k,c.end)) for fn in tracks)) for k in frames] if tracks else [pack('<9f',*rest)]
        if len(set(values))==1:values=values[:1]
        result+=pack('<4i12f',j,-1 if parent is None else parent,flags,len(values),
                     *(v for row in skel.inverse[j] for v in row))
        result+=b''.join(values)
    for j,mix in skel.weights.items():
        result+=pack('<ii',j,len(mix))+b''.join(pack('<if',*pair) for pair in mix)
    return result

def patterns(d,p):
    # PAT0 v4 carries short material texture selectors (mostly eyelids).
    def u(a):return mesh.u(d,a)
    def h(a):return unpack_from('>H',d,a)[0]
    if u(p+8)!=4:raise ValueError('Unexpected expression keyframe version')
    group=p+u(p+16)
    table=p+u(p+20)
    names=[mesh.string(d,table+u(table+4*i)) for i in range(h(p+52))]
    result={}
    for k in range(u(group+4)):
        row=group+24+k*16
        name=mesh.string(d,group+u(row+8))
        field=group+u(row+12)
        flags=u(field+4)
        if flags==7:
            keys=[(0,names[h(field+8)])]
        elif flags==5:
            at=field+u(field+8)
            keys=[]
            for i in range(h(at)):
                tick,index,palette=unpack_from('>fHH',d,at+8+i*8)
                keys.append((round(tick),names[index]))
        else:
            raise ValueError(f'Unsupported texture pattern {flags}')
        result[name]=keys
    return result

def effect_file(extension, root=None):
    root=SRC if root is None else Path(root)
    name='effect_wnmario_demo.'+extension
    for folder in (root,root.parent/'Effect'):
        p=folder/name
        if p.is_file():
            return p
    return None


def emitter_table(file):
    """Read NW4R emitter start, lifetime, location and effect references."""
    data=file.read_bytes()
    if data[:4]!=b'REFF':
        raise ValueError(f'Invalid movie emitter archive {file}')
    base=24+mesh.u(data,24)
    row=base+8
    nodes={}
    for _ in range(unpack_from('>H',data,base+4)[0]):
        name=mesh.string(data,row+2)
        row+=2+unpack_from('>H',data,row)[0]
        p=base+mesh.u(data,row)
        end=p+mesh.u(data,row+4)
        row+=8
        if p+140>end or end>len(data) or not name.startswith('Wm_dm_'):
            raise ValueError('Invalid movie emitter record')
        emit,life=unpack_from('>HH',data,p+16)
        delay=unpack_from('>H',data,p+28)[0]
        xyz=unpack_from('>3f',data,p+128)
        refs=[q.decode('ascii') for q in re.findall(rb'Wm_dm_(\w+)\0',data[p:end])]
        nodes[name[6:]]=(delay,xyz,life,emit,refs)
    return nodes


# The main movie command stream references emitters by index. Convert only
# the visual cues here so the audio compiler always receives the raw clock.
EMITTERS=('landsmoke','cream01','cream02','bosslandsmoke','mrlandsmoke','fireworks',
          'cannonsmoke01','cannonsmoke02','castlelandsmoke','presentopen','itemsmoke',
          'gondolasmoke','koopasmoke','koopaturnover','ludwiglandsmoke','wndylandsmoke',
          'mortonlandsmoke','larylandsmoke','castlebreak','falldust','downlandsmoke01',
          'downlandsmoke02')


def particle_cues(events,root=None):
    path=effect_file('breff',root)
    if path is None:
        return events
    effects=emitter_table(path)
    cues=[]
    for row in events:
        tick,op,kind,x,y,z,scale,_,_=row
        if op!=4 or not 0<=kind<len(EMITTERS):
            cues.append(row)
            continue
        delay,xyz,life,duration,children=effects[EMITTERS[kind]]
        def relative(xyz):
            return [c+round(d*scale/100) for c,d in zip((x,y,z),xyz)]
        if kind==5:
            # The parent positions six emitters at independent anchors.
            # Each child points to one colour and its own sparkling trail.
            for child in children:
                wait,offset,_,_,(colour,)=effects[child]
                start,delta,life,_,(spark,)=effects[colour]
                _,_,glow,_,(tail,)=effects[spark]
                trail=effects[tail][2]
                point=relative([a+b+c for a,b,c in zip(xyz,offset,delta)])
                index='ypbg'.index(colour[-1])
                cues.append((tick+delay+wait+start,4,100+index,*point,scale,life,trail+glow))
            if len(children)!=6:
                raise ValueError('Incomplete fireworks graph')
        else:
            if life==1 and children:
                life=max(effects[n][2] for n in children)
                duration=max(effects[n][3] for n in children)
            cues.append((tick+delay,4,kind,*relative(xyz),scale,life,duration))
    return sorted(cues,key=lambda row:row[0])


def add_particles(scene):
    path=effect_file('breft')
    if path is None:
        raise FileNotFoundError('Missing movie effect textures in MovieDemo or Effect')
    data=path.read_bytes()
    if data[:4]!=b'REFT':raise ValueError('Missing effect textures')
    base=24+mesh.u(data,24)
    row=base+8
    names=('smoke02','sphere01','star03','ring02','kira02','petal01','splash02')
    names+=('star02','glow04','hiphit01','glow03')
    names+=tuple(f'anm_firesmoke{i:02d}' for i in range(1,9))+('anm_smoke09',)
    names+=tuple(f'anm_kira{i:02d}' for i in range(1,11))
    names+=tuple(f'anm_kira02_{i:02d}' for i in range(1,11))
    chosen={}
    for _ in range(unpack_from('>H',data,base+4)[0]):
        n=unpack_from('>H',data,row)[0]
        name=mesh.string(data,row+2)
        row+=2+n
        p=base+mesh.u(data,row)
        size=mesh.u(data,row+4)
        row+=8
        w,h,length,fmt=unpack_from('>HHIB',data,p+4)
        if not name.startswith('wmy_dm_') or name[7:] not in names:continue
        if fmt!=3 or size!=length or size!=2*w*h:raise ValueError('Invalid cutscene texture')
        raw=data[p+64:p+64+size]
        chosen[name[7:]]=pack('<6i',w,h,fmt,size,0,0)+raw
    for n in names:scene.tex[('fx',n)]=chosen[n]

# Camera cue times use 60 Hz ticks. Each picture is held for two ticks.
SCENES={
    'Opening':('000_','demodata.bin',3400,5,'DEMO_op_lr.ry.32.brstm','op'),
    'Ending':('010_','demodata_ed.bin',3972,4,'DEMO_end_lr.ry.32.brstm','ed'),
    'Epilogue':('020_','demodata_omake.bin',1940,2,'','omake'),
}
# Flags on temporary stage batches. The handheld stream contains only ETC1.
EXTRA=1<<6
PERSON=1<<7
CLOTH=1<<8
BUNTING=1<<9
CLOUD=1<<10
PENNANT=1<<11
GIFT=1<<12
METAL=1<<13
EYE=1<<14
FLOOR=1<<15
WALL=1<<16
OUTDOOR=1<<17
VEHICLE=1<<18
CAKE=1<<19
VARNISH=1<<20
PEOPLE={'KBB','KYB','LB','LB_hand','MB','KDB','iggy','larry','lemmy','ludwig',
        'morton','roy','wendy','koopa','koopaJr','peach'}


def uv_tracks(data, pos):
    """Read the SRT0 curves used by the cloud, flag and flower layers."""
    def u(at):
        return mesh.u(data,at)
    if u(pos+8)!=5:
        raise ValueError('Unexpected UV animation version')
    duration=unpack_from('>H',data,pos+32)[0]
    loop=bool(u(pos+40))
    table=pos+u(pos+16)
    tracks={}
    for i in range(u(table+4)):
        row=table+24+16*i
        name=mesh.string(data,table+u(row+8))
        item=table+u(row+12)
        mask=u(item+4)
        if mask not in (1,2) or u(item+8):
            raise ValueError(f'Unexpected UV track mask for {name}')
        block=item+u(item+12)
        code=u(block)
        if code==0x3ff:
            continue
        if code not in (0x2f7,0x273):
            raise ValueError(f'Unexpected UV curve type for {name}')
        # Each offset is relative to its own word. The clips store Hermite
        # curves as (time, value, slope) float triplets.
        def curve(at):
            return motion.channel(data,at+u(at),3,duration)
        rotation=curve(block+4) if code==0x273 else motion.constant(0)
        offset=curve(block+(8 if code==0x273 else 4))
        tracks[name]=(duration,loop,rotation,offset)
    return tracks


def attributes(arc,material,tex,uv,ids,vertices,length,step,phase=0):
    """Bind secondary texture coordinates and decoded SRT0 curves to the mesh."""
    low=material.lower()
    flags=EXTRA
    layer=-1
    if arc in PEOPLE:
        flags|=PERSON
    if arc in ('Baloon','Cannon','cobKoopaShip'):
        flags|=VEHICLE
    if arc=='Cake':
        flags|=CAKE
    if 'eye' in low:
        flags|=EYE
    if any(n in low for n in ('metal','gold','steel','anchor','shield','rim','spike','door','cannon_main')):
        flags|=METAL
    if arc.startswith('PresentBox') or 'ribbon' in low or 'mat_i_' in low:
        flags|=VARNISH
    if low=='mat_balloon_cloth':
        flags|=CLOTH
        layer=1
    if low=='mat_flag':
        flags|=BUNTING
        layer=3
    if low=='mt_phata':
        flags|=PENNANT
        layer=1
    if 'kumo' in low:
        flags|=CLOUD
        if len(tex)>1:
            layer=1
    if low in ('mat_iceflower','mat_kinoko','mat_fireflower','mat_pb_mame_base'):
        flags|=GIFT
        layer=3
    if low in ('mt_jimen','mt_carpet','mt_jimen_block','jimen'):
        flags|=FLOOR
    if low.startswith('mt_block') or low in ('mt_mado','mt_stainedglass'):
        flags|=WALL
    if low.startswith(('mt_yama','mt_heigen','p_heigen','p_ki_ha','peachcastle','mtkoopacastle','mt_enkei','mtkao')):
        flags|=OUTDOOR
    sampler=-1
    if layer>=0:
        sampler=ids[arc,tex[layer][0]]
    keys=[]
    if uv:
        n,loop,angle,shift=uv
        for t in range(phase,length+step,step):
            t=t%n if loop else min(t,n)
            keys.append(pack('<2f',angle(t),shift(t)))
    def pick(predicate):
        return next((ids[arc,n] for n,*_ in tex[1:] if predicate(n.lower()) and (arc,n) in ids),-1)
    diffuse=pick(lambda n:n.startswith('lm_01'))
    specular=pick(lambda n:n.startswith('lm_02'))
    reflection=pick(lambda n:n.startswith('env_') or n.endswith('_env'))
    extra=pack('<5i',sampler,diffuse,specular,reflection,len(keys))+b''.join(keys)
    if sampler>=0:
        extra+=b''.join(pack('<2f',*v[5]) for v in vertices)
    return flags,extra


# These bits and constants only live in the offline stage file.
OPENING = 1<<22
FACE = 1<<23
TEXTURED = 1<<24
GRADIENT = 1<<25
CREAM = 1<<26
ICING = 1<<27
MIRROR_T = 1<<28
AIRSHIP = 1<<29
MIRROR_S = 1<<30


def opening_material(data, offset, material, arc):
    """Lower the opening's texture combiner inputs to the handheld baker."""
    display=offset+mesh.u(data,offset+60)
    shader=offset+mesh.u(data,offset+40)
    first=int.from_bytes(data[shader+145:shader+148],'big')
    def color(at,reg):
        lo,hi=struct.unpack_from('>5s5s',data,display+at)
        if lo[:2]!=bytes([0x61,reg]) or hi[:2]!=bytes([0x61,reg+1]):
            raise ValueError('Unexpected TEV color registers for '+material)
        a,b=int.from_bytes(lo[2:],'big'),int.from_bytes(hi[2:],'big')
        return (a&255,(b>>12)&255,b&255)
    flags=OPENING
    if arc=='cobKoopaShip':flags|=AIRSHIP
    # In these draws REG2 is texture times REG0, with no raster color.
    # Other surfaces share a texture but can have an extra raster color stage.
    if (arc in PEOPLE or arc.startswith(('I_penguin_','I_propeller_')) or
            (arc=='Cake' and material.endswith('_bodyA'))):
        flags|=TEXTURED
        if material=='mat_player_face':flags|=FACE
    if first==0x08428f:
        # Interpolate the two color registers using the intensity texture.
        flags|=GRADIENT
    if material in ('Cream_mt','Cream_parts_mt'):
        flags|=CREAM if material=='Cream_mt' else ICING
    constants=b''
    if flags&(GRADIENT|CREAM|ICING|TEXTURED):
        constants=pack('<9f',*color(32,0xe2),*color(52,0xe4),*color(96,0xe0))
    return flags,constants


def eye_vertices(data, offset, vertices, wrap_s, wrap_t):
    """Apply the static first-sampler scale before the GPU's mirror wrap."""
    # A PAT0 key swaps the full expression, including the mouth. It does
    # not replace the material transform. The brothers' images contain a
    # single half-face, while the Toads' images span the whole face.
    state=mesh.u(data,offset+0x1a8)&15
    if state==15:
        return vertices
    if state!=13:
        raise ValueError('Unsupported expression texture transform')
    su,sv=unpack_from('>2f',data,offset+0x1b0)
    if (su!=1 and wrap_s!=2) or (sv!=1 and wrap_t!=2):
        raise ValueError('Expected mirrored expression texture')
    # Keep UVs continuous over triangles that straddle the centre line.
    # Wrapping per vertex would collapse those triangles to one texel.
    return [(j,v,n,c,(u*su,w*sv),detail) for j,v,n,c,(u,w),detail in vertices]


def opening_visible(data, model_info, material, anchor):
    # A draw command refers to a visibility joint, independently of the
    # per-vertex skinning indices. For example, the two bandana poses share
    # a material but have mutually exclusive visibility on the opening rig.
    joint=model_info.group[1][anchor][1]
    state=model_info.group[8][material][1]
    return bool(mesh.u(data,joint+20)&0x100) and mesh.u(data,state+24)!=3


def export(out,story='Opening',step=2):
    prefix,path,length,nshots,_,_=SCENES[story]
    events=particle_cues(commands(path))
    starts=[t for t,op,*_ in events if op==1]+[length]
    if len(starts)!=nshots+1 or starts[0]!=0:raise ValueError('Incomplete scene start table')
    tex=render.Scene(0)
    cuts=[]
    for src in sorted(SRC.glob('*.arc')):
        if src.stem.startswith('movie'):continue
        data,entries=opened(src)
        poses=[(n,p) for g,n,p in entries if data[p:p+4]==b'CHR0' and n.startswith(prefix)]
        # The party decorations use a neutral one-frame clip without the
        # numbered shot prefix. Their bind positions place them behind the cast.
        if story=='Opening' and src.stem=='PresentBox_other':
            # The camera comes back to the same courtyard after the ship
            # takes off. Static gifts stay in place for both cuts.
            poses.extend((cut+n,p) for g,n,p in entries
                         if data[p:p+4]==b'CHR0' and n=='PresentBox_other'
                         for cut in ('000_010','000_030'))
        if story=='Epilogue' and src.stem=='DEMO_field_end':
            poses.extend(('020_010'+n,p) for g,n,p in entries if data[p:p+4]==b'CHR0' and n=='DEMO_field_end_A_Back')
        if story=='Opening' and src.stem=='DEMO_field_op':
            # The third cut returns to the birthday courtyard. The disc
            # reuses the first set and only supplies new character tracks.
            poses.extend((n.replace('000_010','000_030',1),p)
                         for n,p in list(poses) if n.startswith('000_010DEMO_field_op_A'))
        if not poses:continue
        expression={n:patterns(data,p) for g,n,p in entries if data[p:p+4]==b'PAT0' and n.startswith(prefix)}
        layouts={name:p for g,name,p in entries if data[p:p+4]==b'MDL0'}
        animation={n:uv_tracks(data,p) for g,n,p in entries if data[p:p+4]==b'SRT0'}
        tex.textures(entries,src.stem)
        texture_ids={k:i for i,k in enumerate(tex.tex)}
        for name,at in poses:
            scene=int(name[4:6])-1
            tag=name[7:].rstrip('01') if 'KDB' in name else name[7:]
            if tag not in layouts and len(layouts)==1:tag=next(iter(layouts))
            offset=layouts[tag]
            eyes=expression.get(name,{})
            curves=animation.get(name,animation.get(tag,{}))
            skel=Skeleton(data,offset)
            m=model.Model(offset)
            clip=motion.Clip(data[at:],player=False,limit=10000)
            lo,hi=starts[scene:scene+2]
            if story=='Ending' and scene==0 and 'DEMO_field' in tag:hi=starts[3]
            if story=='Epilogue' and tag.endswith('_Back'):hi=length
            # A cut on an odd 60 Hz tick first appears one tick into the
            # next pose when the display is sampled at 30 frames per second.
            phase=(-lo)%step
            bones=pose_bytes(skel,clip,hi-lo,step,phase)
            batches=[]
            for mat,poly,anchor,xlu in m.calls():
                if story=='Opening' and not opening_visible(data,m,mat,anchor):
                    continue
                vs,tr=m.shape(poly)
                material,t=m.material(mat)
                tx,ws,wt=t[0] if t else ('',0,0)
                if tx and (src.stem,tx) not in tex.tex:raise ValueError(f'Missing texture {name}/{tx}')
                if story!='Opening' and 'fog' in material.lower():continue
                index=texture_ids[src.stem,tx] if tx else -1
                flags=int(xlu)|int('DEMO_field' in name)*2|int('Back' in name)*4
                flags|=int('kage' in material.lower())*8
                flags|=int('sora' in material.lower())*16
                if src.stem=='blackplane':flags|=32
                kind,extra=attributes(src.stem,material,t,curves.get(material),texture_ids,vs,hi-lo,step,phase)
                culling=mesh.u(data,m.group[8][mat][1]+24)
                if culling==2:kind|=1<<21
                if story=='Opening':
                    bits,registers=opening_material(data,m.group[8][mat][1],material,src.stem)
                    kind|=bits
                    if kind&EYE:
                        vs=eye_vertices(data,m.group[8][mat][1],vs,ws,wt)
                    if kind&GIFT:
                        # The sticker wraps horizontally over the beveled
                        # edges. The ice design clamps only on the T axis.
                        if any(mode not in (0,2) for mode in t[3][1:]):
                            raise ValueError('Unexpected wrapping on '+material)
                        if t[3][1]==2:kind|=MIRROR_S
                        if t[3][2]==2:kind|=MIRROR_T
                    extra+=registers
                payload=string(material)+pack('<6i',index,ws,wt,flags|kind,len(vs),len(tr))
                keys=eyes.get(material,[])
                payload+=pack('<i',len(keys))
                payload+=b''.join(pack('<ii',frame,texture_ids[src.stem,face]) for frame,face in keys)
                payload+=b''.join(pack('<i8f4B',j,*v,*no,*uv,*col) for j,v,no,col,uv,uv2 in vs)
                payload+=b''.join(pack('<3i',*tri) for tri in tr)
                batches.append(payload+extra)
            cuts.append((lo,hi,name,bones,batches))
    if len(cuts)<4*nshots:raise ValueError('Expected all story scenes')
    add_particles(tex)
    with out.open('wb') as f:
        f.write(pack('<5i',0x43494e34,step,len(events),len(tex.tex),len(cuts)))
        for row in events:f.write(pack('<9i',*row))
        for data in tex.tex.values():f.write(data)
        for lo,hi,n,sk,b in cuts:
            f.write(pack('<iii',lo,hi,len(b))+string(n)+sk)
            for piece in b:f.write(piece)
        import captions
        f.write(captions.opening(SRC) if story=='Opening' else captions.NO_CAPTION)
    print(len(cuts),'animated models,',len(tex.tex),'textures,',out.stat().st_size,'bytes',flush=True)

def compile_film():
    return compile_cpp(HERE/'film.cpp',HERE/'effects.inc',HERE/'caption.inc',HERE/'materials.inc',HERE/'movie_etc.inc',ROOT/'scenery/raster.cpp',ROOT/'tiles/bake.cpp')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data',action='store_true')
    parser.add_argument('--preview',nargs='+',type=int)
    parser.add_argument('--scene',nargs='+',choices=list(SCENES),default=['Opening'])
    parser.add_argument('--reuse',action='store_true',help='Read previously prepared stage geometry')
    parser.add_argument('--mute',action='store_true',help='Compile only the video file')
    args=parser.parse_args()
    DEST.mkdir(parents=True,exist_ok=True)
    for story in args.scene:
        prefix,path,length,nshots,brstm,group=SCENES[story]
        scene=DEST/(story+'.stage')
        if not args.reuse or not scene.exists():export(scene,story)
        if args.preview:
            subprocess.run([str(compile_film()),str(scene),str(DEST),*map(str,args.preview)],check=True)
        elif not args.data:
            subprocess.run([str(compile_film()),str(scene),str(DEST/(story+'.bin')),'--encode',str(length)],check=True)
            if not args.mute:
                from score import mix
                mix(story)
            scene.unlink()
