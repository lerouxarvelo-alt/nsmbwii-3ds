"""Read the original underwater t317 texture, material and activation zones."""

from hashlib import sha256
from pathlib import Path
from struct import unpack_from
import sys

if __package__:
    from .rider_config import OBJECT, OUTPUT, PROJECT, TOOLS
else:
    from rider_config import OBJECT, OUTPUT, PROJECT, TOOLS

sys.path[:0] = [str(PROJECT / "course"), str(TOOLS)]
try:
    import wii
    import wii_mesh as mesh
finally:
    del sys.path[:2]

SOURCE = "da40c7dcf2fe0e9e199daf261438b9aeb514b48621c26407790563ea4f743d86"


def tev_color(data, address):
    # NW4R stores one pair of GX BP writes in each 20-byte entry.
    if data[address] != 0x61 or data[address + 5] != 0x61:
        raise ValueError("Missing GX register pair in ef_bubble")
    ar = mesh.u(data, address + 1)
    gb = mesh.u(data, address + 6)
    return ar & 255, (gb >> 12) & 255, gb & 255, (ar >> 12) & 255


def ia8(data):
    mesh.load(data)
    resources = {n: p for _, n, p in mesh.brres(data)}
    material = mesh.groups(resources["ef_bubble"], 8)["mat_ef_bubble"]
    colors = material + mesh.u(data, material + 60) + 32
    hi = tev_color(data, colors)
    lo = tev_color(data, colors + 20)
    if (hi[3], lo[3]) != (255, 0):
        raise ValueError("Unexpected bubble opacity registers")
    texture = resources["wmy_ef_bubble"]
    if unpack_from(">HHI", data, texture + 28) != (64, 64, 3):
        raise ValueError("Expected the Wii 64x64 IA8 map")

    # Preserve alpha and intensity at their original precision. Wii
    # 4x4 tiles become 3DS 8x8 Morton tiles. UV origin moves to bottom.
    base = texture + mesh.u(data, texture + 16)
    plane = bytearray(64 * 64 * 2)
    for y in range(64):
        for x in range(64):
            src = (y // 4 * 16 + x // 4) * 16 + y % 4 * 4 + x % 4
            dst = (y // 8 * 8 + x // 8) * 64
            for i in range(3):
                dst += ((x >> i & 1) | ((y >> i & 1) << 1)) << (2*i)
            plane[2*dst:2*dst+2] = data[base+2*src:base+2*src+2]
    return hi[:3], lo[:3], plane


def sites():
    # Only 1-4 is adapted. Do not change other courses with water.
    files = wii.load_wii((wii.STAGE / "01-04.arc").read_bytes())
    out = []
    for area in (1, 2):
        block = wii.blocks(files["course/course%d.bin" % area])[7]
        for row in wii.rows(block, 16, b"\xff"*4):
            sprite, flags, zone = unpack_from(">H6xIB", row)
            if sprite == 317:
                if flags:
                    raise ValueError("Unknown t317 settings")
                out.append((0x104, area - 1, zone))
    if len(set(out)) != 4:
        raise ValueError("Expected the four original 1-4 underwater controllers")
    return out


def generate(output=OUTPUT):
    raw = (OBJECT / "env_underwater.arc").read_bytes()
    if sha256(raw).hexdigest() != SOURCE:
        raise ValueError("Expected env_underwater.arc from the Wii USA revision 2 disc")
    high, low, texture = ia8(wii.load_wii(raw)["g3d/env_underwater.brres"])
    rooms = sites()
    lines = ["#pragma once", "namespace wii_sea_fx {", "static constexpr Site sites[]={"]
    lines += ["    {%d,%d,%d}," % row for row in rooms]
    lines += ["};", "static constexpr unsigned char light[]={%d,%d,%d};" % high,
              "static constexpr unsigned char shade[]={%d,%d,%d};" % low,
              "static const unsigned char mapIA8[]={"]
    lines += [",".join(map(str, texture[i:i+32])) + "," for i in range(0, len(texture), 32)]
    lines += ["};", "}", ""]
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    (output / "WiiSeaFoamData.hpp").write_text("\n".join(lines))
    print("1-4 bubbles,", len(rooms), "zones,", len(texture), "IA8 bytes")


if __name__ == "__main__":
    generate()
