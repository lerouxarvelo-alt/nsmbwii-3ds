"""Translate obj_waterfloat.arc and the 7-2 actor links supplied by the player."""
from hashlib import sha256
from math import ceil, cos, floor, hypot, pi, sin
from pathlib import Path
from struct import pack_into, unpack_from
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

SOURCE = "408fd4e5093e1dccc72b849966748b682e170cbff1e286d71e0b32ab0914e72d"


def texture_maps(data):
    """Read a grayscale channel and opacity from each original GX texture."""
    result = {}
    for group, name, pos in mesh.brres(data):
        if group != "Textures(NW4R)":
            continue
        width, height, fmt = mesh.get(pos + 28, "HHI")
        if (width, height) != (128, 128) or fmt not in (1, 3, 5):
            raise ValueError("Unexpected Wii water texture")
        base = pos + mesh.u(data, pos + 16)
        out = []
        for y in range(height):
            for x in range(width):
                if fmt == 1:
                    offset = (y // 4 * 16 + x // 8) * 32 + (y % 4) * 8 + x % 8
                    value, alpha = data[base + offset] / 255, 1
                else:
                    offset = (y // 4 * 32 + x // 4) * 16 + (y % 4) * 4 + x % 4
                    color = mesh.H(data, base + 2 * offset)
                    if fmt == 3:
                        value, alpha = (color & 255) / 255, (color >> 8) / 255
                    elif color & 32768:
                        value, alpha = (color & 31) / 31, 1
                    else:
                        value, alpha = (color & 15) / 15, ((color >> 12) & 7) / 7
                out.append((value, alpha))
        result[name] = out
    return result


def surface(model):
    """Project the front shell's original texture coordinates for the 3DS view."""
    rows, triangles = mesh.vertices(model, 1)
    w = max(abs(r[1][0]) for r in rows)
    h = max(abs(r[1][1]) for r in rows)
    projected = [(31.5 + 31 * x / w, 31.5 - 31 * y / h, u, v)
                 for _, (x, y, _), _, _, (u, v) in rows]
    pixels = {}
    for face in triangles:
        a, b, c = (projected[i] for i in face)
        ux, uy = b[0] - a[0], b[1] - a[1]
        vx, vy = c[0] - a[0], c[1] - a[1]
        det = ux * vy - uy * vx
        if abs(det) < 1e-6:
            continue
        for y in range(ceil(min(a[1], b[1], c[1])), floor(max(a[1], b[1], c[1])) + 1):
            for x in range(ceil(min(a[0], b[0], c[0])), floor(max(a[0], b[0], c[0])) + 1):
                dx, dy = x - a[0], y - a[1]
                k, l = (dx * vy - dy * vx) / det, (dy * ux - dx * uy) / det
                if k < 0 or l < 0 or k + l > 1:
                    continue
                pixels[x, y] = tuple(a[i] * (1-k-l) + k*b[i] + l*c[i] for i in (2, 3))
    return pixels


def atlas(data):
    """Combine the two translucent materials for Gold's simple renderer.

    Both shells use the same source maps. Use the round shell's projection
    on every frame and the source variants' 8x8, 5x10 or 10x5 extents
    when drawing. Approximate the SRT0 scroll with eight phases.
    """
    mesh.load(data)
    model = next(p for g, n, p in mesh.brres(data)
                 if g == "3DModels(NW4R)" and n == "obj_waterfloat01")
    maps = texture_maps(data)

    def sample(name, x, y):
        return maps["obj_waterfloat" + name][(int(y) & 127) * 128 + (int(x) & 127)]

    out = bytearray(256 * 128 * 2)
    shell = surface(model)
    if len(shell) < 2800:
        raise ValueError("Water surface is incomplete")
    for frame in range(8):
        a, b = cos(frame * pi / 4), sin(frame * pi / 4)
        for (x, y), (u, v) in shell.items():
            sx, sy = x * 2 + 1, y * 2 + 1
            dx = (sample("_ind01", sx+9*a, sy+12*b)[0] - .5) * 5
            dy = (sample("_ind02", sx-12*b, sy+9*a)[0] - .5) * 5
            edge, rim = sample("03", sx+dx, sy+dy)
            body, density = sample("04", sx, sy)
            ray, opacity = sample("01", 128*u+dx+7*b, 128*v+dy-7*a)
            glint = sample("02", sx-42+4*a, sy-37+3*b)[0] if x > 32 and y > 32 else 0
            sparkle = sample("02", 2*sx-8+dx, 2*sy-14+dy)[0] if x < 29 and y < 29 else 0
            shine = min(1, .16*glint + sparkle + ray*opacity*2)
            # Colors from the Wii material TEV registers. Back shell is
            # blue, front ring cyan and the caustics use reflected light.
            mix = min(1, .7*rim + .35*edge)
            red = min(255, 173*mix + 255*shine)
            green = min(255, 126 + 52*body + 129*mix + 200*shine)
            # Keep the player visible when crossing the lit edge and
            # feather the last texel at the low-resolution silhouette.
            coverage = min(1, max(.18, 31.25 - hypot(x - 31.5, y - 31.5)))
            alpha = coverage * min(.73, .27 + .54*density + .32*rim + .28*shine)
            rgba = round(red/17) << 12 | round(green/17) << 8 | 240 | round(15*alpha)
            col = x + (frame % 4)*64
            row = y + (frame // 4)*64
            offset = (row // 8 * 32 + col // 8) * 64
            for i in range(3):
                offset += ((col >> i & 1) | ((row >> i & 1) << 1)) << (2*i)
            pack_into("<H", out, offset * 2, rgba)
    return out


def links(data):
    balls, coins, by_id = [], [], {}
    for row in wii.rows(data, 16, b"\xff" * 4):
        t, x, y, d, z = unpack_from(">HHH2xIB", row)
        if t == 205:
            owner = d >> 24
            if owner:
                by_id[z, owner] = len(balls)
            balls.append((x+8, y+8, (d >> 12) & 3, (d >> 4) & 15, d & 1, (d >> 8) & 1))
        elif t == 147 and ((d >> 20) & 15) == 3:
            coins.append((x+8, -y-8, z, d >> 24))
    if len(balls) != 27 or len(coins) != 78:
        raise ValueError("Unexpected Wii 7-2 actor count")
    return balls, [(x, y, by_id[z, owner]) for x, y, z, owner in coins]


def generate(output=OUTPUT):
    raw = (OBJECT / "obj_waterfloat.arc").read_bytes()
    if sha256(raw).hexdigest() != SOURCE:
        raise ValueError("Expected the Wii USA revision 2 obj_waterfloat.arc")
    art = atlas(wii.load_wii(raw)["g3d/obj_waterfloat.brres"])
    room = wii.load_wii(wii.STAGE / "07-02.arc")["course/course1.bin"]
    balls, coins = links(wii.blocks(room)[7])
    lines = ["#pragma once", "namespace wii_bubbles {"]
    for decl, rows in (("Ball balls", balls), ("Binding coins", coins)):
        lines.append("static constexpr " + decl + "[]={")
        lines.extend("    {" + ",".join(map(str, row)) + "}," for row in rows)
        lines.append("};")
    lines.append("static const unsigned char frames[]={")
    lines += [",".join(map(str, art[i:i+32])) + "," for i in range(0, len(art), 32)]
    lines += ["};", "}", ""]
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    (output / "WiiBubbleData.hpp").write_text("\n".join(lines))
    print("7-2 water balls,", len(balls), "volumes,", len(coins), "coins,", len(art), "texture bytes")


if __name__ == "__main__":
    generate()
