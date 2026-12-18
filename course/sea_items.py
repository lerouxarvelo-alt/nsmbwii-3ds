"""Audit Wii 1-4 pickups, pipes and route links against a local Gold build.

Read-only. Supply an exported .sarc and the generated arm/source directory.
Use the original .arc specified by NSMBW_STAGE or pass --stage. This checks
the content of the files, not whether a player can reach every pickup.
"""
from argparse import ArgumentParser
from collections import Counter
import json
from pathlib import Path
from struct import unpack_from

import gold
from placements import END, objects, records
import wii

KEY = 0x104
# Slot-zero object numbers in the two games’ question blocks and pipes.
COMMON = {26: 16, 27: 17, 38: 30, 39: 32, 40: 37, 48: 32,
          65: 75, 66: 76, 67: 77, 79: 90, 80: 91, 82: 93, 85: 83}
KINDS = {26: "brick", 27: "coin brick", 38: "coin block", 39: "growth or fire",
         40: "star", 48: "growth or ice"}
# The red coin ring, eight red coins, sprite coins, three numbered Star
# Coins, moving currents, water, goal and halfway flag are native actors.
ACTORS = {32: 219, 113: 97, 138: 15, 144: 61, 147: 55,
          156: 205, 161: 1, 188: 52}


def coins(kind, x, y, w, h):
    if kind == 61:
        return [(x+i, y+i) for i in range(min(w, h))]
    step = 2 if kind == 59 else 1
    return [(x+i, y+j) for j in range(h) for i in range(0, w, step)]


def audit(stage, course, tables, *, short=False):
    src, dst = wii.load_wii(stage), gold.load_gold(course)
    aliases = {
        "clamp": ("WiiClampData.hpp", "sites"),
        "ring": ("RingTable.hpp", None),
        "sign": ("WiiSignData.hpp", "sites"),
        "ice": ("RewardTable.hpp", None),
    }
    data = {}
    for name, (file, table) in aliases.items():
        rows = records(tables, file, table)
        if rows is None:
            raise ValueError("Missing generated " + file)
        data[name] = Counter(row for row in rows if row[0] == KEY)
    errors, areas = [], {}

    def need(ok, why):
        if not ok:
            errors.append(why)

    def match(rows, key, why):
        if rows[key]:
            rows[key] -= 1
        else:
            errors.append(f"{why} {key}")

    for area in wii.areas(src):
        prefix = f"course/course{area}"
        si = wii.blocks(src[prefix + ".bin"])
        di = gold.blocks(dst[prefix + ".bin"])
        n = areas[str(area)] = Counter()
        # The starting entry and transfer flags use a different byte order.
        # Compare coordinates and destination IDs separately from flag layout.
        raw = [(unpack_from(">HH", r), r[8:14]) for r in wii.rows(si[6], 20)]
        out = [(unpack_from("<HH", r), r[8:14]) for r in wii.rows(di[6], 24)]
        need(raw == out, f"area {area} changed an entrance or destination")
        n["links"] = len(raw)
        field = prefix + "_bgdatL1.bin"
        tiles = Counter(row for row in objects(dst[field], False) if row[0] == 0)
        native_coins = Counter()
        for (slot, item, x, y, w, h), count in list(tiles.items()):
            if item == 13:
                for point in coins(58, x, y, w, h):
                    native_coins[point] += count
                del tiles[slot, item, x, y, w, h]

        def block(kind, x, y, w=1, h=1):
            match(tiles, (0, COMMON[kind], x, y, w, h), f"A{area} tile {kind}")
            n[KINDS.get(kind, "pipe segments")] += w*h if kind in KINDS else 1
            if kind == 48:
                match(data["ice"], (KEY, area-1, x, y, "outfit::Ice"), "Ice Flower")

        for slot, kind, x, y, w, h in objects(src[field], True):
            if slot:
                continue
            if kind == 97:
                n["omitted battle-only coins"] += w*h
            elif kind == 53:
                n["shared metal tiles"] += w*h
                need(any(slot == 1 and (tx, ty, tw, th) == (x, y, w, h)
                         for slot, _, tx, ty, tw, th in objects(dst[field], False)),
                     f"A{area} metal platform {(x,y,w,h)}")
            elif kind in (58, 59, 61):
                for point in coins(kind, x, y, w, h):
                    match(native_coins, point, f"A{area} missing coin")
                    n["tile coins"] += 1
            else:
                block(kind, x, y, w, h)
        need(not +native_coins, f"A{area} extra coins {+native_coins}")

        actor = Counter()
        for row in wii.rows(di[7], 24, END * 2):
            k, x, y, event, value = unpack_from("<4HI", row)
            if k in ACTORS.values() or k == 100:
                actor[k, x, y, event, value, row[16]] += 1
        for row in wii.rows(si[7], 16, END * 2):
            k, x, y, event, value, zone = unpack_from(">4HIB", row)
            if k == 207:
                tx, ty = (x+8)//16, (y+8)//16
                if value == 14:
                    match(tiles, (0, 31, tx, ty, 1, 1), f"A{area} conditional Mushroom")
                    n["conditional Mushroom"] += 1
                elif value == 15:
                    if (tx*16, ty*16) != (x, y) and actor[100, x, y, 0, 0, zone]:
                        matches = [r for r in wii.rows(di[7], 24, END * 2)
                                   if unpack_from("<3H", r) == (100, x, y)]
                        need(len(matches) == 1 and not matches[0][18] and matches[0][12] == 2,
                             "Wrong stationary native question block")
                        match(actor, (100, x, y, 0, 0, zone), "offset question block")
                        match(data["ice"], (KEY, area-1, x+8, y+16, 0, 4, "outfit::Ice"), "Ice Flower")
                        n["offset sprite blocks"] += 1
                        n["growth or ice"] += 1
                    else:
                        block(48, tx, ty)
                        if (tx*16, ty*16) != (x, y):
                            n["tile-aligned sprite blocks"] += 1
                else:
                    errors.append(f"Unexpected block {(x, y, value)}")
                continue
            if k == 197:
                match(data["clamp"], (KEY, x, y, value, zone), "Clampy")
                n["Clampy"] += 1
                n["Clampy 1-ups" if value & 15 == 3 else "Clampy coin pairs"] += 1
                continue
            if k == 310:
                match(data["sign"], (KEY, area-1, zone, x+8, y+16, value), "sign")
                n["signs"] += 1
                continue
            if k not in ACTORS:
                continue
            if k == 32:
                n["Star Coins"] += 1
                value = ((value >> 8) & 3) << 12
            elif k == 188:
                n["checkpoint"] += 1
                value = (value & 0xff0001) | 0x100
                y -= 16
            elif k == 156:
                n["Red Ring"] += 1
                need(value >> 4 & 3 == 3, "Expected an Ice Flower ring")
                match(data["ring"], (KEY, area-1, zone, "outfit::Ice"), "ring prize")
                value &= 1
                x -= 8
                y -= 8
            elif k == 144:
                n["red coins"] += 1
            elif k == 147:
                n["sprite coins"] += 1
            elif k == 113:
                n["goal"] += 1
                y -= 144
            elif k == 161:
                n["currents"] += 1
                if short and (x, y) == (4448, 480):
                    need(value == 0, "Unexpected bonus inlet setting")
                    value = 0x30
                    n["shortened currents"] += 1
            elif k == 138:
                n["water regions"] += 1
            match(actor, (ACTORS[k], x, y, event, value, zone), f"A{area} sprite {k}")
        need(not +actor, f"A{area} unmatched native sprites {+actor}")
        need(not +tiles, f"A{area} unmatched native tiles {+tiles}")
    for key, values in data.items():
        need(not +values, f"Unused {key} {+values}")
    return dict(areas=areas, errors=errors)


def main():
    ap = ArgumentParser(description=__doc__)
    ap.add_argument("--course", type=Path, required=True)
    ap.add_argument("--headers", type=Path, required=True)
    ap.add_argument("--stage", type=Path, default=wii.STAGE / "01-04.arc")
    ap.add_argument("--short-inlet", action="store_true", help="Check the alternate current for builds without sea enemies")
    args = ap.parse_args()
    result = audit(args.stage, args.course, args.headers, short=args.short_inlet)
    print(json.dumps(result, indent=2))
    if result["errors"]:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
