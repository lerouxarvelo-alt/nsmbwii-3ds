"""Compile the stationary t441 mushrooms and the grass sites of Wii 1-5."""
from hashlib import sha256
from struct import pack, unpack_from

if __package__:
    from .rider_assets import OBJECT, OUTPUT, save, load_wii, w
    from .rigid_assets import rigid_blob
    from .bolt_assets import intensity, sample, byte
    from .flora_assets import rgba, SOURCES, Atlas
else:
    from rider_assets import OBJECT, OUTPUT, save, load_wii, w
    from rigid_assets import rigid_blob
    from bolt_assets import intensity, sample, byte
    from flora_assets import rgba, SOURCES, Atlas
import wii, tiles

DIGEST = '36e5e374037cf991768449d2def272b71bfeb4962487e8ead48a574e44ebc87a'
MODELS = ('WiiCapRed', 'WiiCapGreen', 'WiiCapOrange')


def sites():
    stage=load_wii(wii.STAGE/'01-05.arc')
    blocks=wii.blocks(stage['course/course1.bin'])
    if tiles.name_list(blocks[0])[1:3]!=['Pa1_nohara','Pa2_kinoko']:
        raise ValueError('Unexpected 1-5 terrain')
    caps=[]
    for row in wii.rows(blocks[7],16,b'\xff'*4):
        actor,x,y,flags,d,zone,layer=unpack_from('>4HIBB',row)
        if actor!=441:
            continue
        if flags or zone or layer or d & ~0x11f:
            raise ValueError('Unrecognized stationary cap')
        # d_basesNP.rel 0x11224c: bit 4 selects full size. The normal
        # eight-pixel course bias is extended to align an even tile count.
        count=d&15
        large=bool(d&16)
        if not large and d&256:
            raise ValueError('Unexpected blue mushroom')
        size=16 if large else 8
        cx=x+(16 if large or not count&1 else 8)
        top=y-16 if large else y
        style=(d>>8)&1 if large else 2
        caps.append((cx,top,size,count,style))
    plants=[]
    for slot,item,x,y,width,height in tiles.wii_rows(wii.layers(stage,1)[1]):
        if slot!=1 or not 41<=item<=51:
            continue
        if (width,height)!=(1,1):
            raise ValueError('Unexpected grass size')
        plants.append((16*x+8,16*(y+1),item))
    if len(caps)!=17 or len(plants)!=39:
        raise ValueError('Unexpected 1-5 terrain inventory')
    return sorted(caps),sorted(plants)


def resample(texture):
    # Each source sampler gets 64 x 128 pixels, at least two texels per
    # projected pixel. Keep the repeating center separate from both end caps.
    step=len(texture[0])//64
    if len(texture)!=128*step or step not in (2,4):
        raise ValueError('Unexpected mushroom texture dimensions')
    return [[tuple(round(sum(channel)/len(channel)) for channel in
                   zip(*(c for row in texture[y:y+step] for c in row[x:x+step])))
             for x in range(0,64*step,step)] for y in range(0,128*step,step)]


def mesh(style,caps,models):
    # A native static model for each PAT variant. Share the texture between
    # all caps of a colour and use one draw submission per visible colour.
    small=style==2
    frame=str(style&1)
    sides=resample(w.rgb5a3(('kinoko_s_LR.' if small else 'kinoko_LR.')+frame))
    middle=resample(w.rgb5a3(('kinoko_senter_s.' if small else 'kinoko_senter.')+frame))
    diffuse=[a+b for a,b in zip(sides,middle)]
    light,highlight=intensity('lm_03mo'),intensity('env_highlight_3')
    pieces={part:w.vertices(models[('obj_kinoko_s_' if small else 'obj_kinoko_')+part],0)
            for part in ('L','M','R')}
    x0=(caps[0][0]+caps[-1][0])//2
    y0=704
    points,triangles=[],[]
    for x,top,r,n,_ in caps:
        # d_basesNP.rel 0x112304 and 0x800bc2e0. The center repeats at
        # authored width. Only the matching LR sampler curves around the ends.
        for i,part in enumerate('L'+'M'*n+'R'):
            vertices,faces=pieces[part]
            base=len(points)
            for _,(a,b,c),normal,_,(u,v) in vertices:
                shade=sample(light,normal)[0]
                shine=sample(highlight,normal)[0]
                gain=byte(113+.98*shade+.80*shine)
                uv=((.5+63*u+64*(part=='M'))/128,(.5+127*v)/128)
                p=(a+x-x0+r*(2*i-1-n),b+y0-top-r,c)
                points.append((p,normal,uv,(gain,gain,gain,255)))
            triangles.extend((base+a,base+c,base+b) for a,b,c in faces)
    blob,_=rigid_blob(points,triangles,diffuse,prelit=False)
    return blob,len(points),x0,y0


def flowers():
    atlas=Atlas(16)
    for name,expected in SOURCES.items():
        data=(OBJECT/(name+'.arc')).read_bytes()
        if sha256(data).hexdigest()!=expected:
            raise ValueError('Unexpected '+name+' archive')
        w.load(load_wii(data)['g3d/'+name+'.brres'])
        suffixes=['01','02','03','04','05'] if name=='obj_kusa' else ['_kuki','01','02','03']
        for cell,suffix in enumerate(suffixes,0 if name=='obj_kusa' else 5):
            atlas.add(cell,rgba(w.idx[name+suffix]))
    return pack('<4I',0x31544853,256,32,16)+atlas.data[:16384]


def generate(output=OUTPUT):
    output.mkdir(exist_ok=True,parents=True)
    archive=(OBJECT/'obj_kinoko.arc').read_bytes()
    if sha256(archive).hexdigest()!=DIGEST:
        raise ValueError('Unexpected obj_kinoko archive')
    data=load_wii(archive)['g3d/obj_kinoko.brres']
    w.load(data)
    models={n:p for group,n,p in w.brres(data) if group.startswith('3D')}
    caps,plants=sites()
    lines=['#pragma once','namespace wii_caps {','static constexpr Mesh meshes[]={']
    for style,key in enumerate(MODELS):
        blob,count,x,y=mesh(style,[c for c in caps if c[-1]==style],models)
        save(output/(key+'.bcres'),blob)
        lines.append('    {"%s","Item/%s",%d,%d,%d,%d},'%(key,key,len(blob),count,x,y))
    lines+=['};','static constexpr Cap caps[]={']
    lines+=['    {%d,%d,%d,%d,%d},'%v for v in caps]
    lines+=['};','static constexpr wii_flora::Site plants[]={']
    lines+=['    {%d,%d,%d},'%v for v in plants]
    lines+=['};','} // namespace wii_caps\n']
    save(output/'WiiCapData.hpp','\n'.join(lines))
    save(output/'SkyGarden.bin',flowers())


if __name__=='__main__':
    generate()
