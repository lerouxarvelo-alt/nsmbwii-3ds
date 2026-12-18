"""Build Wii lava-jet placement and render data for the private campaign."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
from struct import pack_into, unpack_from

if __package__:
    from .rider_assets import OBJECT, OUTPUT, load_wii, model_blob, save, w
else:
    from rider_assets import OBJECT, OUTPUT, load_wii, model_blob, save, w

import wii
import gold

SOURCE = "dff91e1c20be916dc595913bba738544b3409c15d22c7db509627d9c9e3e508f"
ROOMS = {("08-01",1):18, ("08-05",1):8, ("08-07",1):18,
         ("08-07",2):14, ("09-06",1):16}


def placements(stage,area):
    name = f"course/course{area}.bin"
    src = wii.blocks(load_wii(wii.STAGE/(stage+".arc"))[name])
    result = []
    for row in wii.rows(src[7],16,b"\xff"*4):
        kind,x,y,d = unpack_from(">3H2xI",row)
        if kind == 268:
            result.append((x,y,row[12],d))
    if len(result) != ROOMS[stage,area]:
        raise ValueError(f"Unexpected jet count in {stage} area {area}")
    return sorted(result)


def field(name):
    """Return a wrapping sampler for a Wii GX I8 mask."""
    tex = w.idx[name]
    width,height,kind = w.get(tex+28,"HHI")
    assert kind == 1
    base = tex+w.u(w.data,tex+16)

    def sample(u,v):
        x,y = round(u*width)%width,round(v*height)%height
        return w.data[base+((y//4)*(width//8)+x//8)*32+(y%4)*8+x%8]/255

    return sample


def material():
    """Bake the source color and translucency masks into a Gold ETC1 surface."""
    lava = field("wmy_mg_lava")
    grad = field("wmy_mg_gradation3")
    flame = field("wmy_mg_fire01")
    wisp = field("wmy_mg_fire02")

    def color(x,y):
        u,v = x/128,y/128
        k = lava(u,v)
        hot = max(0,min(1,(k-.16)*2.1))
        plume = flame(u,2*v)
        tip = grad(u,v)
        edge = wisp(u,2*v)
        # The original opaque core interpolates 0xcf4500 -> 0xfe7400.
        # Fold its outer additive material into the highlights.
        r = 207+47*hot+30*edge+26*tip
        g = 69+47*hot+(76*hot+34*tip+47*edge)*plume
        b = 14*hot+42*hot*hot*plume+23*tip
        return tuple(round(min(255,c)) for c in (r,g,b))

    return [[color(x,y) for x in range(128)] for y in range(128)]


def geometry():
    raw = (OBJECT/"firepillar.arc").read_bytes()
    if sha256(raw).hexdigest()!=SOURCE:
        raise ValueError("Expected the Wii USA revision 2 firepillar.arc")
    data = load_wii(raw)["g3d/firepillar.brres"]
    w.load(data)
    mdl = next(p for g,n,p in w.brres(data) if g.startswith("3DModels"))
    srt = next(p for g,n,p in w.brres(data) if n=="firepillar_loop")
    assert w.get(srt+32,"HH")==(300,2)
    assert w.get(srt+0xb8,"ff")==(300.,-1.)
    assert w.get(srt+0xd8,"ff")==(300.,-2.)
    bones = w.groups(mdl,1)
    mat = w.get(bones["firepillar"]+112,"12f")
    crest = w.get(bones["ef_firepillar"]+112,"12f")[7]
    rows,tri = w.vertices(mdl,0)
    assert (len(rows),len(tri))==(293,440)
    vertices = []
    for _,xyz,norm,rgba,uv in rows:
        def transform(point,last):
            return tuple(sum(a*b for a,b in zip(mat[i:i+4],(*point,last))) for i in (0,4,8))
        vertices.append((transform(xyz,1),transform(norm,0),uv,rgba))
    payload,at = model_blob(vertices,[(a,c,b) for a,b,c in tri],material())
    return payload,at,crest,[v[2] for v in vertices]


def generate():
    payload,at,tip,uv = geometry()
    OUTPUT.mkdir(parents=True,exist_ok=True)
    save(OUTPUT/"WiiLavaJet.bcres",payload)
    text = ["#pragma once",'#include "WiiLavaJet.hpp"',"namespace wii_lava {",
            f"constexpr unsigned size={len(payload)}, start={at}, count={len(uv)};",
            f"constexpr float crest={tip:.6f}f;",
            "constexpr short scroll[]={",
            ",".join(str(round(v*8192))for pair in uv for v in pair),
            "};","constexpr Jet jets[]={"]
    for stage,area in ROOMS:
        world,level = map(int,stage.split("-"))
        for x,y,z,d in placements(stage,area):
            text.append("{%d,%d,%d,%d,%d,%d},"%(world<<8|level,area-1,z,x+8,y+8,d))
    text += ["};","}",""]
    save(OUTPUT/"WiiLavaJetData.hpp","\n".join(text))
    print("Wii lava jets",sum(ROOMS.values()),"placements,",len(payload),"bytes")



# Gold's standing jump peaks 64 pixels above a rib. Give the two
# low straights 24 pixels of clearance for the final double-height jets.
RAILS = {
    7584:944, 8656:944, 7792:928, 8704:928,
    8960:944, 9184:944, 8976:944, 9168:944,
}


def raise_rails(data):
    found = set()
    result = bytearray(data)
    for pos in range(0,len(result),20):
        x,y = unpack_from("<HH",data,pos)
        if x not in RAILS or y not in (RAILS[x],RAILS[x]-24):
            continue
        found.add(x)
        pack_into("<H",result,pos+2,RAILS[x]-24)
    if found!=set(RAILS):
        raise ValueError("Expected both final Bone Coaster paths in 8-7")
    return bytes(result)


def patch_course(data,stage):
    """Remove only converted fireball fallbacks. Preserve unrelated actors."""
    files = gold.load_gold(data)
    for level,area in ROOMS:
        if level!=stage:
            continue
        key = f"course/course{area}.bin"
        parts = gold.blocks(files[key])
        if stage=='08-07' and area==2:
            parts[14] = raise_rails(parts[14])
        stock = Counter((x,y-(8 if d&1 else 0),z,1+((d>>8)&3))
                        for x,y,z,d in placements(stage,area))
        kept = []
        for row in wii.rows(parts[7],24,b"\xff"*4):
            kind,x,y,d = unpack_from("<3H2xI",row)
            ident = (x,y,row[16],d)
            if kind==35 and stock[ident]>0:
                stock[ident]-=1
                continue
            kept.append(row)
        if sum(stock.values()) not in (0,ROOMS[stage,area]):
            raise ValueError("Partial lava-jet conversion in "+stage)
        parts[7] = b"".join(kept)+b"\xff"*4
        if not any(unpack_from("<H",row)[0]==35 for row in kept):
            parts[8] = b"".join(r for r in wii.rows(parts[8],4) if unpack_from("<H",r)[0]!=35)
        files[key] = gold.rebuild(parts)
    return gold.sarc(files)


def install(romfs, generated=OUTPUT):
    romfs=Path(romfs)
    updated={}
    for stage in sorted({s for s,_ in ROOMS}):
        path = romfs/"Course"/("W"+stage+".sarc")
        updated[path] = patch_course(path.read_bytes(),stage)
    item = romfs/"Model/Item/WiiLavaJet.bcres"
    item.parent.mkdir(parents=True,exist_ok=True)
    updated[item]=(Path(generated)/item.name).read_bytes()
    for path,blob in updated.items():
        if not path.exists() or path.read_bytes()!=blob:
            path.write_bytes(blob)


if __name__=="__main__":
    import sys
    if len(sys.argv)==2:install(Path(sys.argv[1]))
    else:generate()
