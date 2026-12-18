"""Compare two builds that differ only by the TWIN_SECRETS foreground feature."""
import argparse
from pathlib import Path
from struct import unpack_from
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
if __package__:
    from .alpha import END, SHADOW, PIPES, SOIL_RUNS, _cell, install
else:
    from alpha import END, SHADOW, PIPES, SOIL_RUNS, _cell, install
import gold
import routes
import wii


def _mini_course(original):
    """Require exactly the three gated covers and the single rear-layer warp."""
    import extras
    data = gold.load_gold(original)
    stem = "course/course1"
    room = gold.blocks(data[stem + ".bin"])
    layers = {i: data[f"{stem}_bgdatL{i}.bin"] for i in (0, 1, 2)}
    objects = wii.rows(layers[1][:-2], 16)
    shaft = extras.tile(78, 260, 45, 4, 2)
    if objects.count(shaft) != 1:
        raise ValueError("Expected one fallback opening at the last pipe")
    objects[objects.index(shaft)] = extras.tile(78, 259, 45, 5, 2)
    layers[1] = b"".join(objects) + b"\xff\xff"
    actors = wii.rows(room[7], 24, b"\xff" * 4)
    extras.mini_tunnels({"native_layers": layers}, actors, [])
    room[7] = b"".join(actors) + b"\xff" * 4
    data[stem + ".bin"] = gold.rebuild(room)
    for i, layer in layers.items():
        data[f"{stem}_bgdatL{i}.bin"] = layer
    return gold.sarc(data)



def check(original, revised, *, pipes=True):
    if not original.is_dir() or not revised.is_dir():
        raise ValueError("Expected two generated RomFS roots")
    pair = {}
    sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tiles"))
    from tilepacks import NAMES
    from terrain_variants import SETS
    eligible = {NAMES[name] for name in SETS if name in NAMES}
    texture = None
    if pipes:
        from tilepacks import texture
        first = gold.load_gold(original / "Course" / "W01-01.sarc")
        for area, source in enumerate(("Pa1_nohara", "Pa1_chika"), 1):
            block = gold.blocks(first[f"course/course{area}.bin"])[0]
            name = block[32:64].split(b"\0", 1)[0].decode("ascii")
            pair[name] = source
        pair[NAMES["Pa1_suichu"]] = "Pa1_suichu"
    count = 0
    units = set()
    for folder in ["Unit", "Course"]:
        paths = sorted((original / folder).glob("*.sarc"))
        if {p.name for p in paths} != {p.name for p in (revised / folder).glob("*.sarc")}:
            raise ValueError(f"{folder} archive list differs")
        for file in paths:
            new = revised / folder / file.name
            name = file.stem
            if folder == "Unit" and name.startswith("M_WC"):
                old = gold.load_gold(file)
                tex = "BG_tex/" + name + ".ctpk"
                data = bytearray(old[tex][128:])
                start = PIPES if name in pair else SHADOW
                header = old["BG_unt/" + name + "_hd.bin"]
                varied = name in eligible and unpack_from("<H", header, 4)[0] == 0x16
                cells = list(range(start, END))
                if varied:
                    cells.extend(k for base in SOIL_RUNS[1:] for k in range(base, base + 4))
                # Also accept a previous build that already had the shadow
                # samples. Regenerate that exact range from the base cells.
                for cell in (x for x in cells if not PIPES <= x < SHADOW):
                    for off in _cell(cell):
                        data[off:off + 16] = bytes(16)
                install(data, old["BG_chk/d_bgchk_" + name + ".bin"],
                        old["BG_unt/" + name + ".bin"], pair.get(name), texture, varied=varied)
                expected = bytearray(file.read_bytes())
                base = expected.index(old[tex]) + 128
                for cell in cells:
                    for off in _cell(cell):
                        expected[base + off:base + off + 16] = data[off:off + 16]
                if expected != new.read_bytes():
                    raise ValueError(f"{name} contains a color, palette, behavior or sample difference")
                units.add(name)
            elif folder == "Course" and name == "W01-03" and file.read_bytes() != new.read_bytes():
                if _mini_course(file) != new.read_bytes():
                    raise ValueError("Unexpected change beyond the Mini tunnels")
            elif file.read_bytes() != new.read_bytes():
                raise ValueError(f"Unexpected change in {file.name}")
    if not units:
        raise ValueError("No converted slot-1 atlases found")
    areas = layers = 0
    for file in sorted((revised / "Course").glob("W??-??.sarc")):
        if not routes.is_main(file.stem[1:]):
            continue
        count += 1
        data = gold.load_gold(file)
        for n in wii.areas(data):
            areas += 1
            layers += len(data.get(f"course/course{n}_bgdatL0.bin", b"")) > 2
            block = gold.blocks(data[f"course/course{n}.bin"])[0]
            name = block[32:64].split(b"\0", 1)[0].decode("ascii")
            if name.startswith("M_WC") and name not in units:
                raise ValueError(f"{file.name} area {n} uses absent samples in {name}")
    if count != 77:
        raise ValueError(f"Expected 77 main stages, got {count}")
    return {"main": count, "areas": areas, "foreground areas": layers, "checked units": len(units)}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path, help="baseline pack's generated romfs")
    parser.add_argument("revised", type=Path, help="revised pack's generated romfs")
    parser.add_argument("--shadows-only", action="store_true", help="skip the new pipe samples")
    args = parser.parse_args()
    print(check(args.original, args.revised, pipes=not args.shadows_only))
