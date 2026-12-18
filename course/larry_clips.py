"""Build the first tower's intro and escape clips from the two local games."""
import argparse
import math
import os
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'powerups/tools'))
from motion import Clip, check, emit_table, quaternion
from wii_inputs import standalone, unpack
from wii_mesh import brres, group, s

# Keep this order in sync with larry_retreat::Clip. Zero is the native state.
TRACKS = (
    ('demo_escapeA1', 35), ('demo_escapeA2', 61), ('demo_escapeA3', 126),
    ('jump_st', 15), ('jumpB', 80), ('damage', 16), ('damage_s', 12),
    ('demo_battleA_st', 63), ('demo_battleA_st_wait', 17),
    ('demo_battleA', 107), ('demo_battleA_wait', 40), ('wait', 50),
)


def rig(br, mdl, cg):
    # The two games use the same joint names but the Wii node matrix
    # palette has a different order from the CGFX bone list.
    header = 0x2f80
    check(cg[:4] == b'CGFX' and cg[header:header+4] == b'DICT'
          and struct.unpack_from('<I', cg, header+8)[0] == 22, 'Expected Gold Larry')
    def ref(p):
        return p + struct.unpack_from('<i', cg, p)[0]
    names = {}
    for i in range(22):
        rec = header + 36 + i*16
        label = ref(rec)
        name = cg[label:cg.index(0, label)].decode()
        pos = ref(rec+4)
        idx, parent = struct.unpack_from('<ii', cg, pos+8)
        check(idx == i and name not in names, 'Unexpected joint index')
        names[name] = (idx, parent, struct.unpack_from('<9f', cg, pos+32))
    nodes = {pos: name for name, pos, _ in group(br, mdl+s(br, mdl+20))}
    check(set(names) == set(nodes.values()), 'Rig names differ')
    for pos, name in nodes.items():
        parent = s(br, pos+92)
        check((names[nodes[pos+parent]][0] if parent else -1) == names[name][1],
              'Mismatched hierarchy at ' + name)
        b = struct.unpack_from('>9f', br, pos+32)
        bind = (*b[:3], *map(math.radians, b[3:6]), *b[6:])
        check(max(abs(x-y) for x,y in zip(bind, names[name][2])) < .0001,
              'Different bind transform at ' + name)
    check(list(names)[:2] == ['larry_all_root', 'skl_root'], 'Missing skeleton root')
    return {k: v[2] for k,v in names.items()}


def sources(archive, model):
    br = unpack(archive)['g3d/larry.brres']
    directory = {(group, name): off for group, name, off in brres(br)}
    bind = rig(br, directory['3DModels(NW4R)', 'larry'], model)
    for name, expected in TRACKS:
        pos = directory['AnmChr(NW4R)', name]
        c = Clip(standalone(br, pos), player=False)
        check(c.end == expected and set(c.bones) == set(bind), 'Bad track ' + name)
        yield name, c, bind


def frame(c, t, bind):
    row = []
    root = ()
    for i, (k, rest) in enumerate(bind.items()):
        v = c.at(k, t)
        check(v[:3] == (1., 1., 1.), 'Unexpected keyed scale on ' + k)
        if not i:
            check(v == rest, 'Animated whole-object root')
            continue
        if i == 1:
            root = v[6:]
        else:
            check(max(abs(x-y) for x,y in zip(v[6:],rest[6:])) < .0001,
                  'Unexpected keyed translation on ' + k)
        row.extend(round(q * 32767) for q in quaternion(v[3:6]))
    return row + [round(v * 1024) for v in root]


def build(out, archive, model):
    lines = ['#pragma once', '#include "PoseTrack.hpp"', 'namespace larry_clips {']
    values = []
    count = 0
    for name,c,bind in sources(archive, model):
        rows = [frame(c, t, bind) for t in range(c.end+1)]
        emit_table(lines.append, name, rows, components=87)
        values.append(name)
        count += len(rows)
    lines.append('static constexpr poses::Table tracks[] = {'+', '.join(values)+'};')
    lines.append('static constexpr short offsets[21][3] = {')
    for v in list(bind.values())[1:]:
        lines.append('    {%d,%d,%d},' % tuple(round(k*1024) for k in v[6:]))
    lines.extend(['};', '}', ''])
    out.parent.mkdir(exist_ok=True, parents=True)
    out.write_text('\n'.join(lines))
    print(f'Checked 22 matching joints, {len(values)} clips and {count} authored frames.')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('header', type=Path)
    args = p.parse_args()
    build(args.header, (Path(os.environ['NSMBW_OBJECT'])/'larry.arc').read_bytes(),
          (Path(os.environ['NSMB2_ROMFS'])/'Model/Enemy/larry.bcres').read_bytes())
