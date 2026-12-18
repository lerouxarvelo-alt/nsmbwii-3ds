"""Convert local Wii stage archives into native Gold course archives."""
import argparse
import json
import os
from pathlib import Path
import re
from struct import pack, pack_into, unpack_from
import sys

HERE = Path(__file__).resolve().parent
for directory in (HERE.parent / "tiles", HERE.parent / "sprites", HERE):
    if str(directory) not in sys.path:
        sys.path.insert(0, str(directory))

import backgrounds
import profile_flags
import boss
import extras
import gold
import routes
import sprites
import switch
import tiles
import wii
from wii import rows

FF = b"\xff" * 4
MUSIC = backgrounds.MUSIC


def default_output():
    root = os.getenv("NSMB_DUAL_OUT")
    return Path(root).expanduser() / "course" if root else HERE / "out"


def settings(stage, area, source):
    """Convert event bits, horizontal wrap, signed timer and starting entrance."""
    data = bytearray(24)
    events_lo, events_hi, wrap, timer = unpack_from(">IIHh", source)
    seconds = min(999, max(1, timer + 200))
    pack_into("<IIHH", data, 0, events_lo, events_hi, wrap & 8, seconds)
    data[13:16] = bytes([100, 100, 100])
    data[16] = source[16]
    data[17] = 6
    data[19] = int(stage.endswith("-21"))
    data[20] = 50
    return bytes(data)


def entrances(source):
    result = []
    for row in rows(source, 20):
        x, y, cx, cy = unpack_from(">HHhh", row)
        flags = unpack_from(">H", row, 16)[0]
        if not any(row[9:11]) and row[11] in (0, 1):
            flags |= 0x80
        result.append(dict(
            x=x, y=y, cx=cx, cy=cy, id=row[8], destarea=row[9], destid=row[10],
            type=row[11], zone=row[13], flags=flags, layer=row[14], order=0,
        ))
    return result


def encode_entrances(data):
    return b"".join(pack(
        "<HHhh4BxBBxH2xB3x", e["x"], e["y"], e["cx"], e["cy"], e["id"],
        e["destarea"], e["destid"], e["type"], e["zone"], e["layer"], e["flags"], e["order"],
    ) for e in data)


def zones(source):
    result = []
    for row in rows(source, 24):
        x, y, width, height = unpack_from(">4H", row)
        result.append(dict(
            x=x, y=y, w=max(320, width), h=max(192, height), id=row[12],
            bound=row[13], music=MUSIC.get(row[22], 1), tracking=6 if row[20] == 6 else 0,
            bg=row[18], progress=0,
        ))
    return result


def records(data):
    if isinstance(data, (bytes, bytearray)):
        return rows(bytes(data), 24, FF if len(data) % 24 == 4 else b"")
    return [bytes(row) for row in data]


def convert(stage, area, b, layers, active=False):
    """Convert one room, calling both adapters before serializing their shared state."""
    ctx = dict(zones=zones(b[9]), entrances=entrances(b[6]), stats={})
    # The second-room boss door in 06-24 is tagged as zone 0 in the source.
    # Only change the zone when a single rectangle contains the entrance.
    for e in ctx["entrances"]:
        inside = [
            z["id"] for z in ctx["zones"]
            if z["x"] <= e["x"] < z["x"] + z["w"] and z["y"] <= e["y"] < z["y"] + z["h"]
        ]
        if len(inside) == 1:
            e["zone"] = inside[0]

    boss.configure(stage, area, ctx)
    extras.crosslinks(stage, area, ctx)
    names, converted = tiles.convert(stage, area, b, layers, ctx)
    ctx.update(tilesets=names, native_layers=converted)
    switch.apply(stage, area, b, layers, ctx, active)

    actors = records(sprites.convert(stage, area, b, layers, ctx))
    if "sprite_rewards" in ctx:
        ctx["stats"]["spriteRewards"] = ctx["sprite_rewards"]
    actors += records(ctx.get("extra_sprites", []))
    if any(len(row) != 24 for row in actors):
        raise ValueError(f"Invalid Gold sprite in {stage} area {area}")
    if os.getenv("TWIN_ROTORS")=="1":
        import rotors
        count=rotors.adapt(stage,area,b[7],actors)
        if count:ctx["stats"]["rotors"]=count
    boss.finish(ctx, actors)
    extras.adapt_transfers(stage, area, ctx, actors)
    if ctx.get("extraTiles"):
        native = ctx["native_layers"]
        native[1] = native.get(1, b"\xff\xff")[:-2] + b"".join(ctx["extraTiles"]) + b"\xff\xff"

    actors.sort(key=lambda row: row[16])
    actor_ids = {unpack_from("<H", row)[0] for row in actors}
    parts = [b""] * gold.SECTION_COUNT
    parts[0] = gold.encode_names(ctx["tilesets"])
    parts[1] = settings(stage, area, b[1])
    if area == 1 and extras.sky_gate(stage):
        start = 4 if active else 0
        parts[1] = parts[1][:16] + bytes([start]) + parts[1][17:]
        ctx["stats"]["startEntrance"] = start
    parts[2] = b"".join(pack("<4i4H4x", *unpack_from(">4i4H", row)) for row in rows(b[2], 24))
    parts[3] = bytes(8)
    parts[5] = pack("<HHH14x", 0, 0xFFFF, 0xFFFF)
    parts[6] = encode_entrances(ctx["entrances"])
    parts[7] = b"".join(actors) + FF
    parts[8] = b"".join(pack("<Hxx", actor_id) for actor_id in sorted(actor_ids))
    parts[10] = b"".join(pack("<4HB3x", *unpack_from(">4HB", row)) for row in rows(b[10], 12))
    parts[13] = b"".join(pack("<BBHHH4x", *unpack_from(">BBHHH", row)) for row in rows(b[12], 8))
    parts[14] = b"".join(pack("<HHffh6x", *unpack_from(">HHffh", row)) for row in rows(b[13], 16))
    parts[9], parts[4] = backgrounds.encode(ctx, stage, area, b)

    key = f"course/course{area}"
    output = {key + ".bin": gold.rebuild(parts)}
    if gold.blocks(output[key + ".bin"]) != parts:
        raise ValueError(f"Gold section round trip failed in {stage} area {area}")
    for index, layer in ctx["native_layers"].items():
        rows(layer, 16, b"\xff\xff")
        output[f"{key}_bgdatL{index}.bin"] = bytes(layer)
    ctx["stats"].update(zones=ctx["zones"], entrances=ctx["entrances"], spriteCount=len(actors))
    return output, ctx["stats"]


def build(path, active=False):
    """Return a packed Gold SARC and JSON-safe per-area diagnostics."""
    path = Path(path)
    files = wii.load_wii(path)
    stage = path.stem
    inputs = {
        i: (wii.blocks(files[f"course/course{i}.bin"]), wii.layers(files, i))
        for i in wii.areas(files)
    }
    if 1 not in inputs:
        raise ValueError(f"Missing course/course1.bin in {path.name}")
    if stage == "08-24":
        boss.join_bowser_lobby(inputs)

    donors = []
    if stage in boss.DONORS:
        donors = [3, 4] if stage == "08-24" else [2]
    output, stats = {}, {}
    for i in sorted(set(inputs) | set(donors)):
        if i in donors:
            converted, stats[i] = boss.donor(stage, i)
        else:
            converted, stats[i] = convert(stage, i, *inputs[i], active=active)
        output.update(converted)
    extras.finish(stage, output, stats, inputs)
    routes.lay_out(stage, output, stats, active)
    routes.summarize(stage, output, stats)

    packed = gold.sarc(output)
    if gold.load_gold(packed) != output:
        raise ValueError(f"SARC round trip failed for {stage}")
    return packed, stats


def publish(directory, name, data):
    target = directory / name
    pending = target.with_suffix(target.suffix + ".tmp")
    pending.write_bytes(data)
    pending.replace(target)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stages", nargs="*", help="Wii stage IDs, e.g. 01-01 03-04. Default all.")
    parser.add_argument("--out", type=Path, default=default_output(), help="Destination for private files")
    parser.add_argument("--check", action="store_true", help="Convert in memory without writing courses")
    args = parser.parse_args()
    todo = args.stages or [path.stem for path in wii.levels()]
    if not todo:
        parser.error("Set NSMBW_STAGE to the extracted Stage folder containing NN-NN.arc files.")
    if not gold.COURSES.is_dir():
        parser.error("Set NSMB2_ROMFS to the extracted Gold RomFS containing Course and Unit.")
    if not (wii.STAGE / "Texture").is_dir():
        parser.error("Missing Texture directory under NSMBW_STAGE.")
    if any(not re.fullmatch(r"\d\d-\d\d", stage) for stage in todo):
        parser.error("Expected two-digit stage IDs such as 01-01.")
    if not args.check:
        args.out.mkdir(exist_ok=True, parents=True)
        # Invalidate before changing any file. A partial conversion is
        # never a replacement for a complete, verified set of courses.
        (args.out/'course-options.json').unlink(missing_ok=True)
        (args.out/'world-one-options.json').unlink(missing_ok=True)

    stats = {}
    for stage in todo:
        path = wii.STAGE / (stage + ".arc")
        if not path.is_file():
            parser.error(f"Missing stage {path}")
        packed, stats[stage] = build(path)
        if not args.check:
            publish(args.out, stage + ".sarc", packed)
        print(stage, len(packed), "bytes,", len(stats[stage]), "areas")
        if stage in switch.STAGES or extras.sky_gate(stage):
            live, detail = build(path, active=True)
            if not args.check:
                publish(args.out, "X" + stage + ".sarc", live)
            for index, area in detail.items():
                if stage in switch.STAGES:
                    stats[stage][index]["switchOn"] = area["switch"]
                elif index == 1:
                    stats[stage][index]["skyEntrance"] = area["startEntrance"]
            print("X" + stage, len(live), "bytes,", len(detail), "areas")

    report = (json.dumps(stats, indent=2) + "\n").encode("utf-8")
    if args.check:
        print("Checked", len(stats), "stages in memory")
        return
    publish(args.out, "report.json", report)
    boss.table(args.out / "bosses.csv")
    extras.audit_ambushes(args.out / "ambushes.csv", stats)
    counts = backgrounds.audit(args.out / "backgrounds.csv", stats)
    print(len(counts), "native backgrounds for", sum(counts.values()), "zones")
    if not args.stages and len(stats)==147:
        publish(args.out, "course-options.json", profile_flags.generated(os.environ))
    world_one={p.stem for p in wii.levels() if p.stem.startswith('01-')}
    if len(world_one)==20 and world_one<=stats.keys():
        publish(args.out,"world-one-options.json",profile_flags.generated(os.environ))
    print("Wrote", len(stats), "stages under", args.out)


if __name__ == "__main__":
    main()
