"""Compare Wii ring centers, trigger events and every red coin with exported courses.

Use NSMBW_STAGE and run python3 course/rings/verify_anchors.py <romfs/Course>.
With --full, require the original set of 147 source files. All available
Wii rescue and switch variants are checked. The native cannon sprints
and optional ambush rings are counted separately from original events.
"""
from argparse import ArgumentParser
from collections import Counter
import json
from pathlib import Path
from struct import unpack_from
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import gold
import wii

END = b"\xff" * 4


def fields(files, native):
    """Keep the shift bit. Subtracting it would hide a half-cell drift."""
    decoder, order, stride = (gold, "<", 24) if native else (wii, ">", 16)
    rings, coins, zones = Counter(), Counter(), {}
    for area in wii.areas(files):
        q = decoder.blocks(files[f"course/course{area}.bin"])
        for row in wii.rows(q[9], 28 if native else 24):
            zones[area, row[12]] = unpack_from(order+"4H", row)
        for row in wii.rows(q[7], stride, END):
            kind, x, y, event, data = unpack_from(order+"4HI", row)
            group = (area, row[16 if native else 12], event & 127)
            bit = data & 1
            if kind == (205 if native else 156):
                # Original t156 at (+8,+16), Gold t205 at (+16,+24).
                # Bit zero adds another half tile horizontally in both games.
                cx, cy = (x+16, y+24) if native else (x+8, y+16)
                rings[group + (cx+8*bit, cy, bit)] += 1
            elif kind == (61 if native else 144):
                # The red coin art is centered in its tile in both games.
                coins[group + (x+8, y+8, bit)] += 1
    return rings, coins, zones


def margins(zone, x, y):
    left, top, width, height = zone
    return [x-left, y-top, left+width-x, top+height-y]


def audit_variant(tag, expected, files):
    source, linked, bounds = expected
    rings, coins, zones = fields(files, True)
    for kind, old, new in (("rings", source, rings), ("coins", linked, coins)):
        if old != new:
            raise ValueError(f"{tag} {kind} missing {old-new}, extra {new-old}")
    nearby = []
    for (area, zone, event, x, y, bit), count in rings.items():
        group = area, zone, event
        members = sum(n for key, n in coins.items() if key[:3] == group)
        if count != 1 or not event or members != 8:
            raise ValueError(f"{tag} incomplete ring or event {group}")
        source_edges = margins(bounds[area, zone], x, y)
        edges = margins(zones[area, zone], x, y)
        # The original trigger checks the player's center within 16 by 24
        # units of the ring. Gold uses ±16 and 12 plus half the player's
        # height. Compare the original trigger against both zone rectangles.
        radius = (16, 24, 16, 24)
        if any(d < -r for d, r in zip(edges, radius)):
            raise ValueError(f"{tag} trigger outside room at {(x, y)}")
        if any(d < min(old, r) for old, d, r in zip(source_edges, edges, radius)):
            raise ValueError(f"{tag} shortened trigger clearance at {(x, y)}")
        if any(d <= r for d, r in zip(edges, radius)):
            nearby.append(dict(file=tag, area=area, zone=zone, center=[x,y],
                               margins=edges, event=event))
    return nearby


def check_native_group(tag, files):
    """Check Gold-only challenge grouping separately from the course anchors."""
    rings, coins, _ = fields(files, True)
    if not rings and not coins:
        return False
    groups = Counter()
    for key, count in coins.items():
        groups[key[:3]] += count
    if sum(rings.values()) != 1 or groups != Counter({next(iter(rings))[:3]: 8}):
        raise ValueError(f"{tag} incomplete native challenge")
    return True


def report(paths, courses, full=False):
    totals = Counter()
    edges = []
    for path in paths:
        stage = path.stem
        expected = fields(wii.load_wii(path), False)
        rings, coins, _ = expected
        totals["sources"] += 1
        totals["rings"] += sum(rings.values())
        totals["red_coins"] += sum(coins.values())
        totals["shifted"] += sum(k[-1]*n for k, n in rings.items())
        if rings:
            totals["stages_with_rings"] += 1
        primary = courses / f"W{stage}.sarc"
        if not primary.is_file():
            primary = courses / f"{stage}.sarc"
        variants = [courses / f"{prefix}{stage}.sarc" for prefix in "FHX"]
        for file in [primary] + [p for p in variants if p.is_file()]:
            totals["files_checked"] += 1
            files = gold.load_gold(file)
            if not rings and not coins and 33 <= int(stage[3:]) <= 36:
                totals["native_groups"] += int(check_native_group(file.name, files))
            else:
                totals["files_with_source_rings"] += int(bool(rings))
                edges.extend(audit_variant(file.name, expected, files))
    if full and (totals["sources"], totals["stages_with_rings"], totals["rings"],
                 totals["red_coins"], totals["shifted"]) != (147, 37, 38, 304, 2):
        raise ValueError(f"Unexpected Wii source set {totals}")
    if not totals["rings"]:
        raise ValueError("No Wii Red Rings. Set NSMBW_STAGE to the source folder.")
    return dict(totals=totals, near_zone_edges=edges)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("courses", type=Path)
    parser.add_argument("--full", action="store_true")
    args = parser.parse_args()
    print(json.dumps(report(wii.levels(), args.courses, args.full), indent=2))
