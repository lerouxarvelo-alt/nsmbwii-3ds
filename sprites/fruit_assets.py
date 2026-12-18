"""Build two private item models and the original room-specific berry positions."""
import hashlib

if __package__:
    from .rider_config import OBJECT, OUTPUT
else:
    from rider_config import OBJECT, OUTPUT

import motion
import wii_mesh
from wii import load_wii, iter_areas
from struct import unpack_from

FRUIT = "e178945201d2f2a3a69fb6da669404edb6c3036c94ddee78c10e04159b434c59"


def locations():
    points = []
    for name, area, blocks, _ in iter_areas():
        world, stage = map(int, name.split("-"))
        key = world << 8 | stage
        for offset in range(0, len(blocks[7]) - 15, 16):
            sprite, x, y, _, _, settings = unpack_from(">HHHBBI", blocks[7], offset)
            if sprite == 357:
                if settings & 15:
                    raise ValueError("Unexpected cookie sprite in " + name)
                points.append((key, area - 1, x + 8, y + 8))
    if len(points) != 34:
        raise ValueError("Expected 34 Wii berry placements")
    return sorted(points)


def build_fruit(model_blob, save, compact, affine, scale, matrix, quat):
    result = ["#pragma once", "namespace riding {",
              "struct FruitPoint { unsigned short key, area, x, y; };",
              "static constexpr FruitPoint berries[]={"]
    points = locations()
    result.extend("    {0x%04x,%d,%d,%d}," % row for row in points)
    result.append("};")
    for source, dest in (("fruit", "WiiBerry"), ("I_yoshi_egg", "WiiPrize")):
        raw = (OBJECT / (source + ".arc")).read_bytes()
        fruit = source == "fruit"
        if fruit and hashlib.sha256(raw).hexdigest() != FRUIT:
            raise ValueError("Unexpected fruit.arc")
        model, = load_wii(raw).values()
        wii_mesh.load(model)
        index = next(p for g, _, p in wii_mesh.brres(model) if g.startswith("3DModels"))
        verts, tris = wii_mesh.vertices(index, 0)
        image = wii_mesh.rgb5a3(source) if fruit else wii_mesh.cmpr("I_yoshi_egg.0")
        stream = []
        for _, pos, normal, colour, uv in verts:
            uv = tuple(min(.99, max(.01, 1 - abs((x % 2) - 1))) for x in uv)
            stream.append((pos, normal, uv, colour))
        payload, _ = model_blob(stream, [(a, c, b) for a, b, c in tris], image)
        save(OUTPUT / (dest + ".bcres"), payload)
        result.append(f"static constexpr unsigned {dest}Size={len(payload)}, {dest}Count={len(verts)};")
        if not fruit:
            continue
        track = next(p for g, n, p in wii_mesh.brres(model) if g.startswith("AnmChr") and n == "wait")
        clip = motion.Clip(model[track:], player=False)
        assert clip.end == 60
        result.append("static constexpr short fruitIdle[][12]={")
        for frame in range(clip.end):
            row = clip.at("fruit_model", frame)
            xf = affine(scale(matrix(quat(row[3:6])), row[:3]), row[6:])
            result.append("    {" + ",".join(map(str, compact(xf))) + "},")
        result.append("};")
    result += ["} // namespace riding", ""]
    save(OUTPUT / "WiiFruitData.hpp", "\n".join(result))
    print("Built", len(points), "fruit placements, idle track and reward egg")
