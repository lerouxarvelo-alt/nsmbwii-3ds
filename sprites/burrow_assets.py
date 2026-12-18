"""Build the recessed rolling pipes from the private Wii course and BRRES data."""
from hashlib import sha256
from math import cos, sin, pi
from pathlib import Path
from struct import unpack_from

if __package__:
    from . import hill_assets, pipe_assets
    from .rigid_assets import rigid_blob
    from .rider_assets import OBJECT, OUTPUT, load_wii, save, w
else:
    import hill_assets, pipe_assets
    from rigid_assets import rigid_blob
    from rider_assets import OBJECT, OUTPUT, load_wii, save, w
import wii

MODELS = (
    ("circle_ground_holeD", "WiiBurrowMeadow", "75ee01316d11a412091f52233643e2c311672ee6b22c56f6358958c70e8b1930"),
    ("circle_ground_holeD8", "WiiBurrowEight", "208ad935fca45f3f89da1e5e31f4104c6a7c4c74e8f184b201cd6520fed85152"),
    ("circle_ground_holeD_chika", "WiiBurrowRock", "e7c1d8c8909eeef2456d60d9fea47ef356b77b84690b1654a8a61f89aee94d8d"),
)


def mask(texture):
    """Keep GX's transparent cutouts when drawing on the opaque terrain pass.
    Convert a run of equal alpha-test results to one UV clip rectangle.
    """
    p = w.idx[texture]
    width, height, kind = w.get(p+28, "HHI")
    if kind != 5 or width != 32:
        raise ValueError("Expected a Wii RGB5A3 cutout")
    raw = w.get(p+w.u(w.data,p+16), str(width*height)+"H")
    pixels = w.rgb5a3(texture)
    spans = {}
    rectangles = []
    for y in range(height+1):
        start = None
        current = {}
        if y < height:
            for x in range(width+1):
                opaque = False
                if x < width:
                    sample = raw[((y//4)*(width//4)+x//4)*16+(y%4)*4+x%4]
                    opaque = sample >= 0x4000
                if opaque:
                    if start is None:
                        start = x
                elif start is not None:
                    current[start,x] = spans.pop((start,x), y)
                    start = None
        for (left,right),top in spans.items():
            rectangles.append((left/width,right/width,top/height,y/height))
        spans = current
    padded = 1 << (height-1).bit_length()
    return pixels + [pixels[-1]]*(padded-height), rectangles, height/padded


def clip(poly, channel, edge, keep):
    result = []
    for i,b in enumerate(poly):
        a = poly[i-1]
        first = keep*(a[channel]-edge)
        last = keep*(b[channel]-edge)
        if first*last < 0:
            t = first/(first-last)
            result.append(tuple(x+t*(y-x) for x,y in zip(a,b)))
        if last >= 0:
            result.append(b)
    return result


def notch(model, texture):
    surface, regions, ratio = mask(texture)
    vertices, faces = w.vertices(model, 1)
    pts = [(*p,*(n or (0.,0.,1.)),*uv,*col) for _,p,n,col,uv in vertices]
    mesh, triangles, seen = [], [], {}
    for a,b,c in faces:
        for left,right,top,bottom in regions:
            poly = [pts[a],pts[c],pts[b]]
            for idx,pos,sign in ((6,left,1),(6,right,-1),(7,top,1),(7,bottom,-1)):
                poly = clip(poly,idx,pos,sign)
                if len(poly)<3:
                    break
            else:
                ids=[]
                for v in poly:
                    key=tuple(round(t,5) for t in v)
                    if key not in seen:
                        seen[key] = len(mesh)
                        mesh.append((v[:3],v[3:6],(v[6],v[7]*ratio),tuple(round(n) for n in v[8:])))
                    ids.append(seen[key])
                for j in range(2,len(ids)):
                    tri=(ids[0],ids[j-1],ids[j])
                    if len(set(tri))==3:
                        triangles.append(tri)
    if not triangles or len(mesh)>65535:
        raise ValueError("Invalid pipe-hill cutout topology")
    return rigid_blob(mesh, triangles, surface)[0], len(mesh)


def pipes(count):
    """The same two original pipe parts rotate rigidly with the wheel.
    Combine them in bind space. Their Wii radii are 336 and 328 units.
    """
    raw = (OBJECT/'obj_dokan.arc').read_bytes()
    if sha256(raw).hexdigest() != pipe_assets.SOURCE:
        raise ValueError("Expected Wii USA Rev 2 Object/obj_dokan.arc")
    data = load_wii(raw)["g3d/obj_dokan.brres"]
    w.load(data)
    models={n:p for g,n,p in w.brres(data) if g.startswith('3DModels')}
    mesh, triangles = [], []
    for name, radius in (("obj_dokan_A",336.),("obj_dokan_B",328.)):
        vertices, faces = w.vertices(models[name],0)
        for i in range(count):
            theta=2*pi*i/count
            co,si=cos(theta),sin(theta)
            first=len(mesh)
            for _,(x,y,z),(nx,ny,nz),rgba,(u,v) in vertices:
                y+=radius
                mesh.append(((co*x-si*y,si*x+co*y,z),
                             (co*nx-si*ny,si*nx+co*ny,nz),
                             (max(.008,min(.992,u)),max(.008,v)),rgba))
            triangles.extend((first+a,first+c,first+b) for a,b,c in faces)
    return rigid_blob(mesh, triangles, pipe_assets.texture(0), prelit=False)[0], len(mesh)


def placements():
    for stage,area,parts,layers in wii.iter_areas():
        entries={r[8]:r for r in wii.rows(parts[6],20)}
        for row in wii.rows(parts[7],16,b'\xff'*4):
            t,x,y=unpack_from('>3H',row)
            if t not in (355,360):
                continue
            d=unpack_from('>I',row,8)[0]
            exit_id=(d>>8)&15
            if exit_id not in entries:
                raise ValueError(f"Missing pipe exit {stage} {exit_id}")
            world,level=map(int,stage.split('-'))
            kind=1 if t==360 else 2 if (d>>20)&1 else 0
            yield (world<<8|level,area-1,row[12],x+8,y+400,d,kind,row[13],row[6])


def build(destination=OUTPUT):
    destination=Path(destination)
    destination.mkdir(parents=True,exist_ok=True)
    lines=['#pragma once','namespace wii_burrow {','static constexpr Art assets[]={']

    def emit(name,geom):
        blob,n=geom
        save(destination/(name+'.bcres'),blob)
        lines.append('    {"%s","Item/%s",%d,%d},' % (name,name,len(blob),n))

    for i,(key,base,digest) in enumerate(MODELS):
        raw=(OBJECT/(key+'.arc')).read_bytes()
        if sha256(raw).hexdigest()!=digest:
            raise ValueError("Expected Wii USA Rev 2 Object/"+key+'.arc')
        data=load_wii(raw)['g3d/'+key+'.brres']
        w.load(hill_assets.xyz(data))
        model=next(m for g,n,m in w.brres(data) if g.startswith('3DModel') and n==key)
        surface='circle_ground_chika' if i==2 else 'circle_ground'
        tex=w.rgb5a3(surface) if i==2 else hill_assets.rgb565(surface)
        emit(base, hill_assets.piece(model,2 if i==2 else 0,tex,i==2))
        emit(base+"Rim",notch(model,surface.replace('_chika','')+'_hole'+('_chika' if i==2 else '')+'_nuki'))
        if i==2:
            emit(base+'Floor',hill_assets.piece(model,0,tex,True))
    emit("WiiBurrowPipe",pipes(1))
    emit("WiiBurrowPipes",pipes(8))
    lines+=['};','static constexpr Site sites[]={']
    records=list(placements())
    if sorted(r[6] for r in records)!=[0,1,2]:
        raise ValueError("Expected all three rolling pipe hills")
    lines.extend('    {'+','.join(map(str,r))+'},' for r in records)
    lines+=['};','} // namespace wii_burrow','']
    save(destination/'WiiBurrowData.hpp','\n'.join(lines))


if __name__=='__main__':
    build()
