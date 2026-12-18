"""Compile the ten 4-5 cloud blocks using the user's Wii and Gold archives.

The rigid cloud body and eyes have independent CHR0 tracks. Submit each as a
normal item mesh, avoiding writes to model memory while the GPU is using it.
The resulting data files are local build artifacts, never source assets.
"""
from hashlib import sha256
from struct import unpack_from

if __package__:
    from .flying_assets import Skeleton
    from .rider_assets import OBJECT, OUTPUT, compact, clips, load_wii, model_blob, save, w
else:
    from flying_assets import Skeleton
    from rider_assets import OBJECT, OUTPUT, compact, clips, load_wii, model_blob, save, w

SOURCE = "f64cfe41fdee3cbf590c8e7cbd89a13d0adbc24887e12e0f5a56327f8353aecd"
ITEMS = ("WiiCloudBlock", "WiiCloudEyes")


def mirror(i, n):
    j = i % (2 * n)
    return min(j, 2 * n - 1 - j)


def atlas(tex, eye):
    """Decode GX I8 or IA8, including both GX_MIRROR sampler axes."""
    obj = w.idx[tex]
    width, height, fmt = w.get(obj + 28, "HHI")
    if (width, height, fmt) != ((8, 16, 3) if eye else (32, 32, 1)):
        raise ValueError("Unrecognized cloud block texture")
    start = obj + w.u(w.data, obj + 16)
    stride = 2 if eye else 1
    block = 8 // stride
    out_width, out_height, ox, oy = (32, 64, 8, 32) if eye else (128, 64, 16, 16)

    def pixel(x, y):
        x = mirror(x - ox, width)
        y = mirror(y - oy, height)
        tile = y // 4 * (width // block) + x // block
        p = start + 32 * tile + stride * (y % 4 * block + x % block)
        intensity = w.data[p]
        if eye:
            # The eye layer rests on white cloud. Compose its source alpha
            # here so the model can share Gold's opaque ETC1 item material.
            intensity = 255 - ((255 - w.data[p+1]) * w.data[p] + 127) // 255
        return (intensity,) * 3

    image = [[pixel(x, y) for x in range(out_width)] for y in range(out_height)]
    return image, lambda s, t: ((s * width + ox) / out_width, (t * height + oy) / out_height)


def placements():
    import wii
    room = wii.blocks(load_wii(wii.STAGE / "04-05.arc")["course/course1.bin"])
    blocks = []
    for record in wii.rows(room[7], 16, b"\xff" * 4):
        kind, x, y, settings, zone = unpack_from(">3H2xIB", record)
        if kind == 370:
            if settings > 255 or zone > 1:
                raise ValueError("Unexpected cloud block settings")
            blocks.append((x, y, settings, zone))
    if len(blocks) != 10 or sum(b[3] for b in blocks) != 4:
        raise ValueError("Expected six main-route and four bonus-room cloud blocks")
    return sorted(blocks)


def generate(output=OUTPUT):
    output.mkdir(parents=True, exist_ok=True)
    blob = (OBJECT / "block_cloud.arc").read_bytes()
    if sha256(blob).hexdigest() != SOURCE:
        raise ValueError("Expected Wii USA revision 2 Object/block_cloud.arc")
    data = load_wii(blob)["g3d/block_cloud.brres"]
    w.load(data)
    model = next(o for g, n, o in w.brres(data) if g.startswith("3DModel"))
    rig = Skeleton(model)
    wait = clips(data)["wait"]
    if wait.end != 60 or len(rig.joints) != 2:
        raise ValueError("Unrecognized cloud block skeleton")
    out = ["#pragma once", "namespace wii_cloud {",
           "static constexpr Block blocks[]={"]
    out.extend("    {%d,%d,0x%02x,%d}," % block for block in placements())
    out += ["};", "static constexpr Mesh parts[]={"]
    for part, name in enumerate(ITEMS):
        points, faces = w.vertices(model, part)
        if any(j != part for j, *_ in points):
            raise ValueError("Cloud block mesh is no longer rigid")
        image, adapt = atlas("block_cloud_eye" if part else "block_cloud", part)
        vertices = [(p, n, adapt(*uv), color) for _, p, n, color, uv in points]
        payload, _ = model_blob(vertices, [(a, c, b) for a, b, c in faces], image)
        save(output / (name + ".bcres"), payload)
        out.append('    {"%s","Item/%s",%d,%d},' % (name, name, len(payload), len(points)))
    out += ["};", "static constexpr short pose[][2][12]={"]
    for frame in range(wait.end):
        matrices = rig.sample(wait, frame)
        values = ["{" + ",".join(map(str, compact(matrices[part]))) + "}" for part in range(2)]
        out.append("    {" + ",".join(values) + "},")
    out += ["};", "}", ""]
    save(output / "WiiCloudData.hpp", "\n".join(out))


if __name__ == "__main__":
    generate()
