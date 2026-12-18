"""Build the private model pack for the four optional Wii boss encounters."""

import argparse
import hashlib
import json
import os
from pathlib import Path
from struct import unpack_from
import sys

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent.parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(PROJECT / "course"), str(PROJECT / "sprites")]

from rider_assets import (Rig, brres, compact, csv, model_blob,
                          motion, save, transform, w)
from rider_config import GOLD, OBJECT
from wii import load_wii


# Each polygon group refers to its source texture and location on the new atlas.
# The fixed parts keep the original rig's bind pose. The two characters get
# compressed pose samples from the local animation files for runtime skinning.
SPECS = {
    "Mage": (
        "kameck", "kameck", (128, 128),
        [("kameck", 0, 0, (0, 1, 2))],
        ("wait", "appear", "throw_st_wait", "throw_ed", "damage_s", "disappear_st"),
    ),
    "Junior": (
        "koopaJr", "koopaJr", (256, 256),
        # The bib and raised mask are alternate draw groups. Keep the bib
        # down so his face and the fire animation stay visible.
        [("koopaJr_body", 0, 0, (1, 2)), ("koopaJr_eye.0", 0, 128, (0,))],
        ("clown_wait", "clown_fire", "clown_damage_s", "clown_squat", "prov"),
    ),
    "Car": (
        "koopaJr_clown", "koopaJr_clown", (128, 64),
        [("jc_1500_all.0", 0, 0, (0, 6)), ("jc_1500_eye.0", 64, 0, (1,))], (),
    ),
    "Hull": (
        "koopa_clown", "koopa_clown", (128, 128),
        [("k_clown_1500_all.0", 0, 0, (0,)), ("k_clown_1500_eye.0", 0, 64, (1,))], (),
    ),
    "Ball": (
        "koopa_clown_bomb", "koopa_clown_bomb", (64, 32),
        [("bomb_body", 0, 0, (1,)), ("bomb_toge", 32, 0, (0,))], (),
    ),
    "Block": (
        "boss_kameck_block", "boss_kameck_block_M", (128, 64),
        [("M_boss_kameck_block_M", 0, 0, (0,))], (),
    ),
}


def rgb565(name):
    """Read the bomb's big-endian Wii RGB565 TEX0 in 4 by 4 texel groups."""
    offset = w.idx[name]
    width, height, fmt = w.get(offset + 28, "HHI")
    if fmt != 4 or (width | height) & 3:
        raise ValueError("Expected an RGB565 image")
    start = offset + w.u(w.data, offset + 16)
    image = [[None] * width for _ in range(height)]
    for top in range(0, height, 4):
        for left in range(0, width, 4):
            for i in range(16):
                value = w.H(w.data, start)
                start += 2
                r, g, b = value >> 11, value >> 5 & 63, value & 31
                image[top + i // 4][left + i % 4] = (
                    (r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))
    return image


def compose(first, second):
    """Multiply two affine transforms without allocating a fourth row."""
    extended = (*second, (0, 0, 0, 1))
    return tuple(tuple(sum(a * b for a, b in zip(r, c)) for c in zip(*extended))
                 for r in first)


class Skeleton(Rig):
    def __init__(self, data, model):
        self.joints = []
        self.inverse = {}
        self.weights = {}
        for name, off in w.groups(model, 1).items():
            index = w.u(data, off + 16)
            delta = w.s(data, off + 92)
            parent = w.u(data, off + delta + 16) if delta else None
            self.joints.append((name, index, parent, w.u(data, off + 20),
                                w.get(off + 32, "9f"), w.get(off + 112, "12f")))
            self.inverse[index] = tuple(w.get(off + 160 + 16 * i, "4f") for i in range(3))
        ptr = w.groups(model, 0).get("NodeMix")
        while ptr and data[ptr] != 1:
            op = data[ptr]
            if op == 5:
                ptr += 5
                continue
            if op != 3:
                raise ValueError(f"Unsupported NodeMix opcode {op}")
            index, count = unpack_from(">HB", data, ptr + 1)
            ptr += 4
            weights = [unpack_from(">Hf", data, ptr + 6 * i) for i in range(count)]
            if not weights or abs(sum(weight for _, weight in weights) - 1) > .001:
                raise ValueError(f"Invalid bind weights for matrix {index}")
            self.weights[index] = weights
            ptr += 6 * count

    def pose(self, clip, frame):
        result = self.at(clip, frame)
        for index, weights in self.weights.items():
            mixed = [(compose(result[bone], self.inverse[bone]), weight)
                     for bone, weight in weights]
            result[index] = tuple(
                tuple(sum(m[row][col] * weight for m, weight in mixed) for col in range(4))
                for row in range(3))
        return result


def coord(value, size, start, length):
    folded = 1 - abs(value % 2 - 1)
    return (start + min(size - .5, max(.5, folded * size))) / length


def model(spec, *, encode_pose=compact, frame_gap=4, bind_tick=0, make_model=model_blob):
    archive, name, (width, height), groups, tracks = spec
    data, = load_wii(OBJECT / (archive + ".arc")).values()
    entries = list(brres(data))
    w.load(data)
    mdl = next(offset for group, k, offset in entries if group.startswith("3D") and k == name)
    # Some files use the same name for a texture and the body mesh.
    w.idx[name] = mdl
    rig = Skeleton(data, mdl)
    clips = {k: motion.Clip(data[p:], player=False) for g, k, p in entries
             if g.startswith("AnmChr") and k in tracks}
    for track in tracks:
        if track not in clips or not 1 <= clips[track].end <= 65535:
            raise ValueError(f"{archive} has an invalid animation {track}")
    atlas = [[(255, 255, 255)] * width for _ in range(height)]
    vertices, triangles = [], []
    for texture, x, y, faces in groups:
        off = next(p for g, k, p in entries if g.startswith("Textures") and k == texture)
        w.idx[texture] = off
        tw, th, fmt = w.get(off + 28, "HHI")
        if x + tw > width or y + th > height:
            raise ValueError(f"Texture {texture} exceeds atlas size")
        image = {4: rgb565, 5: w.rgb5a3, 14: w.cmpr}[fmt](texture)
        for i, row in enumerate(image):
            atlas[y + i][x:x + tw] = row
        w.idx[name] = mdl
        for part in faces:
            mesh, faces3 = w.vertices(name, part)
            base = len(vertices)
            for bone, pos, normal, color, (s, t) in mesh:
                uv = coord(s, tw, x, width), coord(t, th, y, height)
                vertices.append((bone, pos, normal, color, uv))
            triangles.extend((base + a, base + c, base + b) for a, b, c in faces3)
    bind = rig.pose(clips[tracks[0]] if tracks else None, bind_tick)
    initial = [(transform(bind[j], v), transform(bind[j], n, False), uv, c)
               for j, v, n, c, uv in vertices]
    blob, start = make_model(initial, triangles, atlas)
    if not vertices or not triangles or start + 36 * len(vertices) > len(blob):
        raise ValueError(f"Invalid Gold vertex buffer for {name}")
    if not tracks:
        return blob, len(vertices), start, []

    bones = sorted({j for j, *_ in vertices})
    if len(bones) > 256:
        raise ValueError(f"Too many active joints in {name}")
    emit = ["static constexpr Vertex mesh[] = {"]
    for j, v, n, _, _ in vertices:
        xyz = [round(f * 256) for f in v]
        if max(map(abs, xyz)) > 32767:
            raise ValueError("Vertex exceeds signed Q8 range")
        normal = [max(-127, min(127, round(f * 127))) for f in n]
        emit.append("{{" + csv(xyz) + "},{" + csv(normal) + "}," + str(bones.index(j)) + "},")
    emit.extend(["};", "static constexpr unsigned joints=" + str(len(bones)) + ";",
                 "static constexpr short poses[][12]={"])
    motion_ranges, first = [], 0
    for track in tracks:
        clip = clips[track]
        frames = max(1, (clip.end + frame_gap - 1) // frame_gap)
        if first > 65535:
            raise ValueError(f"Animation range overflow for {name}")
        for i in range(frames + 1):
            mats = rig.pose(clip, i * clip.end / frames)
            emit.extend("{" + csv(encode_pose(mats[bone])) + "}," for bone in bones)
        motion_ranges.append((first, frames, clip.end))
        first += frames + 1
    emit.extend(["};", "static constexpr Clip motions[]={"])
    emit.extend("{" + csv(row) + "}," for row in motion_ranges)
    emit.append("};")
    return blob, len(vertices), start, emit


def build(out):
    out = Path(out)
    dest = out / "romfs" / "Model" / "Item"
    dest.mkdir(parents=True, exist_ok=True)
    if not OBJECT.is_dir() or not GOLD.is_dir():
        raise ValueError("Set NSMBW_OBJECT and NSMB2_ROMFS to the local game directories")
    header = ["#pragma once", "// Generated from local Wii and Gold inputs.",
              "namespace boss_assets {",
              "struct Vertex {short p[3]; signed char n[3]; unsigned char bone;};",
              "struct Clip {unsigned short start, steps, ticks;};"]
    report = {}
    for kind, spec in SPECS.items():
        blob, count, start, extra = model(spec)
        name = "TwinBoss" + kind
        save(dest / (name + ".bcres"), blob)
        header.extend(["namespace " + kind + " {",
                       f"static constexpr unsigned size={len(blob)}, count={count}, start={start};",
                       *extra, "}"])
        report[name] = {"bytes": len(blob), "vertices": count,
                        "sha256": hashlib.sha256(blob).hexdigest()}
    save(out / "BossAssets.hpp", "\n".join([*header, "}"]) + "\n")
    save(out / "boss-assets.json", json.dumps(report, indent=2) + "\n")
    return report


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--out", type=Path, default=os.getenv("NSMB_DUAL_OUT"))
    args = cli.parse_args()
    if args.out is None:
        cli.error("Specify --out or NSMB_DUAL_OUT for private generated files")
    for item, info in build(args.out).items():
        print(item, info["bytes"], "bytes")
