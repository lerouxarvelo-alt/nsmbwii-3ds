"""Read-only diagnostics for local Azahar save states of USA digital Gold.

Use snapshots at settled map stops and live gameplay. The iris between them
can legitimately have neither a map nor an AreaHeap. A state file is private.
The JSON report includes only counts, sizes and input filenames.
"""
import argparse
import json
import struct
from pathlib import Path

from replay import need, unpack_state

AREA_SIZE = 2 * 1024 * 1024


def probe(raw):
    def word(i):
        need(0 <= i <= len(raw)-4, "Pointer outside state")
        return struct.unpack_from("<I", raw, i)[0]

    def anchor(*seq):
        pos = raw.find(struct.pack("<"+"I"*len(seq), *seq))
        need(pos >= 0, "Incompatible Gold or Azahar snapshot")
        return pos

    program = anchor(0x5d198c, 0x4eb888) - 0x61e0f4
    mgr = word(program + 0x5e74b8)
    memory = anchor(0x5d1b20, mgr+0x1c, 32) - mgr - 0x10
    system = word(program + 0x5efd30)
    area = word(program + 0x5efcf4)

    def ptr(i):
        need(0x14000000 <= i < 0x20000000, "Unexpected memory region")
        return word(memory + i)

    def sizes(head):
        count = ptr(head+8)
        need(count <= 32768, "Invalid ExpHeap list length")
        last, item = head, ptr(head+4)
        for _ in range(count):
            need(item != head and ptr(item)==last, "Broken ExpHeap list")
            yield ptr(item+8)
            last, item = item, ptr(item+4)
        need(item == head and ptr(head)==last, "Incomplete ExpHeap list")

    need(ptr(system)==0x5d2f68, "Unknown system heap")
    if area:
        need(ptr(area)==0x5d2f68, "Unknown area heap")
    free = list(sizes(system+0x74))
    used = list(sizes(system+0x84))
    # All three sizes must occur together, in allocation order. An isolated
    # audio or model allocation of the same size is not a renderer leak.
    loose = []
    for a,b,c in zip(used, used[1:], used[2:]):
        if a and a%12==0 and a<=4096*12 and b==c==160*(a//12):
            loose.append(a//12)
    return dict(area_bytes=ptr(area+28) if area else 0, free_bytes=sum(free),
                largest_bytes=max(free,default=0), detached_quads=loose)


def audit(rows, stable=False):
    for row in rows:
        name = row["file"]
        need(not row["detached_quads"], f"{name} has detached renderer buffers")
        if row["phase"]=="map":
            need(not row["area_bytes"], f"{name} still has a live area")
            need(row["largest_bytes"] >= AREA_SIZE, f"{name} cannot fit the next area")
        else:
            need(row["area_bytes"]==AREA_SIZE, f"{name} is missing a 2 MiB area")
    if stable:
        sizes = [r["largest_bytes"] for r in rows if r["phase"]=="map"]
        need(len(sizes)>1 and len(set(sizes))==1, "Map memory changed between stops")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--maps", type=Path, nargs="+", default=[])
    p.add_argument("--levels", type=Path, nargs="+", default=[])
    p.add_argument("--stable", action="store_true", help="require equal largest blocks across map returns")
    args = p.parse_args()
    rows = []
    for phase, paths in (("map", args.maps), ("level", args.levels)):
        for path in paths:
            rows.append(dict(file=path.name,phase=phase,**probe(unpack_state(path))))
    need(rows, "Supply --maps or --levels")
    print(json.dumps(rows,indent=2))
    audit(rows,args.stable)


if __name__=="__main__":
    main()
