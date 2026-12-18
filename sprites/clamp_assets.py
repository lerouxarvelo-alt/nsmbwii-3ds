"""Compile Wii shell_fish.arc into four GPU-immutable Gold model resources.

The actor retains independent jaw, eye and tongue transforms. All art and
animation are read from the supplied archive, including the mirrored GX UVs.
"""
from hashlib import sha256
from struct import unpack_from

if __package__:
    from .flying_assets import Skeleton, compose
    from .rider_assets import OBJECT, OUTPUT, clips, compact, load_wii, model_blob, save, transform, w
else:
    from flying_assets import Skeleton, compose
    from rider_assets import OBJECT, OUTPUT, clips, compact, load_wii, model_blob, save, transform, w

SOURCE = "f292d2f099f0a78b44c7eda493cb0357cafc18f7122b756e15b56edb4cc23a4a"
MESHES = ("WiiClampLower", "WiiClampUpper", "WiiClampEye", "WiiClampTongue")
CLIPS = (("open", 105), ("close_signal", 150), ("close", 46))


def rgb565(name):
    start = w.idx[name]
    width, height, kind = w.get(start + 28, "HHI")
    if kind != 4 or width % 4 or height % 4:
        raise ValueError("Expected GX RGB565 sampler")
    base = start + w.u(w.data, start + 16)

    def pixel(x, y):
        group = y // 4 * (width // 4) + x // 4
        value, = w.get(base + group * 32 + (y % 4 * 4 + x % 4) * 2, "H")
        return ((value >> 11) * 255 // 31, ((value >> 5) & 63) * 255 // 63, (value & 31) * 255 // 31)

    return [[pixel(x, y) for x in range(width)] for y in range(height)]


def split_edge(a, b, axis, plane):
    t = (plane - a[axis]) / (b[axis] - a[axis])
    values = tuple(x + (y - x) * t for x, y in zip(a, b))
    return values[:axis] + (plane,) + values[axis+1:]


def mirrored_faces(face):
    # Clip along mirror boundaries before folding. Folding only the endpoints
    # would stretch a single texel across triangles with a wide UV range.
    faces = [face]
    for axis in (6, 7):
        out = []
        while faces:
            poly = faces.pop()
            first = min(v[axis] for v in poly)
            last = max(v[axis] for v in poly)
            plane = int(first // 1) + 1
            if last <= plane:
                out.append(poly)
                continue
            below, above = [], []
            for i, b in enumerate(poly):
                a = poly[i-1]
                if min(a[axis], b[axis]) < plane < max(a[axis], b[axis]):
                    v = split_edge(a, b, axis, plane)
                    below.append(v)
                    above.append(v)
                if b[axis] <= plane:
                    below.append(b)
                if b[axis] >= plane:
                    above.append(b)
            faces.extend([below, above])
        faces = out
    for poly in faces:
        for i in range(2, len(poly)):
            yield poly[0], poly[i-1], poly[i]


def piece(model, rig, joint):
    tongue = joint == 5
    image = rgb565("shell_fish_tongue") if tongue else w.rgb5a3("shell_fish_all")
    if tongue:
        image = [(row * 2) for row in image] * 2
    source, faces = w.vertices(model, 1 if tongue else 0)
    root = rig.joints[0][5]
    rest = tuple(root[i:i+4] for i in range(0, 12, 4))
    relative = compose(rig.inverse[joint], rest)
    coords = []
    for bone, pos, normal, color, uv in source:
        if tongue and bone == 0:
            pos = transform(relative, pos)
            normal = transform(relative, normal, False)
        if joint == 3:
            # In the Wii material black vertex colors turn off the environment
            # layer. Keep the eye sampler, including its tiny white highlight.
            color = (255, 255, 255, 255)
        coords.append((*pos, *normal, *uv, *color))
    points, triangles, indices = [], [], {}

    def vertex(v):
        uv = tuple(1 - abs((x % 2) - 1) for x in v[6:8])
        color = tuple(round(x) for x in v[8:12])
        key = (*[round(x, 5) for x in v[:6] + uv], *color)
        if key not in indices:
            indices[key] = len(points)
            points.append((v[:3], v[3:6], uv, color))
        return indices[key]

    for a, b, c in faces:
        if not tongue and source[a][0] != joint:
            continue
        if not tongue and (source[b][0] != joint or source[c][0] != joint):
            raise ValueError("Unexpected shell skinning")
        for face in mirrored_faces([coords[a], coords[c], coords[b]]):
            tri = tuple(vertex(v) for v in face)
            if len(set(tri)) == 3:
                triangles.append(tri)
    payload, _ = model_blob(points, triangles, image)
    return payload, len(points)


def placements():
    import wii
    for stage, key in (("01-04", 0x104), ("04-01", 0x401)):
        course = load_wii(wii.STAGE / (stage + ".arc"))["course/course2.bin"]
        for row in wii.rows(wii.blocks(course)[7], 16, b"\xff" * 4):
            kind, x, y, data, zone = unpack_from(">3H2xIB", row)
            if kind != 197:
                continue
            if data not in (2, 3, 0x12, 0x13):
                raise ValueError("Unknown Clampy content in " + stage)
            yield key, x, y, data, zone


def generate(output=OUTPUT):
    output.mkdir(parents=True, exist_ok=True)
    source = (OBJECT / "shell_fish.arc").read_bytes()
    if sha256(source).hexdigest() != SOURCE:
        raise ValueError("Expected Wii USA revision 2 Object/shell_fish.arc")
    data = load_wii(source)["g3d/shell_fish.brres"]
    w.load(data)
    model = next(o for g, n, o in w.brres(data) if g.startswith("3DModels"))
    rig = Skeleton(model)
    if [r[0] for r in rig.joints] != ["skl_root", "mouth_lower", "mouth_upper", "eye_left",
                                     "eye_right", "tangue", "tangue_end"]:
        raise ValueError("Unexpected Clampy skeleton")
    sites = sorted(placements())
    if sum(s[0] == 0x104 for s in sites) != 10 or len(sites) != 13:
        raise ValueError("Expected ten Clampys in 1-4 and three in 4-1")
    lines = ["#pragma once", "namespace wii_clamp {", "static constexpr Site sites[]={"]
    lines.extend("    {0x%x,%d,%d,0x%x,%d}," % s for s in sites)
    lines += ["};", "static constexpr Mesh meshes[]={"]
    for name, joint in zip(MESHES, (1, 2, 3, 5)):
        payload, vertices = piece(model, rig, joint)
        save(output / (name + ".bcres"), payload)
        lines.append('    {"%s","Item/%s",%d,%d},' % (name, name, len(payload), vertices))
    lines += ["};", "static constexpr Pose frames[]={"]
    motions = clips(data)
    for name, length in CLIPS:
        motion = motions[name]
        if motion.end != length:
            raise ValueError("Unexpected Clampy motion length")
        for t in range(length):
            sample = rig.sample(motion, t)
            bones = ["{" + ",".join(map(str, compact(sample[j]))) + "}" for j in range(1, 6)]
            tongue = sample[6]
            lines.append("    {{%s},%d,%d}," % (",".join(bones), round(tongue[0][3]*256),
                                                    round(tongue[1][3]*256)))
    lines += ["};", "}", ""]
    save(output / "WiiClampData.hpp", "\n".join(lines))


if __name__ == "__main__":
    generate()
