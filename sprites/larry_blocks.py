"""Wii OBJ_LARRY. Retain the cap and the independent, turning lower cylinder.

The generated Gold resources each share one mesh across all pillars of that
size. The scroll texture, projection noise and unposed vertex data follow
the normal CGFX payload. They stay in course memory, outside the code image.
"""
from hashlib import sha256
from math import ceil, floor
from pathlib import Path
from struct import pack, pack_into, unpack_from
from zlib import crc32

if __package__:
    from .rider_assets import OBJECT, OUTPUT, load_wii, motion, save, w
    from .rigid_assets import rigid_blob
else:
    from rider_assets import OBJECT, OUTPUT, load_wii, motion, save, w
    from rigid_assets import rigid_blob


ARCHIVE = 'boss_larry_block.arc'
DIGEST = '39a71f413b83d48c82e31fc1d6093e7ec5debd23a31183dc4c438ecf80691c8d'
NAMES = ('WiiLarryBlockM', 'WiiLarryBlockL')


def source():
    archive = (OBJECT / ARCHIVE).read_bytes()
    if sha256(archive).hexdigest() != DIGEST:
        raise ValueError('Expected Wii boss_larry_block.arc')
    raw = load_wii(archive)['g3d/boss_larry_block.brres']
    w.load(raw)
    # Both CHR0 clips use their model name. Keep a typed directory so a
    # lookup cannot silently return an animation instead of the MDL0.
    return {(group.split('(')[0],name):p for group,name,p in w.brres(raw)}


def tracks(directory, model):
    name = 'boss_larry_block_'+model
    animation = directory['AnmChr', name]
    clip = motion.Clip(w.data[animation:], player=False)
    if clip.end != 999 or set(clip.bones)!={name,name+'2'}:
        raise ValueError('Unexpected two-piece Larry cylinder')
    for tick in range(0,clip.end+1,3):
        fixed = clip.at(name, tick)
        moving = clip.at(name+'2', tick)
        t = tick/clip.end
        # The two compressed tangents are 92/256 degrees/frame.
        expected = 360*t + (360-clip.end*(92/256))*t*(1-t)*(2*t-1)
        if (fixed!=(1,1,1,0,0,0,0,0,0) or
                moving[:4]+moving[5:]!=(1,1,1,0,0,0,0,0) or
                abs(moving[4]-expected)>.0001):
            raise ValueError('Unexpected body yaw')

    srt = directory['AnmTexSrt','magic_'+name]
    duration, = w.get(srt+32,'H')
    table = srt+w.u(w.data,srt+16)
    item = table+w.u(w.data,table+36)
    header = item+w.u(w.data,item+12)
    mode,scale,constant,curve = w.get(header,'IfII')
    count,begin,start,_,end,stop,_ = w.get(header+12+curve,'H6x6f')
    if (duration,w.u(w.data,item+4),mode,scale,constant,count,begin,start,end,stop) != (
            240,8,0x1f5,5.,0,2,0,0,240,-1):
        raise ValueError('Unexpected projected magic SRT0')
    return clip.end,duration,scale


def cut(polygon,axis,bound,high):
    """Split an existing triangle at a wrap or shading boundary."""
    result=[]
    if not polygon:
        return result
    last = polygon[-1]
    inside = (last[axis]>=bound) if high else (last[axis]<=bound)
    for vertex in polygon:
        accept = (vertex[axis]>=bound) if high else (vertex[axis]<=bound)
        if accept != inside:
            t = (bound-last[axis])/(vertex[axis]-last[axis])
            result.append(tuple(a+t*(b-a) for a,b in zip(last,vertex)))
        if accept:
            result.append(vertex)
        last,inside = vertex,accept
    return result


def segments(face):
    # The cap's flat top crosses U=1. Split on the seam rather than
    # allocating a second 256x256 copy. Sides are planar strips. Add
    # intermediate samples only where the rainbow varies with height.
    lo,hi = min(v[6] for v in face),max(v[6] for v in face)
    for tile in range(floor(lo),max(floor(lo)+1,ceil(hi))):
        polygon = cut(cut(face,6,tile,True),6,tile+1,False)
        if len(polygon)<3:
            continue
        bottom = min(v[1] for v in polygon)
        top = max(v[1] for v in polygon)
        steps = max(1,ceil((top-bottom-.001)/6))
        for step in range(steps):
            part = polygon
            if step:
                part = cut(part,1,bottom+(top-bottom)*step/steps,True)
            if step+1<steps:
                part = cut(part,1,bottom+(top-bottom)*(step+1)/steps,False)
            yield tile,part


def mesh(directory, size):
    name = 'boss_larry_block_'+size
    model = directory['3DModels',name]
    raw,faces = [],[]
    for section in range(2):
        vertices,triangles = w.vertices(model,section)
        if (len(vertices),len(triangles))!=((148,220),(84,120))[section]:
            raise ValueError('Unexpected OBJ_LARRY geometry')
        if section:
            split = len(raw)
        indexes = {}
        for triangle in triangles:
            face=[]
            for i in triangle:
                joint,pos,n,rgba,uv = vertices[i]
                if joint!=section or rgba!=(255,255,255,255):
                    raise ValueError('Unexpected OBJ_LARRY vertex')
                face.append((*pos,*n,*uv))
            for tile,part in segments(face):
                refs=[]
                for point in part:
                    p,n = point[:3],point[3:6]
                    uv = (point[6]-tile,point[7])
                    key = tuple(round(v,5) for v in (*p,*n,*uv))
                    if key not in indexes:
                        indexes[key] = len(raw)
                        raw.append((p,n,uv,(0,0,0,255)))
                    refs.append(indexes[key])
                for j in range(1,len(refs)-1):
                    tri = refs[0],refs[j+1],refs[j]
                    if len(set(tri))==3:
                        faces.append(tri)
    return raw,faces,split


def generate_model(directory, size):
    points,faces,split = mesh(directory,size)
    # The original base and the additive lighting have different tints.
    # Keep the directional component in the colour stream for the turn.
    texture = [[(round(r*.81),round(g*.93),b) for r,g,b in row]
               for row in w.cmpr('larry_block_'+size)]
    payload,vertex = rigid_blob(points,faces,texture)
    data = bytearray(payload)
    src,_,operand,combine,_,scale = unpack_from('<6I',data,0x834)
    if src&15!=3 or operand or combine&0xffff or scale&0xffff:
        raise ValueError('Expected Gold item combiner')
    # PICA multiply-add. Colour = base * primary.a + primary.rgb.
    pack_into('<I',data,0x834,(src&~0xfff)|3)
    pack_into('<I',data,0x83c,operand|0x20)
    pack_into('<I',data,0x840,combine|8)
    pack_into('<I',data,0x6bc,crc32(data[0x7a4:0x84c]))
    data.extend(bytes(-len(data)%32))
    rest = len(data)
    for p,n,uv,rgba in points:
        data.extend(pack('<4f',p[0],p[2],n[0],n[2]))
    effect = len(data)
    for row in w.cmpr('boss_obj_eff_base'):
        data.extend(bytes(c for rgb in row for c in rgb))
    tex = directory['Textures','boss_obj_eff_ind']
    base = tex+w.u(w.data,tex+16)
    if w.get(tex+28,'HHI')!=(32,32,1):
        raise ValueError('Unexpected magic distortion')
    for y in range(32):
        for x in range(32):
            data.append(w.data[base+32*(y//4*4+x//8)+8*(y%4)+x%8])
    if len(data)-effect!=64*64*3+32*32:
        raise ValueError('Unexpected projected texture size')
    data.extend(bytes(-len(data)%128))
    pack_into('<I',data,12,len(data))
    pack_into('<I',data,0x4b7c,len(data)-0x4b78)
    return bytes(data),(len(data),vertex,len(points),split,rest,effect)


def generate(output=OUTPUT):
    dest=Path(output)
    dest.mkdir(parents=True,exist_ok=True)
    directory = source()
    lines=[]
    for key,size in zip(NAMES,('M','L')):
        turn,period,scale = tracks(directory,size)
        data,metadata = generate_model(directory,size)
        save(dest/(key+'.bcres'),data)
        lines.append('    {"%s","Item/%s",%s},' % (key,key,','.join(map(str,metadata))))
    header = ['#pragma once','namespace larry_blocks {',
              f'static constexpr unsigned turn={turn}, period={period}, repeats={int(scale)};',
              'static constexpr Mesh meshes[]={',*lines,'};','} // namespace larry_blocks','']
    save(dest/'WiiLarryBlocksData.hpp','\n'.join(header))
    return list(NAMES)


if __name__=='__main__':
    generate()
