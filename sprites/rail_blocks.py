"""Project a Wii line-controlled block onto a looping native Gold path.

Input is the converted layer, which retains the indices of the supplied
Pa3 rails. A route is built once for all blocks on the same closed loop.
The controller and child remain Gold actors in the resulting course.
"""

# Direction ports at each of the four curved corner tiles.
RIGHT, LEFT, UP, DOWN = (1, 0), (-1, 0), (0, -1), (0, 1)
PORTS = {0: (LEFT, RIGHT), 1: (UP, DOWN),
         13: (RIGHT, DOWN), 14: (LEFT, DOWN),
         15: (RIGHT, UP), 16: (LEFT, UP)}

# Source d_enemiesNP 0xd32d8, speed table at 0x130900.
SPEEDS = (1.0, 1.5, 2.0, 3.2, .25, .5, .75, 2.5)


def cells(objects):
    """Expand line and corner objects into a sparse tile map."""
    rails = {}
    for ident, x, y, w, h in objects:
        if ident >> 12 != 3:
            continue
        kind = ident & 0xfff
        if kind not in PORTS:
            continue
        rails[x, y] = PORTS[kind]
        if kind in (0, 13, 15):
            for i in range(1, w):
                rails[x+i, y] = PORTS[0]
        if kind in (1, 13, 14):
            for i in range(1, h):
                rails[x, y+i] = PORTS[1]
    return rails


def circuit(rails, start, west=False):
    """Follow the indicated branch until it closes. Open rails fall back."""
    x, y = start
    initial = LEFT if west else RIGHT
    if initial not in rails.get(start, ()):
        return ()
    route = [start]
    dx, dy = initial
    seen = set()
    while len(route) < 256:
        state = x, y, dx, dy
        if state in seen:
            return ()
        seen.add(state)
        x += dx
        y += dy
        if (x, y) == start:
            return tuple(route)
        ports = rails.get((x, y))
        if not ports or (-dx, -dy) not in ports:
            return ()
        dx, dy = ports[1] if ports[0] == (-dx, -dy) else ports[0]
        route.append((x, y))
    return ()


def from_endpoint(rails, start):
    """Walk an open path from one free endpoint to the other (7-3)."""
    out = [start]
    prev = None
    while len(out) < 256:
        x, y = out[-1]
        choices = [(x+dx, y+dy) for dx, dy in rails.get((x, y), ())
                   if (x+dx, y+dy) != prev and
                   (-dx, -dy) in rails.get((x+dx, y+dy), ())]
        if not choices:
            return tuple(out) if len(out) >= 2 else ()
        if len(choices) != 1 or choices[0] in out:
            return ()
        prev = out[-1]
        out.append(choices[0])
    return ()


def add(course, kind, x, y, settings, zone, reward):
    if not hasattr(course, "block_tracks"):
        course.block_tracks = {}
        course.block_rails = cells(course.base)
    route = circuit(course.block_rails, (x//16, y//16), bool(settings & 0x1000))
    closed = bool(route)
    if not closed:
        route = from_endpoint(course.block_rails, (x//16, y//16))
        if not route:
            return False

    # One path can be shared by several phase-shifted movement controllers.
    # Gold reads the initial node from bits 24..31 at 0x2f4200 and wraps
    # to node zero at 0x200c20 when end mode is 1. Bit 19 keeps Y linear.
    first = route.index(min(route)) if closed else 0
    canonical = route[first:] + route[:first]
    speed = SPEEDS[(settings >> 20) & 7]
    key = zone, canonical, speed
    if key not in course.block_tracks:
        if set(range(1, 16)).issubset(course.pathids):
            return False
        nodes = [(xx * 16, yy * 16) for xx, yy in canonical]
        course.block_tracks[key] = course.newpath(nodes, speed)
    path = course.block_tracks[key]
    movement = course.link(("rail-block", zone, x, y))
    phase = (-first) % len(route)
    mode = 0x90000 if closed else 0xa0000  # end mode 2 reverses
    course.add(188, (phase << 24) | (path << 20) | mode, m=movement)
    course.add(101 if kind == 402 else 204, d2=0x57420000 | ((settings & 15) << 8) | reward, m=movement)
    return True
