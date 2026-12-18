"""Convert the supplied Wii screw and mushroom parts to Gold model resources.

The three one-material objects keep their Wii diffuse maps and reflected UVs.
Gold's fixed material supports one texture. The view-dependent GX highlights
are sampled on the rest-pose normals and baked into the vertex colors.
"""
from hashlib import sha256
from pathlib import Path

if __package__:
    from .rigid_assets import rigid_blob
    from .clamp_assets import mirrored_faces, rgb565
    from .rider_assets import OBJECT, OUTPUT, load_wii, save, w
else:
    from rigid_assets import rigid_blob
    from clamp_assets import mirrored_faces, rgb565
    from rider_assets import OBJECT, OUTPUT, load_wii, save, w

HASHES = {
    "bolt": "f181c4b1b71e08559692d879590ecbf56b17bcc2f45fb6a50889147e6bbc975b",
    "lift_spin_kinoko": "585051bec929d18c86c38dc925bcb5ee4cf01e1c43be0083ef5dd4fdad749490",
}
MODELS = (("lift_spin_kinoko", "_A", "WiiBoltCap"),
          ("lift_spin_kinoko", "_B", "WiiBoltStem"), ("bolt", "", "WiiBolt"))


def intensity(name):
    """Read the tiled GX I8 and IA8 maps as (intensity,alpha)."""
    node = w.idx[name]
    width, height, kind = w.get(node + 28, "HHI")
    if kind not in (1,3):
        raise ValueError("Unexpected Wii intensity sampler")
    image = [[None]*width for _ in range(height)]
    block = 4 if kind==3 else 8
    p = node+w.u(w.data, node+16)
    for y in range(0,height,4):
        for x in range(0,width,block):
            for j in range(4*block):
                texel = (w.data[p+1],w.data[p]) if kind==3 else (w.data[p],255)
                image[y+j//block][x+j%block] = texel
                p += 2 if kind==3 else 1
    return image


def sample(image, n):
    u,v = (n[0]+1)*.5, (1-n[1])*.5
    return image[min(len(image)-1,max(0,int(v*len(image))))][
        min(len(image[0])-1,max(0,int(u*len(image[0]))))]


def byte(x):
    return min(255,max(0,round(x)))


def surface(part):
    if part=="WiiBolt":
        light,highlight = intensity("lm_01mo"),intensity("bolt_env")
        base = intensity("bolt")
        # The second light sampler is black in the source archive.
        if any(i for row in intensity("lm_02mo") for i,_ in row):
            raise ValueError("Unexpected second diffuse light")
        # TEV stage zero tints the intensity channel. Its alpha controls
        # the reflection in stage three. Keep the sources independent
        # until the last packing step to retain the embossed screw head.
        diffuse = [[tuple(byte(i*tint/255+a) for tint in (225,255,255))
                    for i,a in row] for row in base]
        def lighting(n):
            albedo,shine = sample(light,n)[0],sample(highlight,n)[0]
            return (byte((65*albedo+162*shine)/227),)*3
        return diffuse,lighting
    silver = rgb565("env_silver2")
    if part=="WiiBoltCap":
        highlight = intensity("env_highlight_3")
        def lighting(n):
            rgb = sample(silver,n)
            glint = sample(highlight,n)[0]
            return tuple(byte(lo+(255-lo)*c/255+glint) for lo,c in zip((0,76,20),rgb))
        return w.rgb5a3("M_kinoko_yoko_senter"),lighting
    if part!="WiiBoltStem":
        raise ValueError(part)
    return w.rgb5a3("M_spin_shadow"),lambda n:sample(silver,n)


def piece(model,part):
    diffuse,lighting = surface(part)
    vertices,faces = w.vertices(model,0)
    scale = w.get(w.B(model,1)+32,"3f")
    if scale != ((2.,)*3 if part=="WiiBoltStem" else (1.,)*3):
        raise ValueError("Unexpected source rest scale")
    source = [(*(p[i]*scale[i] for i in range(3)),*n,*uv,*lighting(n),255)
              for _,p,n,_,uv in vertices]
    points,triangles,ids = [],[],{}
    def vertex(value):
        uv = tuple(1-abs((x%2)-1) for x in value[6:8])
        color = tuple(byte(c) for c in value[8:12])
        key = (*[round(c,5) for c in value[:6]+uv],*color)
        if key not in ids:
            ids[key] = len(points)
            points.append((value[:3],value[3:6],uv,color))
        return ids[key]
    for a,b,c in faces:
        for face in mirrored_faces([source[a],source[c],source[b]]):
            indices = tuple(vertex(v) for v in face)
            if len(set(indices))==3:
                triangles.append(indices)
    blob,_ = rigid_blob(points,triangles,diffuse,prelit=False)
    return blob,len(points)


def generate(output=OUTPUT):
    output = Path(output)
    output.mkdir(exist_ok=True,parents=True)
    lines = ["#pragma once","namespace wii_bolts {","static constexpr Mesh meshes[]={"]
    for archive,suffix,key in MODELS:
        raw=(OBJECT/(archive+".arc")).read_bytes()
        if sha256(raw).hexdigest()!=HASHES[archive]:
            raise ValueError("Unexpected Wii Object/"+archive+".arc")
        data=load_wii(raw)["g3d/"+archive+".brres"]
        w.load(data)
        model=next(m for g,n,m in w.brres(data) if g.startswith("3DModel") and n==archive+suffix)
        blob,count=piece(model,key)
        save(output/(key+".bcres"),blob)
        lines.append('    {"%s","Item/%s",%d,%d},' % (key,key,len(blob),count))
    lines+=["};","} // namespace wii_bolts\n"]
    save(output/"WiiBoltData.hpp","\n".join(lines))


if __name__=="__main__":
    generate()
