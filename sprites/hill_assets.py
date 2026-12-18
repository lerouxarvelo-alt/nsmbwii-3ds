"""Convert the player's rolling hills to immutable native Gold model resources."""
from hashlib import sha256
from math import floor
from pathlib import Path
from struct import pack_into

if __package__:
    from .clamp_assets import mirrored_faces, rgb565
    from .rigid_assets import rigid_blob
    from .rider_assets import OBJECT, OUTPUT, load_wii, save, w
else:
    from clamp_assets import mirrored_faces, rgb565
    from rigid_assets import rigid_blob
    from rider_assets import OBJECT, OUTPUT, load_wii, save, w

SOURCES = {
    "circle_ground": "4922cf74507f86797b64b745fd7d1a18b57b5da9e22e7364fcb6b59bda4ba10c",
    "circle_ground_chika": "ba839dacad5c7e2c9d292a1df241fb2a52dcefcf63ecab637c1affd308dbfd8d",
    "circle_ground_koopa": "89b353ff69c235497e9c36d36ac752a8bf709fcd4fb065440b4dd4717ed95be4",
}
# Preserve Wii type order including the custom-radius reference mesh.
MODELS = (
    ("circle_ground", "_TEST", "WiiHillTest"),
    ("circle_ground", "_S", "WiiHillS"),
    ("circle_ground", "_M", "WiiHillM"),
    ("circle_ground", "_L", "WiiHillL"),
    ("circle_ground_chika", "", "WiiHillCave"),
    ("circle_ground_koopa", "_S", "WiiHillLavaS"),
    ("circle_ground_koopa", "_M", "WiiHillLavaM"),
    ("circle_ground_koopa", "_L", "WiiHillLavaL"),
)


def xyz(data):
    """Expand each flat GX XY array for the common XYZ reader in memory."""
    raw = bytearray(data)
    w.load(data)
    for group, _, model in w.brres(data):
        if not group.startswith("3DModel"):
            continue
        for p in w.groups(model, 2).values():
            flags, kind, div, stride, count = w.get(p+20, "IIBBH")
            if flags == 1:
                continue
            if flags or kind not in (3, 4):
                raise ValueError("Unexpected XY vertex array")
            start = p+w.u(data,p+8)
            pack_into(">I", raw, p+8, len(raw)-p)
            pack_into(">I", raw, p+20, 1)
            raw[p+29] = stride*3//2
            for i in range(start, start+stride*count, stride):
                raw += data[i:i+stride]+bytes(stride//2)
    return bytes(raw)


def piece(model, polygon, texture, repeat_v):
    """Clip repeat seams before wrapping U or V to Gold's clamped sampler."""
    src, triangles = w.vertices(model, polygon)
    coords = [(*pos, *(normal or (0.,0.,1.)), *uv, *color)
              for _,pos,normal,color,uv in src]
    points, faces, by_key = [], [], {}
    for a,b,c in triangles:
        for face in mirrored_faces([coords[a],coords[c],coords[b]]):
            u = floor(min(p[6] for p in face))
            v = floor(min(p[7] for p in face)) if repeat_v else 0
            ids = []
            for p in face:
                uv = (p[6]-u, max(0.,min(1.,p[7]-v)))
                color = tuple(round(c) for c in p[8:12])
                key = (*[round(c,5) for c in p[:6]+uv], *color)
                if key not in by_key:
                    by_key[key] = len(points)
                    points.append((p[:3],p[3:6],uv,color))
                ids.append(by_key[key])
            if len(set(ids))==3:
                faces.append(tuple(ids))
    if not points or not faces:
        raise ValueError("Empty hill model")
    blob, _ = rigid_blob(points,faces,texture)
    return blob, len(points)


def generate(output=OUTPUT):
    output = Path(output)
    output.mkdir(parents=True,exist_ok=True)
    lines = ["#pragma once", "namespace wii_hills {", "static constexpr Mesh meshes[]={"]
    for key,suffix,short in MODELS:
        raw = (OBJECT/(key+".arc")).read_bytes()
        if sha256(raw).hexdigest()!=SOURCES[key]:
            raise ValueError("Unexpected Wii Object/"+key+".arc")
        data = load_wii(raw)["g3d/"+key+".brres"]
        w.load(xyz(data))
        model = next(m for g,n,m in w.brres(data) if g.startswith("3DModel") and n==key+suffix)
        lava = key=="circle_ground_koopa"
        for part in range(2 if lava else 1):
            # The volcanic mesh uses the inner stone disk and an outer ring.
            poly = 1-part if lava else 0
            tex = "ishi_base" if lava and part==1 else key
            name = short+("Base" if part==1 else "")
            blob, count = piece(model, poly, rgb565(tex), tex!="circle_ground" and tex!="circle_ground_koopa")
            save(output/(name+".bcres"),blob)
            lines.append('    {"%s","Item/%s",%d,%d},' % (name,name,len(blob),count))
    lines += ["};", "} // namespace wii_hills\n"]
    save(output/"WiiHillData.hpp","\n".join(lines))


if __name__=="__main__":
    generate()
