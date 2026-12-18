"""Convert the private Wii mount and animation streams to one Gold CGFX.
All byte sources are supplied archives or the user's existing Gold item.
This module does not install or distribute any resources.
"""
import hashlib, math, struct, sys
if __package__:
    from .rider_config import GOLD, OBJECT, OUTPUT, PROJECT, TOOLS
else:
    from rider_config import GOLD, OBJECT, OUTPUT, PROJECT, TOOLS

sys.dont_write_bytecode=True
sys.path[:0]=[str(PROJECT/'course'),str(PROJECT/'tiles'),str(TOOLS)]
import wii_mesh as w, motion, gear, etc, items
from wii_mesh import brres
from wii import load_wii

SOURCE={
    'Yoshi':'30be1dfa93cd8ccaa946755222d58de48ee7ef1f550fb3f1b841f7b417ad3d97',
    'Y_rcha':'a7466d1ba5b184d3de74f43aa95eecbd77626c7b6796112ae4a34fc4b8f5e7f6',
    'Y_TexGreen':'9d82c052d7e20ec75f633aab942326ce2b4930e62c0cb5448cc3cff2d41ef172',
    'I_yoshi_egg':'ca1e14ed9e576419f315529c314a6c15c02362e14227ee1e980601e3057ada38',
    'P_rcha':'93806f8418a099220e888dc259ec6a26a94c4608ab9c59f83a96f63b0fe6e5b8'
}
SLOTS=('Rwait','Rrun','Rb_dash','Rjump','Rjump2','Rjumped','RFjump','Rstoop','ride_on',
       'Reat','Reat_fail','Reat_success','Reat_out','RSeat','RSeat_fail','RSeat_success','RSeat_out',
       'Reat_successB','RSeat_successB',
       'Rhipsr','Rhipat','Rhiped','Rturn','Rturned','Rstamp',
       'Rtree_start','Rtree_wait','Rtree_pose','Rgoal_jump','Rgoal_jump_ed',
       'Rgoal_puton_cap','set','set_to_wait','get_down','gorl_wait')
Q=motion.quaternion
M=motion.matrix
EYE={'yoshi_eye.0':(128,0),'yoshi_eye.1':(192,0),'yoshi_eye.2':(128,64)}
def read_source():
    result={}
    for name,expected in SOURCE.items():
        archive=(OBJECT/(name+'.arc')).read_bytes()
        if hashlib.sha256(archive).hexdigest()!=expected:
            raise ValueError("Unexpected Wii Object/"+name+".arc")
        result[name],=load_wii(archive).values()
    return result

def clips(b,prefix=''):
    return {name[len(prefix):]:motion.Clip(b[off:],player=False)
            for group,name,off in brres(b) if group.startswith('AnmChr') and name.startswith(prefix)}

def vec(m,v):
    return tuple(sum(a*b for a,b in zip(r,v)) for r in m)
def mul(a,b):
    return tuple(tuple(sum(s*t for s,t in zip(row,col))for col in zip(*b))for row in a)
def scale(m,s):
    return tuple(tuple(a*b for a,b in zip(row,s))for row in m)
def add(a,b):
    return tuple(x+y for x,y in zip(a,b))
def transform(m,p,point=True):
    return tuple(sum(a*b for a,b in zip(r,p))+(r[3] if point else 0) for r in m)
def affine(r,t):
    return tuple(tuple(row)+(x,)for row,x in zip(r,t))
I=((1,0,0),(0,1,0),(0,0,1))
ZERO=(0,0,0)
ONE=(1,1,1)

class Rig:
    def __init__(self,data):
        w.load(data)
        bones=w.groups('YB_model',1)
        self.joints=[]
        for n,p in bones.items():
            j=w.u(w.data,p+16)
            offset=w.s(w.data,p+92)
            parent=w.u(w.data,p+offset+16) if offset else None
            self.joints.append((n,j,parent,w.u(w.data,p+20),w.get(p+32,'9f'),w.get(p+112,'12f')))
        worlds=self.at(None,0)
        for n,j,parent,flags,rest,bind in self.joints:
            assert max(abs(a-b)for a,b in zip([x for r in worlds[j] for x in r],bind))<.001,(n,worlds[j],bind)
    def at(self,clip,time):
        mats={}
        pure={None:I};rot={None:I};trans={None:ZERO}
        for n,j,parent,flags,rest,bind in self.joints:
            row=clip.at(n,time) if clip and n in clip.bones else rest
            s,r,t=row[:3],M(Q(row[3:6])),row[6:]
            position=add(trans[parent],vec(rot[parent],t))
            orient=mul(pure[parent] if flags&32 else rot[parent],r)
            pure[j]=mul(pure[parent],r)
            rot[j]=scale(orient,s)
            trans[j]=position
            mats[j]=affine(rot[j],position)
        return mats

class Assets:
    def __init__(self):
        data=read_source()
        self.anims=clips(data['Y_rcha'],'YB_')
        self.egg=clips(data['I_yoshi_egg'])
        self.rider=clips(data['P_rcha'])
        self.rig=Rig(data['Yoshi'])
        self.mesh=[];self.triangles=[]
        self.texture=[[(255,255,255)]*256 for _ in range(128)]
        def paste(image,x,y):
            for row,line in enumerate(image):
                self.texture[row+y][x:x+len(line)]=line
        def layer(vertex,tri,texX,texY,size,group):
            base=len(self.mesh)
            for j,p,n,c,(u,v) in vertex:
                u,v=[min(.993,max(.007,1-abs((z%2)-1)))for z in (u,v)]
                self.mesh.append((j,p,n,c,((texX+u*size)/256,(texY+v*size)/128),group))
            self.triangles.extend((a+base,c+base,b+base)for a,b,c in tri)
        w.load(data['Y_TexGreen'])
        paste(w.cmpr('yoshi_body'),0,0)
        for k,(x,y) in EYE.items():
            t=w.cmpr(k)
            while len(t)>64:t=etc.reduce(t)
            paste(t,x,y)
        w.load(data['Yoshi'])
        layer(*w.vertices('YB_model',2),0,0,128,0)
        layer(*w.vertices('YB_model',3),128,0,64,1)
        layer(*w.vertices('YB_model',0),0,0,128,2)
        layer(*w.vertices('YB_model',1),128,0,64,3)
        w.load(data['I_yoshi_egg'])
        w.idx['I_yoshi_egg']=next(p for g,n,p in brres(w.data)if g.startswith('3DModels'))
        paste(w.cmpr('I_yoshi_egg.0'),192,64)
        layer(*w.vertices('I_yoshi_egg',0),192,64,64,4)
    def sample(self,key,time,cheeks=False):
        egg=key.startswith('egg')
        if egg:
            row=self.egg[key[3:]].at('egg',time)
            mats={0:affine(scale(M(Q(row[3:6])),row[:3]),row[6:])}
        else:mats=self.rig.at(self.anims[key],time)
        drawtongue=not egg and 'eat' in key and 'out' not in key
        for j,p,n,color,uv,group in self.mesh:
            show=egg==(group==4)
            if not egg and (j==23)!=cheeks and j in (14,15,23):show=False
            if 16<=j<=22 and not drawtongue:show=False
            if not show:yield (ZERO,ZERO,uv,color);continue
            yield (transform(mats[j],p),transform(mats[j],n,False),uv,color)

# Pose matrices use 1/4096 for linear terms and 1/256 for translation.
def compact(m):
    row=[round(v*(256 if k==3 else 4096))for r in m for k,v in enumerate(r)]
    assert all(-32768<=v<=32767 for v in row),row
    return row
def csv(row):return ','.join(map(str,row))
def save(path,data):
    q=path.with_suffix(path.suffix+'.tmp')
    if isinstance(data,bytes):q.write_bytes(data)
    else:q.write_text(data)
    q.replace(path)
def model_blob(vertices, triangles, texture):
    """Rebuild a Gold item shell with converted mesh, winding and ETC1 surface."""
    base=(GOLD/'Model/Item/I_fireflower.bcres').read_bytes()
    if hashlib.sha256(base).hexdigest()!=items.FLOWER:
        raise ValueError("Unexpected Gold I_fireflower.bcres")
    out=bytearray(base[:0x4b80])
    width,height=len(texture[0]),len(texture)
    # Dimensions appear twice in Gold's texture object.
    for ref,n in ((0x9a0,0x1403),(0xc48,height),(0xc4c,width),(0xc6c,height),(0xc70,width)):
        gear.pair(out,ref,n)
    vertices=list(vertices)
    vertex=b''.join(struct.pack('<8f4B',*p,*n,*uv,*col)for p,n,uv,col in vertices)
    index=b''.join(struct.pack('<3H',*tri) for tri in triangles)
    atlas=etc.texture(texture,1)
    assert len(atlas)==width*height//2
    assert len(vertex)==len(vertices)*36 and max(max(t)for t in triangles)<len(vertices)
    for ref,payload in ((0x9ac,index),(0x9e4,vertex),(0xc78,atlas)):
        out.extend(bytes(-len(out)%128))
        gear.pair(out,ref-4,len(payload));gear.pair(out,ref,len(out)-ref)
        out.extend(payload)
    gear.pair(out,12,len(out));gear.pair(out,0x4b7c,len(out)-0x4b78)
    for ref in (0x9ac,0x9e4,0xc78):
        start=ref+gear.word(out,ref)
        assert not start%128 and start>=0x4b80 and start+gear.word(out,ref-4)<=len(out)
    return bytes(out),gear.word(out,0x9e4)+0x9e4

def build_model(data):
    assert len(data.mesh)==1676
    out,offset=model_blob(data.sample('Rwait',0),data.triangles,data.texture)
    save(OUTPUT/'WiiYoshi.bcres',out)
    return len(out),offset

def egg_blocks():
    import tiles,wii
    points=[]
    for name,area,b,layers in wii.iter_areas():
        world,index=map(int,name.split('-'))
        for slot,item,x,y,tw,th in tiles.wii_rows(layers.get(1,b'\xff\xff')):
            if slot or item not in (36,47):continue
            assert tiles.OBJECTS[item] in (20,32) and tw==th==1
            points.append(((world<<8)|index,area-1,x,y))
    assert len(points)==12
    return sorted(points)

def rider_offsets():
    # Rev 2 dAcPy::calcModel at 8014571c and 80145770 uses the two
    # 4-float rows initialized by 8005ddc0, indexed at 8005dc40.
    # The first row is Mario, the second Luigi. Offsets are in stage
    # pixels for big, small, mini and alternate scale, X then Y.
    return ((-9.2,-2.5,1,-5.5,-6.5,-7,-6.5,-6),
            (-9.7,-3,1.5,-9.7,-6,-7,-6.5,-6))

def generate():
    OUTPUT.mkdir(parents=True,exist_ok=True)
    data=Assets()
    file_size,offset=build_model(data)
    if __package__:
        from .fruit_assets import build_fruit
    else:
        from fruit_assets import build_fruit
    build_fruit(model_blob,save,compact,affine,scale,M,Q)
    result=['#pragma once','// Generated locally from private Yoshi and P_rcha BRRES animations.',
            'namespace riding {',f'static constexpr unsigned assetSize={file_size},vertexStart={offset};',
            'struct Spawn {unsigned short key,area,x,y;};','static constexpr Spawn spawns[]={']
    result.extend('  {0x%04x,%d,%d,%d},'%q for q in egg_blocks())
    result.extend(['};','static constexpr float saddle[2][8]={'])
    result.extend('  {'+','.join('%.6ff'%v for v in row)+'},' for row in rider_offsets())
    result.extend(['};','struct Vertex {short p[3]; signed char n[3]; unsigned char bone;};',
                   'static constexpr Vertex rest[]={'])
    for j,p,n,col,uv,g in data.mesh:
        values=[round(v*1024)for v in p]+[round(v*127)for v in n]+[j]
        assert max(abs(v)for v in values[:3])<32768 and max(abs(v)for v in values[3:6])<=127
        result.append('  {'+csv(values)+'},')
    result.extend(['};','static constexpr unsigned short eyes[][2]={'])
    result.extend('  {%d,%d},'%tuple(round(x*65536)for x in uv) for *_,uv,g in data.mesh if g==1)
    slots=tuple(n for n in SLOTS if n not in ('Rturn','Rturned'))
    result.extend(['};','enum Track : unsigned {'+csv(slots)+'};',
                   'struct Curve { unsigned first,last,duration; };',
                   'struct Pose { short m[23][12]; };','static constexpr Pose jointKeys[]={'])
    player=[];ranges=[]
    for key in slots:
        c=data.anims[key]
        step=6 if key in ('Rwait','Rstoop') else 2 if 'eat' in key else 4
        length=math.ceil(c.end/step)
        first=sum(n+1 for _,n,_ in ranges)
        ranges.append((first,length,c.end))
        # The 3-frame compression of the saddle and the player's 20-frame
        # unmounted hop on departure run independently.
        other=data.rider.get(key) if key != 'get_down' else None
        if other:assert other.end==c.end and len(player)==first
        for frame in range(length+1):
            t=c.end*frame/length
            joints=data.rig.at(c,t)
            result.append('  {'+csv(v for j in range(23)for v in compact(joints[j]))+'},')
            if other:player.append(motion.frame(other,t))
    result.append('};')
    tracks=[]
    for first,last,_ in ranges:
        if first>=len(player):break
        tracks.append('seat_'+str(len(tracks)))
        motion.emit_table(result.append,tracks[-1],player[first:first+last+1])
    assert len(tracks)==slots.index('set')
    departure=data.rider['get_down']
    assert departure.end==20 and data.anims['get_down'].end==3
    motion.emit_table(result.append,'dismountTrack',[motion.frame(departure,t) for t in range(0,21,2)])
    result.extend(['static constexpr poses::Table seats[]={'+csv(tracks)+'};',
                   'static constexpr Curve curves[]={'])
    result.extend('  {'+csv(r)+'},' for r in ranges)
    result.extend(['};','static constexpr short eggs[][12]={'])
    for key in ('out','wait'):
        c=data.egg[key]
        for t in range(c.end+1):
            row=c.at('egg',t)
            mat=affine(scale(M(Q(row[3:6])),row[:3]),row[6:])
            result.append('  {'+csv(compact(mat))+'},')
    result.extend(['};','} // namespace riding',''])
    save(OUTPUT/'WiiRiderData.hpp','\n'.join(result))
    print('Built',file_size,'byte Gold BCRES,',len(data.mesh),'vertices,',len(data.triangles),'triangles')
    print(len(slots),'Yoshi clips,',len(tracks),'paired rider clips,',len(player),'rider keys,',len(egg_blocks()),'eggs')

if __name__=='__main__':generate()
