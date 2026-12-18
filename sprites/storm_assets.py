"""Convert the Wii environmental wind animation for the 2-4 controller."""
from hashlib import sha256
from struct import pack_into, unpack_from
from pathlib import Path
import sys

if __package__:
    from .rider_config import PROJECT, TOOLS, OBJECT, OUTPUT
else:
    from rider_config import PROJECT, TOOLS, OBJECT, OUTPUT

sys.path[:0] = [str(PROJECT / "course"), str(TOOLS)]
try:
    import wii
    import wii_mesh as mesh
finally:
    del sys.path[:2]

SOURCE = "ac610daff44c1a9ea3db540e32e45fd4e8df64c453a76ec22ae769ee7bc0b9ac"


def texture(brres):
    """Pack six Wii IA8 frames into one 128x64 RGBA4 texture."""
    mesh.load(brres)
    frames = [mesh.idx[f"wny_wind.{i}"] for i in range(6)]
    atlas = bytearray(128 * 64 * 2)
    for frame, pos in enumerate(frames):
        if mesh.get(pos + 28, "HHI") != (64, 64, 3):
            raise ValueError("Expected a 64x64 IA8 wind frame")
        data = pos + mesh.u(brres, pos + 16)
        # The retail archive still marks its prototype frames in the alpha
        # channel. Each pair has identical intensity data. Use the first
        # alpha mask of each pair where the label is uniformly 232, then
        # interpolate over the marks from adjacent cloud samples.
        other = frames[frame % 3]
        mask = other + mesh.u(brres, other + 16)
        if brres[data+1:data+8192:2] != brres[mask+1:mask+8192:2]:
            raise ValueError("Unexpected wind frame pair")
        def src(x, y):
            offset = 32 * (y // 4 * 16 + x // 4) + 2 * (y % 4 * 4 + x % 4)
            return brres[mask + offset]
        def opacity(x, y):
            a = src(x, y)
            if a != 232:
                return a
            top, bottom = y - 1, y + 1
            while top > 0 and src(x, top) == 232:
                top -= 1
            while bottom < 63 and src(x, bottom) == 232:
                bottom += 1
            return (src(x, top) * (bottom - y) + src(x, bottom) * (y - top)) / (bottom - top)
        for y in range(32):
            for x in range(32):
                block = data + 32 * (y // 2 * 16 + x // 2)
                index = block + (y % 2) * 16 + (x % 2) * 4
                intensity = sum(brres[index + 1 + t] for t in (0, 2, 8, 10))
                alpha = sum(opacity(2*x + i, 2*y + j) for i in (0, 1) for j in (0, 1))
                a = round(15 * alpha / 300)
                if a > 15:
                    raise ValueError("Unexpected opaque texel in wind frame")
                c = round(15 * intensity / 1020)
                col = x + (frame % 4) * 32
                row = y + (frame // 4) * 32
                offset = (row // 8 * 16 + col // 8) * 64
                for i in range(3):
                    offset += ((col >> i & 1) | ((row >> i & 1) << 1)) << (2 * i)
                pack_into("<H", atlas, 2 * offset, 0x1110 * c + a)
    return bytes(atlas)


def generate(output=OUTPUT):
    raw = (OBJECT / "env_wind.arc").read_bytes()
    if sha256(raw).hexdigest() != SOURCE:
        raise ValueError("Expected a Wii USA revision 2 env_wind.arc")
    brres = wii.load_wii(raw)["g3d/env_wind.brres"]
    pat = next(p for g, name, p in mesh.brres(brres)
               if g == "AnmTexPat(NW4R)" and name == "ef_wind")
    if unpack_from(">HH", brres, pat + 48) != (6, 1):
        raise ValueError("Unexpected Wii wind frame count")
    data = texture(brres)
    course = wii.load_wii(wii.STAGE / "02-04.arc")
    sprites = wii.blocks(course["course/course1.bin"])[7]
    controllers = [unpack_from(">I", row, 8)[0] for row in wii.rows(sprites, 16, b"\xff" * 4)
                   if unpack_from(">H", row)[0] == 90]
    if controllers != [0x45000002]:
        raise ValueError("Unexpected 2-4 wind controller")
    lines = ["#pragma once", "namespace wii_storm {",
             f"constexpr unsigned flags=0x{controllers[0]:08x};",
             "alignas(4) static const unsigned char frames[]={"]
    lines += [",".join(map(str, data[i:i+32])) + "," for i in range(0, len(data), 32)]
    lines += ["};", "}", ""]
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    (output / "WiiStormData.hpp").write_text("\n".join(lines))
    print("2-4 wind controller, six environmental frames,", len(data), "bytes")


if __name__ == "__main__":
    generate()
