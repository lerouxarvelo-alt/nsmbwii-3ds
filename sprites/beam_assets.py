"""Generate the three-bone Wii t51 beam and its character palettes."""
from hashlib import sha256
from pathlib import Path
from struct import pack_into,unpack_from
from zlib import crc32

if __package__:
    from .beam_lighting import compile_beam,scene_files
    from .clamp_assets import mirrored_faces
    from .icicle_assets import intensity,colors
    from .rider_assets import OBJECT,OUTPUT,clips,load_wii,save,w
    from .rigid_assets import rigid_blob
else:
    from beam_lighting import compile_beam,scene_files
    from clamp_assets import mirrored_faces
    from icicle_assets import intensity,colors
    from rider_assets import OBJECT,OUTPUT,clips,load_wii,save,w
    from rigid_assets import rigid_blob
import wii

SOURCE="7691ff8a46e45a3d0289a3a2e97f4ab0ae3b71612f19af8db0b4d438067ab876"
KEYS=("WiiBeam0","WiiBeam1")


def sites():
    """Number the two simultaneous mechanisms independently in each room."""
    placements=[]
    for stage in ("01-02","02-04"):
        world,level=map(int,stage.split("-"))
        files=load_wii(wii.STAGE/(stage+".arc"))
        for area in (1,2):
            zone_count={}
            course=files["course/course%d.bin"%area]
            scenes={row[12]:unpack_from(">H",row,8)[0]
                    for row in wii.rows(wii.blocks(course)[9],24)}
            for row in wii.rows(wii.blocks(course)[7],16,b"\xff"*4):
                t,x,y,flags,data,zone,layer=unpack_from(">4HIBB",row)
                if t!=51:
                    continue
                slot=zone_count.get(zone,0)
                if data or flags or layer or slot>=len(KEYS):
                    raise ValueError("Unexpected t51 variant")
                scene=(0,1,16).index(scenes[zone])
                placements.append((world*256+level,area-1,zone,x+112,y,slot,scene))
                zone_count[zone]=slot+1
    if len(placements)!=5:
        raise ValueError("Incomplete beam placements")
    return placements


def channels(model):
    """TEV adds environment intensity times base alpha to diffuse times base."""
    mat=w.groups(model,8)["mat_remo_lift"]
    start=mat+w.u(w.data,mat+48)
    names=[w.string(w.data,p+w.s(w.data,p)) for p in range(start,start+4*52,52)]
    if names!=["remo_lift.0","lm_01mo","lm_02mo","remo_lift_env"]:
        raise ValueError("Unexpected beam samplers")
    if (w.get(start+24,"II")!=(2,2) or colors(mat)[0]!=(255,)*4 or
        w.get(mat+0x1b0+3*20,"5f")!=(1.,1.,-20.,0.,0.)):
        raise ValueError("Unexpected beam material")
    if any(v for row in intensity(names[2]) for v in row):
        raise ValueError("Unexpected second diffuse light")
    atlas=[]
    alpha=[]
    for i in range(3):
        name="remo_lift.%d"%i
        p=w.idx[name]
        if w.get(p+28,"HHI")!=(64,32,5):
            raise ValueError("Unexpected palette dimensions")
        atlas.extend(w.rgb5a3(name))
        offset=p+w.u(w.data,p+16)
        image=[[0]*64 for _ in range(32)]
        for y in range(0,32,4):
            for x in range(0,64,4):
                for j,texel in enumerate(w.get(offset,"16H")):
                    image[y+j//4][x+j%4]=255 if texel&32768 else round((texel>>12)*255/7)
                offset+=32
        alpha.append(image)
    # Power-of-two atlas. Fourth bank is never selected.
    atlas.extend(atlas[:32])
    return atlas,alpha


def mesh(model):
    atlas,alpha=channels(model)
    source,triangles=w.vertices(model,0)
    if len(source)!=568 or len(triangles)!=634:
        raise ValueError("Unexpected beam geometry")
    points,faces,stops,original=[],[],[],[]
    # The Wii root yaw sends (x,y,z) to (z,y,-x).
    coords=[(z,y,-x,nz,ny,-nx,u,v) for _,(x,y,z),(nx,ny,nz),_,(u,v) in source]
    for bone in range(3):
        memo={}
        for a,b,c in triangles:
            if source[a][0]!=bone:
                continue
            if source[b][0]!=bone or source[c][0]!=bone:
                raise ValueError("Unexpected blended joint")
            for face in mirrored_faces([coords[a],coords[c],coords[b]]):
                ids=[]
                for pt in face:
                    u,v=[1-abs(x%2-1) for x in pt[6:]]
                    u=min(63.5/64,max(.5/64,u))
                    v=min(31.5/32,max(.5/32,v))
                    key=tuple(round(x,7) for x in pt[:6]+(u,v))
                    if key not in memo:
                        memo[key]=len(points)
                        points.append((pt[:3],pt[3:6],(u,v*.25),(255,255,255,0)))
                        shine=[image[int(v*32)][int(u*64)] for image in alpha]
                        original.append((*pt[:3],v*.25,*shine))
                    ids.append(memo[key])
                if len(set(ids))==3:
                    faces.append(tuple(ids))
        stops.append(len(points))
    standard,_=rigid_blob(points,faces,atlas)
    data=bytearray(standard)
    # Source color = texture, primary, primary alpha. PICA MULADD.
    src,regs,operand,combine,constant,scale=unpack_from("<6I",data,0x834)
    if src&15!=3 or operand or combine&0xffff or scale&0xffff:
        raise ValueError("Expected the static material combiner")
    pack_into("<I",data,0x834,(src&~0xfff)|3)
    pack_into("<I",data,0x83c,operand|0x200)
    pack_into("<I",data,0x840,combine|8)
    pack_into("<I",data,0x6bc,crc32(data[0x7a4:0x84c]))
    return bytes(data),stops,original


def generate(output=OUTPUT):
    output=Path(output)
    output.mkdir(parents=True,exist_ok=True)
    raw=(OBJECT/"remo_lift.arc").read_bytes()
    if sha256(raw).hexdigest()!=SOURCE:
        raise ValueError("Expected the original Wii remo_lift.arc")
    data=load_wii(raw)["g3d/remo_lift.brres"]
    w.load(data)
    model=next(m for g,n,m in w.brres(data) if g.startswith("3DModels") and n=="remo_lift")
    if list(w.groups(model,1))!=["skl_root","mark","gear"]:
        raise ValueError("Unexpected beam skeleton")
    clip=clips(data)["change_mark"]
    blob,stops,points=mesh(model)
    scene_data=compile_beam(scene_files())
    glow=intensity("remo_lift_env")
    if len(glow)!=32 or len(glow[0])!=32:
        raise ValueError("Unexpected environment sampler dimensions")
    reflection=[round(x*255) for row in glow for x in row]
    entries=sites()
    def flt(x):
        return "%.8ff"%x
    def nums(a):
        return ",".join(map(str,a))
    lines=["#pragma once","namespace wii_beam {",
           "struct Site {unsigned key,area,zone,x,y,slot,scene;};",
           "constexpr Site sites[]={"+",".join("{"+nums(q)+"}" for q in entries)+"};",
           "struct Mesh {const char* name;const char* path;};",
           'constexpr Mesh meshes[]={'+",".join('{"%s","Item/%s"}'%(k,k)
                  for k in KEYS)+"};",
           "constexpr unsigned meshBytes=%d,pointCount=%d;"%(len(blob),len(points)),
           "constexpr unsigned ends[]={"+nums(stops)+"};",
           "struct Rest {float x,y,z,v;unsigned char alpha[3];};",
           "constexpr Rest vertex[]={"]
    for x,y,z,v,*alpha in points:
        lines.append("{"+nums(map(flt,(x,y,z,v)))+",{"+nums(alpha)+"}},")
    lines+=["};","struct Transition {float scale,gear;};","constexpr Transition badge[]={"]
    for t in range(11):
        scale=clip.at("mark",t)[0]
        gear=clip.at("gear",t)[6]
        lines.append("{%s,%s},"%(flt(scale),flt(gear)))
    lines+=["};","constexpr unsigned char environment[]={"+nums(reflection)+"};",
            "struct Ray {float x,y,z;unsigned char rgb[3];};",
            "struct Lamp {unsigned char ambient[3];Ray fill,shine,rim;};",
            "constexpr Lamp lamps[]={"]
    for ambient,*rays in scene_data:
        values=[nums(map(flt,direction))+",{"+nums(tint)+"}" for direction,_,tint in rays]
        lines.append("{{"+nums(ambient)+"},"+",".join("{"+s+"}" for s in values)+"},")
    lines+=["};","}"]
    for key in KEYS:
        save(output/(key+".bcres"),blob)
    save(output/"WiiBeamData.hpp","\n".join(lines)+"\n")
    return len(blob),stops,entries


if __name__=="__main__":
    print(generate())
