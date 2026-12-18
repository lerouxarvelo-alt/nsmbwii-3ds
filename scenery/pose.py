"""Decode the final CHR0 transform for route pieces, palms and buildings."""
import math
import re
from maps import H, get, group, mesh, s, u
from model import multiply


def channels(pos):
    """Read one terminal key per transform channel without resampling the clip."""
    data = mesh.data
    bits = u(data, pos+4)
    cursor = pos+8
    anim = [bits >> 25 & 3, bits >> 27 & 7, bits >> 30 & 3]
    flags = bits >> 13
    result = []
    for kind in range(3):
        if not bits & (1 << (22+kind)):
            result.extend([1.0 if kind == 0 else 0.0] * 3)
            continue
        uniform = kind == 0 and bits & 16
        for axis in range(1 if uniform else 3):
            if flags & (1 << (axis+3*kind)):
                value = get(cursor, 'f')[0]
            else:
                z = pos + u(data, cursor)
                fmt = anim[kind]
                count = H(data, z)
                if fmt in (1, 2):
                    step, base = get(z+8, '2f')
                    if fmt == 1:
                        value = u(data, z+16+(count-1)*4) >> 12 & 4095
                    else:
                        value = H(data, z+18+(count-1)*6)
                    value = base + value*step
                elif fmt == 3:
                    value = get(z+12+(count-1)*12, 'f')[0]
                else:
                    raise ValueError(f'Unsupported track {fmt} at {pos:#x}')
            result.extend([value] * (3 if uniform else 1))
            cursor += 4
    return tuple(result)


def trs(values):
    """Compose scale, Euler angles in degrees and translation."""
    a, b, c, rx, ry, rz, tx, ty, tz = values
    sa, sb, sc = (math.sin(math.radians(z)) for z in (rx, ry, rz))
    ca, cb, cc = (math.cos(math.radians(z)) for z in (rx, ry, rz))
    return (a*cc*cb, b*(cc*sb*sa-sc*ca), c*(cc*sb*ca+sc*sa), tx,
            a*sc*cb, b*(sc*sb*sa+cc*ca), c*(sc*sb*ca-cc*sa), ty,
            a*-sb, b*cb*sa, c*cb*ca, tz)


def clips(items):
    return {n: {k: p for k, p, _ in group(mesh.data, o + u(mesh.data, o+16))}
            for g, n, o in items if g.startswith('AnmChr')}


def apply(model, sets):
    """Apply an ordered sequence of (clip, bone-name pattern) pairs."""
    global_mat = {}
    for name, p in model.group[1]:
        local = get(p + 32, '9f')
        parent = s(mesh.data, p + 92)
        mid = u(mesh.data, p + 16)
        for clip, pattern in sets:
            if name in clip and re.match(pattern, name):
                local = channels(clip[name])
        mat = trs(local)
        if parent:
            mat = multiply(global_mat[p + parent], mat)
        global_mat[p] = mat
        model.bones[mid] = name, mat
