"""Rebuild the sand pillar from the user's Wii Object/sandpillar.arc."""
from hashlib import sha256
from struct import unpack_from

if __package__:
    from .rider_assets import model_blob, load_wii, save, w, OBJECT, OUTPUT
else:
    from rider_assets import model_blob, load_wii, save, w, OBJECT, OUTPUT

SOURCE = "9587600460d7f1f97c131c2c80cb0b2e3e7b4cb44d8a7f1fbc57f60a6b2f8aa0"


def noise(name, dark, light):
    """Map the original tiled I8 signal through the material's two TEV colors."""
    node = w.idx[name]
    assert w.get(node + 28, "HHI") == (64, 64, 1)
    src = node + w.u(w.data, node + 16)
    output = [[None] * 64 for _ in range(64)]
    for tile_y in range(0, 64, 4):
        for tile_x in range(0, 64, 8):
            for index in range(32):
                k = w.data[src] / 255
                output[tile_y + index // 8][tile_x + index % 8] = tuple(
                    round(a + (b - a) * k) for a, b in zip(dark, light))
                src += 1
    return output


def generate():
    raw = (OBJECT / "sandpillar.arc").read_bytes()
    if sha256(raw).hexdigest() != SOURCE:
        raise ValueError("Expected the Wii USA revision 2 sandpillar.arc")
    mesh = load_wii(raw)["g3d/sandpillar.brres"]
    w.load(mesh)
    mdl = next(p for group, _, p in w.brres(mesh) if group.startswith("3DModels"))
    bones = w.groups(mdl, 1)
    # A two-row repeat gives the two scrolls a whole period without
    # changing the sampler state in the donor material.
    inner = noise("wmy_sandpillar01", (191, 114, 0), (255, 186, 77))
    outer = noise("wmy_sandpillar02", (217, 130, 0), (255, 186, 77))
    texture = [a + b for a, b in zip(inner, outer)] * 2
    vertices, triangles, offsets = [], [], []
    for group, bone in enumerate(("sandpillar_in", "sandpillar_out")):
        mat = unpack_from(">12f", mesh, bones[bone] + 112)
        rows, faces = w.vertices(mdl, group)
        base = len(vertices)
        for _, xyz, normal, rgba, (u, v) in rows:
            position = tuple(sum(a*b for a, b in zip(mat[i:i+4], (*xyz, 1))) for i in (0, 4, 8))
            # Gold's item material is opaque. Ease the otherwise transparent
            # lower rim into the inner column, and cap the wisps above the
            # crest where the Wii material fades to zero. The core still
            # moves in the opposite direction to this outer shell.
            if group:
                x, y, z = position
                blend = max(0, min(1, (y - 62) / 73))
                position = (x * (.78 + .19 * blend), min(y, 164 - abs(x) / 12),
                            z - (1 - blend) * 16)
            rgb = (255, 255, 255, rgba[3])
            uv = ((group + max(.01, min(.99, u))) * .5, max(.001, min(.499, v * .5)))
            offsets.append(round(uv[1] * 32768))
            vertices.append((position, normal, uv, rgb))
        triangles.extend((a + base, c + base, b + base) for a, b, c in faces)
    assert len(vertices)==129 and len(triangles)==196
    animation = next(p for g, n, p in w.brres(mesh) if g=="AnmTexSrt(NW4R)" and n=="sandpillar")
    assert w.get(animation+32, "HH")== (100, 2)
    assert w.get(animation+0xb0,"ff")== (100., 1.)
    assert w.get(animation+0xd0,"ff")== (100.,-1.)
    tip = w.get(bones["ef_sandpillar"] + 112, "12f")[7]
    payload, start = model_blob(vertices, triangles, texture)
    OUTPUT.mkdir(parents=True, exist_ok=True)
    save(OUTPUT / "WiiSand.bcres", payload)
    text = ["#pragma once", "namespace wii_geyser {",
            f"constexpr float tipHeight={tip:.6f}f;",
            f"constexpr unsigned fileSize={len(payload)}, vertexStart={start}, count={len(vertices)};",
            "constexpr unsigned short scroll[]={", ",".join(map(str,offsets)), "};","}", ""]
    save(OUTPUT / "WiiGeyserData.hpp", "\n".join(text))
    print("Sand pillar", len(vertices), "vertices,", len(triangles), "triangles,", len(payload), "bytes")


if __name__ == "__main__":
    generate()
