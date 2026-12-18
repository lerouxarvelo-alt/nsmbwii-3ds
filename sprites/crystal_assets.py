"""Convert the original Wii crystal bodies and their reflection samplers.

The only files emitted are into the selected local build cache. Keep generated
models, palette data and stage-specific tables out of source distributions.
"""
from hashlib import sha256
from math import floor
from pathlib import Path
from struct import pack_into, unpack_from
from zlib import crc32

if __package__:
    from .clamp_assets import mirrored_faces, rgb565
    from .rider_assets import OBJECT, OUTPUT, load_wii, save, w
    from .rigid_assets import rigid_blob
    from .icicle_assets import colors, intensity
else:
    from clamp_assets import mirrored_faces, rgb565
    from rider_assets import OBJECT, OUTPUT, load_wii, save, w
    from rigid_assets import rigid_blob
    from icicle_assets import colors, intensity
import wii

BASENAME = "lift_zen_chika_pori"
SOURCE = "3c8c7d796842d85c4c086b4f1bc46a091d93d958bb5859d21a60942350e657fc"
SIZES = ((192,160),(256,160),(336,96))
KEYS = ("WiiCrystalS","WiiCrystalM","WiiCrystalL","WiiCrystalR")


def placements():
    """Join the eight 1-2 t361 bodies to t96 by source zone and link ID."""
    area = load_wii(wii.STAGE/"01-02.arc")["course/course2.bin"]
    pivots, shapes = {}, {}
    for raw in wii.rows(wii.blocks(area)[7],16,b"\xff"*4):
        t,x,y,d,z,layer = unpack_from(">3H2xIBB",raw)
        if t not in (96,361):
            continue
        if z or layer or raw[6:8] != bytes(2):
            raise ValueError("Unexpected conditional crystal")
        tag = d & 255
        if t==96:
            if d & 0xffffef00 != 0x10310000:
                raise ValueError("Unsupported swing flags")
            # The t96 Wii actor has (+8,-8) spawn offsets on the X,Y axes.
            # This is also the center of Gold's native CenterSwing actor.
            pivots[tag] = (x+8,y+8,d)
        else:
            if d & 0xfffffc00 != 0x01000000:
                raise ValueError("Unknown crystal material")
            shapes[tag] = (x,y,min(2,(d>>8)&3))
    if sorted(shapes)!=list(range(1,9)) or sorted(pivots)!=sorted(shapes):
        raise ValueError("Unpaired or missing 1-2 crystals")
    for tag in sorted(shapes):
        x,y,size = shapes[tag]
        px,py,d = pivots[tag]
        width,height = SIZES[size]
        # The default and reversed medium bodies need different moving
        # reflections, even when they share an original display list.
        model = 3 if size==1 and d&4096 else size
        yield px,py,x+width//2,y+height//2,width//2,height//2,model,d


def ice_block():
    """Find the moving Ice Flower block, including its original rotation ID."""
    area = load_wii(wii.STAGE/"01-02.arc")["course/course2.bin"]
    found = []
    for raw in wii.rows(wii.blocks(area)[7],16,b"\xff"*4):
        t,x,y,d,z,layer = unpack_from(">3H2xIBB",raw)
        if t == 255 and (d >> 8) & 15 == 15:
            if z or layer or d & 0xfffff000 or not 1 <= d & 255 <= 8:
                raise ValueError("Unknown moving Ice Flower block")
            found.append(((d & 255)-1,x+8,y+8))
    if len(found) != 1:
        raise ValueError("Expected one crystal Ice Flower")
    return found[0]


def indexed(name):
    """GX CI8 with RGB5A3 palette in 8 x 4 tiles."""
    base = w.idx[name]
    palette = w.idx[name+"_pl"]
    if w.get(base+28,"HHI")!=(64,64,9) or w.get(palette+24,"IH")!=(2,64):
        raise ValueError("Unexpected reflection map")
    table = w.get(palette+w.u(w.data,palette+16),"64H")
    if any(k<32768 for k in table):
        raise ValueError("Translucent reflection map")
    def pixel(x,y):
        p=base+w.u(w.data,base+16)
        q=w.data[p+(y//4*8+x//8)*32+y%4*8+x%8]
        return tuple(((table[q]>>i)&31)*255//31 for i in (10,5,0))
    return [[pixel(x,y) for x in range(64)]for y in range(64)]


def channels(model):
    """Both GX stages use TEX * REG, with the second added to the first."""
    atlas = [[None]*256 for _ in range(256)]
    mats = list(w.groups(model,8).values())
    scaling, gains = [], []
    for i,mat in enumerate(mats):
        sampler=mat+w.u(w.data,mat+48)
        textures=[w.string(w.data,p+w.s(w.data,p)) for p in (sampler,sampler+52)]
        if textures[1]!=("env_silver" if i==1 else "medal1_env"):
            raise ValueError("Unexpected secondary texture")
        shader=mat+w.u(w.data,mat+40)
        if w.data[shader+143:shader+153]!=bytes.fromhex("61c008f82f61c208f840"):
            raise ValueError("Unexpected GX color combiner")
        src=intensity(textures[0])
        if len(src)!=128 or len(src[0])!=128:
            raise ValueError("Unexpected base channel")
        reg,env,_=colors(mat)
        gains.append(env[:3])
        sx,sy,rot,tx,ty=w.get(mat+0x1b0,"5f")
        if rot or tx or ty:
            raise ValueError("Unexpected base UV transform")
        scaling.append((sx,sy))
        for y,row in enumerate(src):
            for x,a in enumerate(row):
                atlas[y+128*(i//2)][x+128*(i%2)] = tuple(round(c*a) for c in reg[:3])
    if len(mats)!=4:
        raise ValueError("Incomplete crystal")
    return atlas,scaling,gains


def mesh(model,atlas,scale):
    """Retain all four faceted draw lists and both their original channels."""
    pos=w.groups(model,0)["DrawOpa"]
    order={}
    while w.data[pos]==4:
        mat,poly=w.get(pos+1,'HH')
        order[mat]=poly
        pos+=8
    if len(order)!=4 or w.data[pos]!=1:
        raise ValueError("Unexpected opaque display list")
    points,faces,stops=[],[],[]
    for mat in range(4):
        source,triangles=w.vertices(model,order[mat])
        sx,sy=scale[mat]
        verts=[(*p,*n,u*sx,1+(v-1)*sy) for _,p,n,_,(u,v) in source]
        memo={}
        for a,b,c in triangles:
            for face in mirrored_faces((verts[a],verts[c],verts[b])):
                left=floor(min(pt[6] for pt in face))
                top=floor(min(pt[7] for pt in face))
                ids=[]
                for pt in face:
                    u=max(.5,min(127.5,(pt[6]-left)*128))
                    v=max(.5,min(127.5,(pt[7]-top)*128))
                    uv=((u+128*(mat%2))/256,(v+128*(mat//2))/256)
                    key=tuple(round(t,6) for t in pt[:6]+uv)
                    if key not in memo:
                        memo[key]=len(points)
                        points.append((pt[:3],pt[3:6],uv,(0,0,0,255)))
                    ids.append(memo[key])
                if len(set(ids))==3:
                    faces.append(tuple(ids))
        stops.append(len(points))
    standard,_=rigid_blob(points,faces,atlas)
    data=bytearray(standard)
    # Gold's last RGB combiner adds the projected, animated vertex channel
    # to the original I8 * REG0 base. Preserve the standard depth/alpha path.
    src,regs,operand,combine,constant,shift=unpack_from('<6I',data,0x834)
    if src&15 != 3 or combine&0xffff or shift&0xffff:
        raise ValueError("Expected a rigid unlit base")
    pack_into("<I",data,0x834,(src&~255)|3)  # tex0 + primary RGB
    pack_into("<I",data,0x840,combine|2)
    pack_into("<I",data,0x6bc,crc32(data[0x7a4:0x84c]))
    return bytes(data),stops


def generate(output=OUTPUT):
    output=Path(output)
    output.mkdir(parents=True,exist_ok=True)
    raw=(OBJECT/(BASENAME+".arc")).read_bytes()
    if sha256(raw).hexdigest()!=SOURCE:
        raise ValueError("Unexpected original crystal archive")
    data=load_wii(raw)["g3d/"+BASENAME+".brres"]
    w.load(data)
    idx={n:m for g,n,m in w.brres(data) if g.startswith("3DModel")}
    # The SRT0 translation curves for both axes share a two-key track
    # from zero to one. Each material uses this for reflection slot 1.
    a=w.idx[BASENAME]
    if w.get(a+32,"HH")!=(360,4) or w.get(a+40,"I")!=(1,):
        raise ValueError("Unexpected crystal animation")
    for _,p,_ in w.group(data,a+44):
        if w.get(p+4,"4I")!=(2,0,16,0xf7):
            raise ValueError("Unexpected animated material")
        for q in (p+20,p+24):
            t=q+w.u(data,q)
            if w.get(t,"H")!=(2,) or w.get(t+8,"2f")!=(0.,0.) or w.get(t+20,"2f")!=(360.,1.):
                raise ValueError("Unexpected reflection keyframes")
    out=["#pragma once","namespace wii_crystals {","static constexpr Site sites[]={"]
    for row in placements():
        out.append("    {"+",".join(map(str,row))+"},")
    out+=["};","static constexpr Block ice={%d,%d,%d};"%ice_block(),
          "static constexpr Mesh meshes[]={"]
    template=channels(idx[BASENAME+"L"])
    for i,s in enumerate("SMLM"):
        model=idx[BASENAME+s]
        if channels(model)!=template:
            raise ValueError("Crystal material mismatch")
        blob,ends=mesh(model,*template[:2])
        save(output/(KEYS[i]+".bcres"),blob)
        out.append('    {"%s","Item/%s",%d,{%s}},'%(KEYS[i],KEYS[i],len(blob),",".join(map(str,ends))))
    out+=["};","static constexpr unsigned char gain[4][3]={"]
    for rgb in template[2]:
        out.append("    {"+",".join(map(str,rgb))+"},")
    out+=["};"]
    for label,img in (("silver",rgb565("env_silver")),("medal",indexed("medal1_env"))):
        out.append("static constexpr unsigned char "+label+"[][3]={")
        for row in img:
            out.append("    "+",".join("{%d,%d,%d}"%color for color in row)+",")
        out.append("};")
    out+=["} // namespace wii_crystals",""]
    save(output/"WiiCrystalData.hpp","\n".join(out))


if __name__=="__main__":
    generate()
