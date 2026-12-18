"""Generate native Red Ring reward choices from local Wii stage archives."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from struct import unpack_from
import sys
import os

COURSE = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(COURSE))
import wii

FORMS = ("Plain", "Propeller", "Penguin", "Ice")


def read_rings(name, area, data):
    world, number = map(int, name.split("-"))
    key = (world << 8) | number
    for row in wii.rows(data, 16, b"\xff"*4):
        actor, x, y, event, settings, zone = unpack_from(">4HIB", row)
        if actor == 156:
            # Compare the rendered centers. The raw anchors differ by half
            # a tile, and both games honor the extra half-tile X setting.
            cx, cy = x + 8 + (settings & 1) * 8, y + 16
            yield key, area - 1, zone, event & 127, cx, cy, FORMS[(settings >> 4) & 3]


def verify(courses, name, area, rings):
    """Check event IDs and ring centers against the final course."""
    import gold
    file = courses / ("W" + name + ".sarc")
    if not file.is_file():
        file = courses / (name + ".sarc")
    native = gold.load_gold(file)
    sprites = gold.blocks(native[f"course/course{area}.bin"])[7]
    out = Counter()
    for row in wii.rows(sprites, 24, b"\xff"*4):
        actor, x, y, event = unpack_from("<HHHB", row)
        if actor == 205:
            cx, cy = x + 16 + (row[8] & 1) * 8, y + 24
            out[(row[16], event & 127, cx, cy)] += 1
    expected = Counter(ring[2:6] for ring in rings)
    if out != expected:
        raise ValueError(f"Red Ring mismatch in {name}, area {area}: {expected - out}, {out - expected}")


def collect(courses=None):
    world=1 if os.getenv("TWIN_WORLD_ONE")=="1" else None
    for name, area, blocks, _ in wii.iter_areas(world):
        rings = list(read_rings(name, area, blocks[7]))
        if courses is not None and rings:
            verify(Path(courses), name, area, rings)
        yield from rings


def choices(rings):
    # By the time the game chooses its drop, the ring's event has expired.
    # The two rings sharing a room in the supplied campaign agree on a prize.
    # For a custom pack with conflicting rewards, keep that room native.
    options = {}
    for key, area, zone, event, x, y, form in rings:
        group = options.setdefault((key, area, zone), {})
        group[event, x, y] = form
    for room, group in sorted(options.items()):
        forms = set(group.values())
        if len(forms) != 1 or "Plain" in forms:
            continue
        yield room, sorted(group), next(iter(forms))


def generate(header, courses=None):
    rings = list(collect(courses))
    lines = ["// Generated from local Red Ring events. Area and zone are zero-based."]
    for (key, area, zone), origins, form in choices(rings):
        events = ", ".join(str(event) for event, _, _ in origins)
        lines.append(f"    {{0x{key:04x},{area},{zone},outfit::{form}}}, // events {events}")
    lines.append("    {0,0,0,outfit::Plain},")
    header = Path(header)
    header.parent.mkdir(parents=True, exist_ok=True)
    header.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return Counter(ring[-1] for ring in rings)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--header", type=Path, required=True)
    parser.add_argument("--courses", type=Path, help="Verify against a directory of final Gold courses")
    args = parser.parse_args()
    print("Red Rings", dict(generate(args.header, args.courses)))
