"""Find affected courses and a small first set of scenes to inspect."""
import argparse
import csv
import json
import sys
from collections import Counter, defaultdict
from pathlib import Path
from struct import unpack_from


# Wii source identifiers, independent of which optional Gold modules are built.
FEATURES = {
    "signs": {310}, "switch-beat": {41}, "pow-blocks": {386},
    "rolling-hills": {212}, "pipe-hills": {355, 360},
    "hill-coins": {371}, "bolt-mushrooms": {172, 382},
    "icicles": {201, 265}, "floes": {475}, "beams": {51},
    "crystals": {361}, "crystal-pow": {361, 386}, "palms": {424},
    "clampy": {197}, "pokey": {105}, "cloud-blocks": {370},
    "mist": {446}, "guide": {477},
}


def inventory():
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "course"))
    import wii, routes
    for stage, area, blocks, layers in wii.iter_areas():
        if not routes.is_main(stage):
            continue
        for i, b in enumerate(wii.rows(blocks[7], 16, b"\xff"*4)):
            actor, x, y = unpack_from(">HHH", b)
            yield dict(stage=stage, area=area, zone=b[12], index=i, wii=actor,
                       x=x, y=y, layer=b[13], events=b[6:8].hex(), settings=b[8:12].hex())


def load_csv(path):
    with path.open(encoding="utf-8", newline="") as src:
        for row in csv.DictReader(src):
            yield {k: row[k] if k in ("stage", "events", "settings") else int(row[k])
                   for k in ("stage", "area", "zone", "index", "wii", "x", "y",
                             "layer", "events", "settings")}


def describe(rows, actors=None, stages=None, installed=()):
    """Prioritize every distinct configuration without dropping other placements.

    A single test of a setting does not establish that any other instance
    works. Position, surroundings and game state still need separate review.
    """
    counts, configs, seen = Counter(), defaultdict(set), set()
    entries, courses = [], set()
    for row in rows:
        name = row['stage']
        identity = (name, row['area'], row['index'])
        if identity in seen:
            raise ValueError("Duplicate source object " + str(identity))
        seen.add(identity)
        courses.add(name)
        if (actors and row['wii'] not in actors) or (stages and name not in stages):
            continue
        # Keep event bytes, settings and layer. An event variant or a
        # different foreground layer can entirely change how an actor works.
        signature = (row['wii'], row['events'], row['settings'], row['layer'])
        counts[name] += 1
        configs[name].add(signature)
        entries.append(row)
    if not entries:
        raise ValueError("Selection matched no source objects")
    untested = set.union(*configs.values())
    signatures = len(untested)
    first = []
    while untested:
        best = max(sorted(configs), key=lambda s: (
            len(untested & configs[s]), s in installed, counts[s]))
        new = untested & configs[best]
        first.append(dict(stage=best, additional=len(new),
                          script=best in installed))
        untested -= new
    return dict(indexed=len(seen), courses=len(courses), matching=len(entries),
                affected=dict(sorted(counts.items())), configurations=signatures,
                inspect_first=first, placements=entries)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--audit", type=Path, help="Use an existing placements CSV instead of local source stages")
    p.add_argument("--feature", action="append", choices=sorted(FEATURES))
    p.add_argument("--actor", action="append", type=int, help="Additional Wii source actor number")
    p.add_argument("--stage", action="append", help="Limit to this WW-SS course")
    p.add_argument("--output", type=Path)
    a = p.parse_args()
    actors = set(a.actor or [])
    for name in a.feature or []:
        actors.update(FEATURES[name])
    routes = Path(__file__).parent / "cases.json"
    available = {c["stage"] for c in json.loads(routes.read_text())} if routes.exists() else set()
    report = describe(load_csv(a.audit) if a.audit else inventory(), actors, a.stage, available)
    print(f"{report['matching']} placements in {len(report['affected'])} courses, "
          f"{report['configurations']} distinct source settings")
    print("Inspect first", " ".join(x["stage"] for x in report["inspect_first"]))
    if a.output:
        a.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
