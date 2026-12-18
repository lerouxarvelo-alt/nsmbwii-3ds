"""Audit converted Gold stages without launching an emulator or reading any saves."""
import argparse
from collections import Counter
from pathlib import Path
import os
import re
from struct import unpack_from

import gold
import routes
import wii

LEVEL = re.compile(r"(X?)(\d\d-\d\d)\.sarc")
FULL = {
    "stages": 147, "variants": 2, "main": 77, "main-normal": 58, "main-secret": 14,
    "houses": 32, "ambushes": 24, "cannons": 6, "coin-battles": 5, "main-star-coin-ids": 231,
}


def validate(path):
    """Validate the file that will be handed to the installer, including donor rooms."""
    match = LEVEL.fullmatch(path.name)
    if not match:
        raise ValueError(f"Unexpected course name {path.name}")
    variant, stage = match.groups()
    if variant and stage not in ("03-04", "03-05", "07-24"):
        raise ValueError(f"Unexpected course variant {path.name}")
    files = gold.load_gold(path)
    rooms = routes.read(files)
    if 1 not in rooms or sorted(rooms) != list(range(1, len(rooms) + 1)):
        raise ValueError(f"Nonconsecutive areas in {path.name}")
    stats = {index: {} for index in rooms}
    routes.summarize(stage, files, stats)
    audit = routes.review(stage, rooms)
    audit["start"] = rooms[1][1][16]
    if stage == "08-24" and audit["midpoints"] != [((1, 1), 10)]:
        raise ValueError(f"{path.name} must use the Wii lobby checkpoint")
    audit["poles"] = []
    audit["entryIds"] = []
    for index, parts in rooms.items():
        bank_names = gold.names(parts[0])
        if len(bank_names) != 4:
            raise ValueError(f"{path.name} area {index} has an invalid tileset table")
        for layer, data in wii.layers(files, index).items():
            for row in wii.rows(data, 16, b"\xff\xff"):
                key, x, y, width, height = unpack_from("<5H", row)
                slot = key >> 12
                if slot >= 4 or not bank_names[slot]:
                    raise ValueError(f"{path.name} area {index} layer {layer} uses empty bank {slot}")
                if not width or not height:
                    raise ValueError(f"{path.name} area {index} has an empty object at {x},{y}")
        for actor in wii.rows(parts[7], 24, routes.FF):
            if unpack_from("<H", actor)[0] == 320 and (actor[8]&15)>13:
                raise ValueError(f"{path.name} area {index} has a rail wider than the Gold collider")
            if unpack_from("<H", actor)[0] == 97:
                audit["poles"].append((index, actor[16], bool(actor[11] & 0x10)))
        audit["entryIds"].append([row[8] for row in wii.rows(parts[6], 24)])
    return audit


def check(directory, full=False):
    paths = sorted(path for path in directory.glob("*.sarc") if LEVEL.fullmatch(path.name))
    if not paths:
        raise ValueError(f"No converted course archives found in {directory}")
    summary = Counter()
    reports = {}
    for path in paths:
        audit = validate(path)
        stage = audit["stage"]
        reports[path.stem] = audit
        if path.stem.startswith("X"):
            summary["variants"] += 1
            base = reports.get(stage)
            if base is None:
                raise ValueError(f"Missing base archive for {path.name}")
            for key in ("entryIds", "poles", "coins", "midpoints"):
                if base[key] != audit[key]:
                    raise ValueError(f"{stage} variant changed {key}")
            if path.read_bytes() == (directory / (stage + ".sarc")).read_bytes():
                raise ValueError(f"{stage} variants are identical")
            if stage == "07-24":
                if base["start"] != 0 or audit["start"] != 4:
                    raise ValueError("The 7-Castle routes require the hall and sky entrances")
                if base["isolated"] != [(1, 1)] or audit["isolated"]:
                    raise ValueError("Unexpected 7-Castle route connectivity")
            continue

        summary["stages"] += 1
        summary["areas"] += audit["areas"]
        number = int(stage[3:])
        if routes.is_main(stage):
            summary["main"] += 1
            summary["main-areas"] += audit["areas"]
            summary["main-zones"] += audit["zones"]
            summary["main-star-coin-ids"] += len(set(audit["coins"]))
            for _, _, secret in audit["poles"]:
                summary["main-secret" if secret else "main-normal"] += 1
        elif 26 <= number <= 29:
            summary["houses"] += 1
        elif 33 <= number <= 35:
            summary["ambushes"] += 1
        elif number == 36:
            summary["cannons"] += 1
        elif number == 20:
            summary["coin-battles"] += 1
    if full:
        expected_set = FULL.copy()
        if os.getenv("TWIN_SKY_GATE") == "1" or "X07-24" in reports:
            expected_set["variants"] += 1
        if reports.get("07-24", {}).get("isolated") and "X07-24" not in reports:
            raise ValueError("Missing sky route for 7-Castle")
        for key, expected in expected_set.items():
            if summary[key] != expected:
                raise ValueError(f"Expected {expected} {key}, found {summary[key]}")
    return summary, reports


def main():
    root = os.getenv("NSMB_DUAL_OUT")
    default = Path(root).expanduser() / "course" if root else Path(__file__).resolve().parent / "out"
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, nargs="?", default=default)
    parser.add_argument("--full", action="store_true", help="Require the full retail inventory")
    args = parser.parse_args()
    summary, reports = check(args.directory, args.full)
    for label, count in sorted(summary.items()):
        print(label, count)
    for name, report in reports.items():
        if report["isolated"] and routes.is_main(report["stage"]):
            print(name, "isolated source rooms", report["isolated"])


if __name__ == "__main__":
    main()
