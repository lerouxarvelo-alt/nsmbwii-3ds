"""Compare World 1-1 in a locally built campaign against its source archive.

The CSV is an input and placement report. It does not replace gameplay tests
for moving colliders, item selection or the visibility of hidden passages.
"""
import argparse
import csv
import json
import re
from collections import Counter
from pathlib import Path
from struct import unpack_from

import gold
import wii

# Source object -> (Gold slot, Gold object, label).
TILES = {
    0: (0, 0, "blank"),
    20: (0, 8, "concealed 1-up"),
    26: (0, 16, "brick"),
    27: (0, 17, "coin brick"),
    28: (0, 18, "repeat coin brick"),
    31: (0, 26, "1-up brick"),
    38: (0, 30, "coin question block"),
    45: (0, 32, "growth / Propeller question block"),
    55: (1, 74, "one-way orange block"),
    58: (0, 13, "coin"),
    65: (0, 75, "up pipe"),
    66: (0, 76, "down pipe"),
    67: (0, 77, "side pipe"),
    73: (0, 84, "yellow up pipe"),
    74: (0, 85, "yellow down pipe"),
    75: (0, 86, "yellow side pipe"),
    85: (0, 83, "corner pipe joint"),
}

# Source sprite -> (Gold sprite, Y correction of its native anchor, label).
ACTORS = {
    20: (135, 0, "Goomba"),
    32: (219, 0, "Star Coin"),
    41: (225, 0, "P switch"),
    57: (165, 0, "Koopa"),
    113: (97, -144, "goal"),
    144: (61, 0, "red coin"),
    147: (55, 0, "sprite coin"),
    156: (205, -8, "Red Ring"),
    188: (52, -16, "checkpoint"),
    310: (109, 0, "direction arrow"),
}
SPECIAL = {
    212: "rolling hill",
    355: "single pipe hill",
    360: "eight-pipe hill",
    422: "rescue block",
    436: "parallax origin",
    446: "light cloud",
    477: "Super Guide block",
}
END = b"\xff\xff"
FIELDS = ("area", "source", "purpose", "Wii", "x", "y", "native", "result")
KEY = 0x101


def objects(raw, original):
    for row in wii.rows(raw, 10 if original else 16, END):
        code, x, y, w, h = unpack_from((">" if original else "<") + "HhhHH", row)
        yield code >> 12, code & 0xfff, x, y, w, h


def records(headers, name, table=None):
    """Read only initializer rows from a generated header, without executing it."""
    if headers is None or not (headers / name).is_file():
        return None
    text = (headers / name).read_text(encoding="utf-8")
    if table:
        section = re.search(r"\b" + table + r"\s*\[\s*\]\s*=\s*\{(.*?)\};", text, re.S)
        if not section:
            raise ValueError(f"Missing {table} in {name}")
        text = section[1]
    rows = []
    for body in re.findall(r"\{([^{}]+)\}", text):
        row = []
        for field in body.split(","):
            field = field.strip()
            row.append(int(field, 0) if re.fullmatch(r"(?:0x[0-9a-fA-F]+|-?\d+)", field) else field)
        rows.append(tuple(row))
    return rows


def present(rows, key):
    if rows is None:
        return "runtime table unverified"
    return "runtime table" if key in rows else "missing"


class Inspection:
    def __init__(self, pack, headers):
        self.data = gold.load_gold(pack / "romfs/Course/W01-01.sarc")
        self.enabled = set(json.loads((pack / "build.json").read_text(encoding="utf-8"))["enabled"])
        self.guest = {}
        if "friends" in self.enabled:
            self.guest = gold.load_gold(pack / "romfs/Course/F01-01.sarc")
        self.stops = records(headers, "GuestStops.inc")
        self.signs = records(headers, "WiiSignData.hpp", "sites")
        self.rewards = records(headers, "RewardTable.hpp")
        self.pipes = records(headers, "WiiBurrowData.hpp", "sites")
        self.rooms = records(headers, "WiiCoinData.hpp", "rooms")
        self.hills = records(headers, "WiiCoinData.hpp", "hills")
        self.mist = records(headers, "WiiMistData.hpp", "sites")
        self.counts = Counter()
        self.rows = []
        self.unmatched = []

    def log(self, area, source, label, actor, x, y, native, status):
        self.counts[area, label] += 1
        self.rows.append((area, source, label, actor, x, y, native, status))

    def layer(self, source, prefix, area, layer):
        key = prefix + f"_bgdatL{layer}.bin"
        dest = Counter(objects(self.data.get(key, END), False))
        for slot, kind, x, y, w, h in objects(source.get(key, END), True):
            if slot:
                obj = slot, kind, x, y, w, h
                ok = dest[obj] > 0
                dest[obj] -= int(ok)
                self.counts[area, f"terrain L{layer}"] += 1
                if not ok:
                    self.log(area, f"L{layer}", "terrain", kind, x*16, y*16, "", "missing")
                continue
            if kind == 97:
                self.counts[area, "battle-only omitted"] += w*h
                continue
            new_slot, new_kind, label = TILES[kind]
            expected = new_slot, new_kind, x, y, w, h
            if kind == 55 and dest[expected] == 0:
                # Minimal builds without the custom shared tile.
                expected = 0, 54, x, y, w, h
            status = "exact" if dest[expected] else "missing"
            if dest[expected]:
                dest[expected] -= 1
            if kind == 45 and status == "exact":
                if "blocks" in self.enabled:
                    status = present(self.rewards, (KEY, area-1, x, y, "outfit::Propeller"))
                else:
                    status = "native fallback"
            for dx in range(w):
                for dy in range(h):
                    self.log(area, f"L{layer}", label, kind, 16*(x+dx), 16*(y+dy),
                             f"{expected[0]}/{expected[1]}", status)

    def other(self, prefix, area, kind, x, y, event, data, zone, layer):
        if kind == 446 and "mist" in self.enabled:
            # The actor references a location, not its own sprite origin.
            location = data & 255
            rects = [unpack_from(">4H", row) for row in wii.rows(self.original[10], 12)
                     if row[8] == location]
            if len(rects) != 1:
                return "missing"
            return present(self.mist, (KEY, area-1, zone, *rects[0], location))
        if kind == 436 and "opening-view" in self.enabled:
            # An X-only marker centers the 496-unit cave view.
            for room in wii.rows(self.converted[9], 28):
                if room[12] != zone:
                    continue
                left, _, width = unpack_from("<3H", room)
                if width != 496 or left + width//2 != x or data != 0:
                    return "missing"
                for bg in wii.rows(self.converted[4], 28):
                    if unpack_from("<H", bg)[0] == room[23] and bg[8:24].rstrip(b"\0") in (b"WDeep", b"WVein"):
                        return "camera anchor"
            return "missing"
        if kind == 310:
            return present(self.signs, (KEY, area-1, zone, x+8, y+16, data))
        if kind == 422:
            key = prefix + "_bgdatL1.bin"
            cell = (x//16, y//16, 1, 1)
            base = Counter(objects(self.data.get(key, END), False))
            if base[(0,30,*cell)]!=1:
                return "missing"
            if not self.guest:
                return "exact"
            branch = Counter(objects(self.guest[key], False))
            if (branch-base != Counter({(0,32,*cell):1}) or
                    base-branch != Counter({(0,30,*cell):1})):
                return "missing"
            return present(self.stops, (KEY, area-1, cell[0]*16+8, cell[1]*16+16))
        if kind in (355, 360) and "pipe-hills" in self.enabled:
            model = int(kind == 360)
            return present(self.pipes, (KEY, area-1, zone, x+8, y+400, data,
                                        model, layer, event >> 8))
        if kind == 212 and "rolling-hills" in self.enabled:
            if self.rooms is None or self.hills is None:
                return "runtime table unverified"
            hills = []
            for room in self.rooms:
                if room[:3] == (KEY, area-1, zone):
                    first, count = room[5:7]
                    hills.extend(self.hills[first:first+count])
            return present(hills, (x+8, y, data, layer))
        if kind in (212, 355, 360):
            return "native fallback"
        return "review"

    def sprites(self, source, prefix, area):
        name = prefix + ".bin"
        self.original = wii.blocks(source[name])
        self.converted = gold.blocks(self.data[name])
        old, new = self.original[7], self.converted[7]
        actors = list(unpack_from("<HHHHI", r) for r in wii.rows(new, 24, END*2))
        for raw in wii.rows(old, 16, END*2):
            kind, x, y, event, data, zone, layer = unpack_from(">4HIBB", raw)
            if kind in ACTORS and not (kind == 310 and "signs" in self.enabled):
                native, dy, label = ACTORS[kind]
                dx = -8 if kind == 156 else 0
                hit = next((r for r in actors if r[:3] == (native, x+dx, y+dy)), None)
                ok = hit is not None
                if kind in (20, 57, 144, 147, 156, 310):
                    expected = (data & 1) if kind == 156 else data
                    ok = ok and hit[3] == event and hit[4] == expected
                if kind == 32:
                    ok = ok and ((hit[4] >> 12) & 3) == ((data >> 8) & 3)
                    label += " " + str(1 + ((data >> 8) & 3))
                if kind == 57:
                    label = ("red " if data & 1 else "green ") + label
                if ok:
                    actors.remove(hit)
                status = ("native anchor" if dy else "exact") if ok else "missing"
            else:
                native = ""
                label = "direction arrow" if kind == 310 else SPECIAL[kind]
                status = self.other(prefix, area, kind, x, y, event, data, zone, layer)
            self.log(area, "actor", label, kind, x, y, native, status)
        self.unmatched.extend((area, *r) for r in actors)

    def run(self, source):
        for area in wii.areas(source):
            prefix = f"course/course{area}"
            for layer in (0, 1, 2):
                self.layer(source, prefix, area, layer)
            self.sprites(source, prefix, area)
        return Counter(row[-1] for row in self.rows)

    def save(self, out):
        out.mkdir(exist_ok=True, parents=True)
        with (out / "locations.csv").open("w", encoding="utf-8", newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow(FIELDS)
            writer.writerows(self.rows)
        areas = {}
        for (area, label), count in sorted(self.counts.items()):
            areas.setdefault(str(area), {})[label] = count
        detail = dict(status=Counter(r[-1] for r in self.rows), areas=areas,
                      unmatchedNativeActors=self.unmatched)
        (out / "totals.json").write_text(json.dumps(detail, indent=2) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pack", type=Path, required=True, help="Build folder with build.json and romfs/")
    parser.add_argument("--stage", type=Path, default=wii.STAGE / "01-01.arc")
    parser.add_argument("--headers", type=Path, help="Directory containing the generated C++ tables")
    parser.add_argument("--out", type=Path, required=True, help="Directory for private CSV and JSON results")
    args = parser.parse_args()
    check = Inspection(args.pack, args.headers)
    summary = check.run(wii.load_wii(args.stage))
    check.save(args.out)
    print(json.dumps(summary))
    if summary["missing"] or check.unmatched:
        raise SystemExit("Missing or unmatched placements. Review locations.csv and totals.json.")


if __name__ == "__main__":
    main()
