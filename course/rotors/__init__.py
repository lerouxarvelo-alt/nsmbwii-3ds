"""Connect Gold's rotation controllers to the optional Wii mechanisms."""
from math import hypot
from struct import pack_into, unpack_from

LEVELS = ("01-22", "01-24", "01-05")
TAG = 0x5752


def entries(block):
    if len(block) % 16 != 4 or block[-4:] != b"\xff" * 4:
        raise ValueError("Expected terminated Wii sprite list")
    return [unpack_from(">HHHBBIBB", block, i) for i in range(0, len(block) - 4, 16)]


def specs(stage, block):
    """Generate identical actor order for the course adapter and runtime table.

    Units in each row are stage pixels about the sprite centre. A positive
    local Y points up. The Wii rotation ID is scoped to one zone.
    """
    sprites = entries(block)
    controllers = {(z, d & 255): (x, y) for t, x, y, a, b, d, z, l in sprites if t in (96, 149)}
    anchors = {(z, x, y) for t, x, y, a, b, d, z, l in sprites if t == 345}
    # Let the highest deck draw the shared bracket for a multi-deck chain.
    top = {}
    for t, x, y, a, b, d, z, l in sprites:
        if t == 346:
            key = (z, d & 255)
            top[key] = min(top.get(key, (y, x)), (y, x))
    for t, x, y, a, b, d, z, l in sprites:
        if stage == "01-05":
            if t == 366:
                # daCubeKinoko::create takes bit 8. Its dimensions in
                # d_basesNP.rel are two full rectangles, 80² and 240².
                size = d >> 8 & 1
                r = 120 if size else 40
                cx, cy = x + r, y + r
                if controllers[z, d & 255] != (cx - 8, cy - 8):
                    raise ValueError("Mushroom cube must turn about its own axle")
                yield (4 + size, cx, cy, 0, 0, 0, 0, 0, l, 0)
            continue
        if t not in (274, 346):
            continue
        size = d >> 8 & 3
        if size > 1 or (t == 346) != (stage == "01-22"):
            raise ValueError("Unexpected rotor shape or level")
        if t == 346:
            px, py = controllers[z, d & 255]
            if (z, px, py) not in anchors:
                raise ValueError("Missing Wii chain holder")
            dx, dy = px - x, y - py
            if dy < 32:
                raise ValueError("Hanging lift must be below its controller")
            half = (28, 44)[size]
            # Chain pitch is eight pixels. Choose the closest baked mesh
            # independently on each side of an off-centre deck.
            runs = [hypot(dx - side, dy - 6) for side in (-half, half)]
            lines = [min(range(3), key=lambda i: abs((112, 184, 264)[i] - r)) for r in runs]
            draw_anchor = top[z, d & 255] == (y, x)
            yield (size, x + 8, y + 8, dx, dy, *lines, int(draw_anchor), (d >> 12) & 1, 0)
        else:
            # daGearGyration uses a 16-bit turn. The size changes angular
            # speed while preserving near-constant travel speed at the rim.
            speed = int(32 * (1 + (d >> 20 & 15)) / (.75 if size else .45))
            if d & 0x1000:
                speed = -speed
            if d & 255:
                speed = 0
            yield (2 + size, x + 8, y + 8, 0, 0, 0, 0, 0, d >> 16 & 15, speed)


def adapt(stage, area, raw, actors):
    """Tag only the intended Gold carriers. Leave all scenery and other
    rotation-controlled objects, e.g. coins and blocks, untouched.
    """
    if stage not in LEVELS or area != 1:
        return 0
    carriers = {}
    for i, actor in enumerate(actors):
        kind, x, y = unpack_from("<HHH", actor)
        if kind == 250:
            data, = unpack_from("<I", actor, 12)
            width, height = 3 + ((data >> 8) & 31), 3 + (data & 15)
            key = (x + 8 * width, y + 8 * height, width, height)
            if key in carriers:
                raise ValueError(f"Duplicate Gold rotor carrier {key}")
            carriers[key] = i
    remove = set()
    all_specs = list(specs(stage, raw))
    for slot, (kind, cx, cy, *_) in enumerate(all_specs, 1):
        if kind <= 1:
            # Gold's stock 3-tile-high rectangle places the pivot 16px
            # too low for the source ride line at the top of the deck.
            i = carriers[cx, cy + 16, 5 + 2 * kind, 3]
        elif kind == 4:
            i = carriers[cx, cy, 5, 5]
        elif kind == 5:
            # Replace the two adjacent stock checker rectangles with a
            # single 15×15 body. Both former pieces use the same pivot.
            i = carriers[cx - 24, cy, 12, 15]
            tail = carriers[cx + 96, cy, 3, 15]
            if actors[i][18] != actors[tail][18]:
                raise ValueError("Mushroom cube carrier link mismatch")
            remove.add(tail)
        else:
            width = 17 if kind == 3 else 11
            i = carriers[cx, cy, width, width - 6]
            # The unextended converter approximates a gear with a cross.
            # A native polygon replaces both arms using a single actor.
            remove.add(carriers[cx, cy, width - 6, width])
        row = bytearray(actors[i])
        if row[19] or any(row[14:16]) or not row[18]:
            raise ValueError("Rotor requires a unique, rotation-controlled sprite")
        if kind <= 1:
            pack_into("<H", row, 4, cy - 24)
        if kind == 5:
            row[13] = 15 - 3
        pack_into("<H", row, 14, TAG)
        row[19] = slot
        actors[i] = bytes(row)
    for i in sorted(remove, reverse=True):
        del actors[i]
    return len(all_specs)
