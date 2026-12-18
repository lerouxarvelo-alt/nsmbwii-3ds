"""Rebuild Gold models for controlled rides and rotating platforms from local disc data."""
import argparse
from math import ceil, cos, floor, pi, sin, sqrt
import os
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
BASE = HERE.parent.parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(BASE / "course"), str(BASE / "sprites")]
from rider_assets import model_blob, save, w
from rider_config import OBJECT
from rotors import LEVELS, TAG, specs
from wii import blocks, load_wii


def split(face, axis, k):
    """Split a face at a repeat/mirror boundary to avoid atlas smearing."""
    left, right = [], []
    p = face[-1]
    for v in face:
        if (p[axis] - k) * (v[axis] - k) < 0:
            t = (k - p[axis]) / (v[axis] - p[axis])
            mid = tuple(a + (b - a) * t for a, b in zip(p, v))
            left.append(mid)
            right.append(mid)
        if v[axis] <= k:
            left.append(v)
        if v[axis] >= k:
            right.append(v)
        p = v
    return [f for f in (left, right) if len(f) >= 3]


def patches(face):
    faces = [face]
    for axis in (0, 1):
        values = [v[axis] for v in face]
        for k in range(floor(min(values)) + 1, ceil(max(values))):
            faces = [part for f in faces for part in split(f, axis, k)]
    return faces


def rgb565(name):
    """Decode opaque RGB565 TEX0 blocks in Wii 4x4 tile order."""
    pos = w.idx[name]
    width, height, fmt = w.get(pos + 28, "HHI")
    if fmt != 4 or (width | height) & 3:
        raise ValueError("Expected tiled RGB565")
    offset = pos + w.u(w.data, pos + 16)
    texture = [[None] * width for _ in range(height)]
    for y in range(0, height, 4):
        for x in range(0, width, 4):
            for i, px in enumerate(w.get(offset, "16H")):
                r, g, b = px >> 11, px >> 5 & 63, px & 31
                texture[y + i // 4][x + i % 4] = (r * 8 + (r >> 2), g * 4 + (g >> 4), b * 8 + (b >> 2))
            offset += 32
    return texture


class Mesh:
    def __init__(self, size):
        self.width, self.height = size
        self.texture = [[(0, 0, 0)] * self.width for _ in range(self.height)]
        self.vertices = []
        self.index = {}
        self.triangles = []

    def face(self, vertices):
        ids = []
        for v in vertices:
            if v not in self.index:
                self.index[v] = len(self.vertices)
                self.vertices.append(v)
            ids.append(self.index[v])
        for i in range(2, len(ids)):
            tri = (ids[0], ids[i - 1], ids[i])
            if len(set(tri)) == 3:
                self.triangles.append(tri)

    def add(self, mesh, group, name, x, y, mirror=True):
        fmt = w.u(w.data, w.idx[name] + 32)
        tex = {4: rgb565, 5: w.rgb5a3, 14: w.cmpr}[fmt](name)
        width, height = len(tex[0]), len(tex)
        assert x + width <= self.width and y + height <= self.height
        for j, row in enumerate(tex):
            self.texture[j + y][x:x + width] = row
        points, triangles = w.vertices(mesh, group)
        raw = [uv + pos + normal + tint for _, pos, normal, tint, uv in points]
        if name == "env_silver_neji":
            # Gold's single UV channel samples the Wii fastener's silver
            # environment map via its original vertex normals.
            raw = [(.5 * (1 + n[0]), .5 * (1 - n[1])) + pos + n + tint
                   for _, pos, n, tint, _ in points]
        elif name in ("cube_kinoko", "cube_kinoko_green"):
            # The original diffuse term uses an intensity map on top of
            # white spots. Tints on the centre fan of the L model are
            # zero (light map disabled). Feed the donor's lit shader
            # the diffuse term only, avoiding a second dark edge falloff.
            def diffuse(tint):
                v = tint[0]
                level = 255 if not v else round(255 * (v / 255) ** .34)
                return (level, level, level, tint[3])
            raw = [uv + pos + n + diffuse(tint) for _, pos, n, tint, uv in points]

        def coord(val, tile, width, origin, extent):
            local = val - tile
            if mirror and tile & 1:
                local = 1 - local
            return (origin + min(width - .5, max(.5, local * width))) / extent

        for i, j, k in triangles:
            # The Wii strip decoder returns the opposite winding from PICA.
            for face in patches([raw[i], raw[k], raw[j]]):
                a, b = (floor(sum(p[key] for p in face) / len(face)) for key in (0, 1))
                converted = []
                for p in face:
                    uv = (coord(p[0], a, width, x, self.width),
                          coord(p[1], b, height, y, self.height))
                    converted.append((p[2:5], p[5:8], uv, tuple(round(c) for c in p[8:])))
                self.face(converted)

    def export(self, path):
        blob, start = model_blob(self.vertices, self.triangles, self.texture)
        if start + 36 * len(self.vertices) > len(blob):
            raise ValueError("Unexpected item vertex range")
        save(path, blob)
        return len(blob), len(self.vertices)


def chain(count):
    # The Wii source is a repeated, translucent rectangle. Gold's donor
    # shader is opaque. Keep the IA8 intensity and cut out its transparent
    # corners and centre in geometry, including the two interlocking ends.
    pos = w.idx["M_lift_huriko_kusari"]
    if w.get(pos + 28, "HHI") != (16, 8, 3):
        raise ValueError("Unknown chain texture")
    start = pos + w.u(w.data, pos + 16)
    mesh = Mesh((16, 8))
    for i in range(128):
        x = i % 4 + 4 * (i // 16 % 4)
        y = i // 4 % 4 + 4 * (i // 64)
        value = w.data[start + i * 2 + 1]
        mesh.texture[y][x] = (value,) * 3
    # Read the two-component vertex array of the flat link itself.
    at = w.B("lift_huriko_kusari", 2)
    if w.get(at + 20, "2I2BH") != (0, 3, 11, 4, 4):
        raise ValueError("Unknown lift_huriko chain dimensions")
    pitch, radius = [v / 2048 for v in w.get(at + w.u(w.data, at + 8), "2h")]
    for n in range(count):
        def panel(x0, x1, y0, y1, y2, y3):
            def vertex(x, y):
                p = (pitch * (n + x / 16), radius * (y / 4 - 1), 0)
                uv = ((.5 + 15 * x / 16) / 16, (.5 + 7 * y / 8) / 8)
                return p, (0, 0, 1), uv, (255,) * 4
            mesh.face([vertex(x0, y0), vertex(x1, y1), vertex(x1, y2), vertex(x0, y3)])
        panel(0, 2, 3, 2.8, 5.2, 5)
        panel(2, 4, 2.8, 0, 8, 5.2)
        panel(4, 5, 0, 0, 8, 8)
        panel(5, 11, 0, 0, 2.8, 2.8)
        panel(5, 11, 5.2, 5.2, 8, 8)
        panel(11, 12, 0, 0, 8, 8)
        panel(12, 14, 0, 2.8, 5.2, 8)
        panel(14, 16, 2.8, 3, 5, 5.2)
    return mesh


def assets(source):
    def load(file):
        data, = load_wii(source / (file + ".arc")).values()
        w.load(data)
    load("lift_huriko")
    for suffix in ("S", "M"):
        mesh = Mesh((64, 32))
        mesh.add("lift_huriko_" + suffix, 0, "M_lift_huriko", 0, 0, False)
        mesh.add("lift_huriko_ring_" + suffix, 0, "M_lift_huriko_tomegu", 32, 0, False)
        yield "Deck" + suffix, mesh
    mesh = Mesh((64, 32))
    mesh.add("lift_huriko_tomegu", 1, "M_lift_huriko", 0, 0, False)
    mesh.add("lift_huriko_tomegu", 0, "M_lift_huriko_tomegu", 32, 0, False)
    yield "Anchor", mesh
    for count in (14, 23, 33):
        yield "Chain" + str(count), chain(count)
    load("obj_gear")
    for suffix, groups in (("S", (4, 0, 2, 1)), ("L", (4, 0, 3, 2))):
        # Preserve all four opaque materials including the bevels, hubs
        # and outer teeth. The optional projected shadow uses an alpha
        # layer that has no equivalent on the Gold item shader.
        mesh = Mesh((512, 256))
        for i, (x, y) in enumerate(((256, 0), (0, 0), (384, 0), (416, 0))):
            mesh.add("obj_gear_" + suffix, groups[i], "obj_gear" + str(i), x, y, i != 1)
        yield "Gear" + suffix, mesh
    load("cube_kinoko")
    for suffix, face in (("S", "cube_kinoko"), ("L", "cube_kinoko_green")):
        mesh = Mesh((256, 128))
        name = "cube_kinoko_" + suffix
        mesh.add(name, 0, face, 0, 0, False)
        mesh.add(name, 1, "env_silver_neji", 128, 0, False)
        yield "Cube" + suffix, mesh


def outline(teeth, radius):
    """Trace the union of the central drum and the rotating 48x40 teeth."""
    step = 2 * pi / teeth
    inner = sqrt(radius * radius - 24 * 24)
    for i in range(teeth):
        s, c = sin(i * step), cos(i * step)
        for x, y in ((-24, inner), (-24, radius + 32), (24, radius + 32), (24, inner)):
            yield c * x + s * y, c * y - s * x
        if teeth == 4:
            angle = (i + .5) * step
            yield radius * sin(angle), radius * cos(angle)


def build(folder, header, objects=OBJECT, stage=None):
    stage = stage or Path(os.environ.get("NSMBW_STAGE", BASE / "private" / "Stage"))
    output = ['#pragma once', '// Generated from local Wii stage and BRRES data.',
              'namespace wii_rotor {', f'constexpr unsigned tag={TAG}u;',
              'static constexpr Asset art[]={']
    folder.mkdir(parents=True, exist_ok=True)
    header.parent.mkdir(parents=True, exist_ok=True)
    for key, mesh in assets(objects):
        name = "TwinRotor" + key
        size, count = mesh.export(folder / (name + ".bcres"))
        output.append(f'    {{"{name}", "Item/{name}", {size}, {count}}},')
    output.append('};')
    for key, (name, count) in zip(LEVELS, (("decks", 14), ("gears", 20), ("cubes", 12))):
        data = load_wii(stage / (key + ".arc"))["course/course1.bin"]
        rows = list(specs(key, blocks(data)[7]))
        if len(rows) != count:
            raise ValueError("Unexpected number of " + name)
        output.append(f'static constexpr Definition {name}[]={{')
        for row in rows:
            output.append('    {' + ','.join(map(str, row)) + '},')
        output.append('};')
    for name, teeth, radius in (("smallRim", 4, 72), ("largeRim", 8, 120)):
        output.append(f'static constexpr Point {name}[]={{')
        for x, y in outline(teeth, radius):
            output.append(f'    {{{x:.6f}f,{y:.6f}f}},')
        output.append('};')
    output.append('}')
    save(header, '\n'.join(output) + '\n')


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True, help="Destination romfs/Model/Item")
    parser.add_argument("--header", type=Path, required=True, help="Destination RotorAssets.hpp")
    parser.add_argument("--objects", type=Path, default=OBJECT)
    parser.add_argument("--stage", type=Path)
    args = parser.parse_args()
    build(args.out, args.header, args.objects, args.stage)
