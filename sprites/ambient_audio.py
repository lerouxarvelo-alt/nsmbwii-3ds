"""Optional environment, rescue and map cues for a private Gold build.

Use build(mount=True) in place of rider_audio.build() when enabling both.
Use build(mount=False) without Yoshi. Call install(source, romfs) last.
All instruments, timings, control flow, samples and gain come from the
user's sound archives. This file describes positions within those archives.
"""
import argparse
import os
from pathlib import Path
from shutil import copyfile
from tempfile import TemporaryDirectory
from typing import NamedTuple, Tuple

if __package__:
    from . import rider_audio as mixer
else:
    import rider_audio as mixer


class Event(NamedTuple):
    name: str
    index: int
    length: int
    programs: Tuple[int, ...]
    references: Tuple[int, ...] = ()
    fragment: Tuple[int, int] = (0, 0)


# All offsets are from the sequence event entry. References name the
# first byte of a 24-bit big-endian address. The optional shared phrase
# is addressed from the beginning of the original RSEQ data section.
EVENTS = (
    Event("ChestAppear", 595, 99, (5, 10, 17), (2, 40, 46, 52, 58, 64)),
    Event("ChestShake", 596, 44, (5,), (2, 40)),
    Event("ChestOpen", 597, 27, (0, 9)),
    Event("ToadGift", 598, 57, (5, 38), (2, 53)),
    Event("BalloonBreak", 646, 15, (0,)),
    Event("ToadFound", 1085, 12, (0,)),
    Event("ToadHelp", 1087, 8, (0,)),
    Event("MarioRescue", 859, 9, (0,), (5,), (0x22, 16)),
    Event("LuigiRescue", 930, 7, (0,), (3,), (0x22, 16)),
    Event("MapFoot", 1540, 6, (0,), (3,), (0x109, 16)),
    Event("MapFootL", 1541, 6, (0,), (3,), (0x109, 16)),
    Event("MapPipe", 1569, 14, (2,)),
    Event("MapUnlock", 1539, 84, (10, 28, 58), (2, 7)),
    Event("CannonAppear", 669, 66, (8, 21), (2, 18)),
    Event("CannonTurn", 670, 107, (15, 26, 51, 80), (2, 7)),
    Event("CannonAim", 671, 45, (10, 20), (2,)),
    Event("CannonShot", 672, 90, (22, 44, 55, 72), (2, 7, 12, 17, 67)),
    Event("CannonShine", 673, 141, (5, 56), (2,)),
    Event("SandSign", 775, 22, (0,)),
    Event("SandSpout", 776, 53, (0,), (47,)),
    Event("Wind", 779, 263, (10, 88), (2, 7, 84, 151, 259)),
    Event("CloudBlock", 634, 134, (17, 63), (2, 7, 12, 39, 47, 55, 83, 91, 109, 118)),
    Event("ClampClose", 517, 33, (0,)),
    Event("ClampOpen", 518, 24, (0,)),
    Event("RemoteControlOn", 678, 6, (0,)),
    Event("RemoteControlOff", 679, 6, (0,)),
    Event("RemoteSlide", 684, 118, (5, 63), (2,)),
    Event("RemoteStop", 685, 23, (0,)),
    Event("CoinClap", 183, 19, (19, 32), (2, 8, 15), (1, 24)),
    Event("IcicleSign", 729, 41, (0,), (37,)),
    Event("IcicleBreak", 730, 26, (0,)),
    Event("IcicleBigSign", 731, 5, (5,), (1, 42), (0x2235, 41)),
    Event("IcicleBigLand", 732, 101, (17, 29, 45, 75), (2, 7, 12)),
    Event("SnakeBlock", 636, 15, (0,)),
    Event("BoltMove", 704, 37, (0,), (34,), (7584, 1)),
    Event("BoltReturn", 706, 19, (0,), (15,)),
    Event("BeamClick", 683, 8, (2,)),
    Event("CoinBound", 570, 30, (13,), (2, 27), (1759, 1)),
)

if os.getenv("TWIN_LARRY_RETREAT") == "1":
    EVENTS += (
        Event("LarryDown", 1315, 54, (10, 21, 29), (2, 7)),
        Event("LarryBounce", 1316, 24, (5, 16), (2,)),
        Event("LarrySettle", 1317, 24, (5, 16), (2,)),
        Event("LarryWake", 1318, 43, (0, 6)),
        Event("LarryLand", 1319, 11, (0,)),
        Event("LarryEscape", 1320, 59, (10, 34), (2, 7, 55)),
    )


# daKameckForCastleDemo_c holds four effects and plays one voice.
# FlyMagic and MagicStage each contain both passes, including the
# reversed pan. Their final waits are closed by the in-game hold API.
if os.getenv("TWIN_LARRY_BLOCKS") == "1":
    EVENTS += (
        Event("KamekBrake", 1427, 138, (22, 117), (2, 7, 12, 17, 52, 68, 84, 98)),
        Event("KamekNotice", 1242, 6, (0,)),
        Event("KamekStart", 1428, 132, (20, 112), (2, 7, 12, 17, 49, 65, 81, 95)),
        Event("KamekFlyMagic", 1430, 419, (37, 151, 206, 379, 400),
              (2, 7, 12, 17, 22, 27, 32, 90, 104, 118, 132, 396, 415)),
        Event("KamekMagicStage", 1431, 62, (0,), (58,)),
    )


# Some programs select a sample by note range. Each program change in
# these particular phrases uses a single such range. In CannonShot the
# three tracks for program 132 use low, middle and high samples separately.
SPLITS = {
    (596, 5): (64, 69),
    (669, 21): (116, 60),
    (670, 51): (116, 60),
    (670, 80): (114, 60),
    (672, 22): (132, 60),
    (672, 44): (132, 36),
    (672, 55): (132, 96),
}

# Percentage of original gain. These one-shots overlap course music and
# often another voice or effect. Keep modest headroom in the Gold mixer.
# Map footsteps and sustained environmental loops retain the disc gain.
GAIN = {
    "ChestAppear": 92, "ToadGift": 92,
    "MarioRescue": 71, "LuigiRescue": 71,
    "CannonAppear": 94, "CannonTurn": 86, "CannonShot": 67, "SandSign": 92,
}


def instrument(archive, bank, number, event, offset):
    start, size, _, _ = archive.bank(bank)
    data = archive.raw[start:start + size]
    base = mixer.u(data, 16) + 8
    row = base + 4 + number * 8
    if data[row + 1] == 1:
        return archive.instrument(bank, number)
    if data[row + 1] != 2 or (event, offset) not in SPLITS:
        raise ValueError(f"Unsupported program {number} at {event}+{offset}")
    expected, note = SPLITS[event, offset]
    if number != expected:
        raise ValueError("Key-split program changed")
    address = base + mixer.u(data, row + 4)
    count = data[address]
    if count not in (2, 3):
        raise ValueError("Unexpected instrument split")
    for part in range(count):
        if note <= data[address + 1 + part]:
            wave = base + mixer.u(data, address + 8 + 8 * part)
            return mixer.u(data, wave), data[wave + 4:wave + 20]
    raise ValueError("Missing key range")


def compile_event(archive, event, meta, score, program):
    """Translate one local RSEQ phrase, including any multi-byte programs."""
    pos = meta["position"]
    shared, size = event.fragment
    code = bytearray(score[pos:pos + event.length] + score[shared:shared + size])
    if len(code) != event.length + size or code[-1] not in (0xFD, 0xFF):
        raise ValueError("Truncated phrase for " + event.name)

    removed = []
    for k in event.programs:
        if code[k] != 0x81:
            raise ValueError("Missing program for " + event.name)
        number = code[k + 1]
        if number >= 128:
            if code[k + 2] >= 128:
                raise ValueError("Unexpected program size")
            number = ((number & 127) << 7) + code[k + 2]
            removed.append(k + 2)
        bank = meta["bank"]
        code[k + 1] = program(bank, *instrument(archive, bank, number, event.index, k))

    def local(k):
        return k - sum(prior < k for prior in removed)

    for k in event.references:
        if code[k - 1] not in (0x89, 0x8A) and code[k - 2] != 0x88:
            raise ValueError("Unexpected sequence branch")
        address = int.from_bytes(code[k:k + 3], "big")
        if shared <= address < shared + size:
            address = pos + event.length + address - shared
        if not pos <= address < pos + len(code):
            raise ValueError("Non-local branch for " + event.name)
        code[k:k + 3] = (pos + local(address - pos)).to_bytes(3, "big")
    for k in reversed(removed):
        del code[k]
    volume = (meta["volume"] * GAIN.get(event.name, 100) + 50) // 100
    return dict(meta, volume=volume, commands=code.hex(), patches=list(map(local, event.programs)),
                relocs=list(map(local, event.references)))


def additions(archive, cues, program):
    cache = {}

    def cached(bank, wave, params):
        key = (bank, wave, params)
        if key not in cache:
            cache[key] = program(*key)
        return cache[key]

    names = {value[0]: name for name, value in archive.events.items()}
    for event in EVENTS:
        if event.name in cues:
            raise ValueError("Duplicate sound " + event.name)
        meta, score = archive.event(names[event.index])
        cues[event.name] = compile_event(archive, event, meta, score, cached)


def ambient_header(first):
    lines = ["#pragma once", "#define WII_AMBIENT_SOUNDS 1", "#define WII_SNAKE_SOUND 1", "#define WII_BOLT_SOUND 1",
             "namespace wii_ambient {", "enum : unsigned {"]
    if any(e.name == "LarryEscape" for e in EVENTS):
        lines.insert(1, "#define WII_LARRY_SOUNDS 1")
    if any(e.name == "KamekFlyMagic" for e in EVENTS):
        lines.insert(1, "#define WII_CASTLE_SOUNDS 1")
    lines.extend(f"    {event.name}=0x{first + j:08X}," for j, event in enumerate(EVENTS))
    lines.extend(["};", "}", ""])
    return "\n".join(lines).encode()


def build(mount=True, output=mixer.OUTPUT,
          original=mixer.GOLD / "Sound" / "BigRedSound.bcsar", sound=mixer.WII_SOUND):
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output) as temp:
        data, names = mixer.make(Path(original).read_bytes(), Path(sound).read_bytes(),
                                 Path(temp), mount=mount, extra=additions)
    count = len(names) - len(EVENTS)
    if count != (26 if mount else 0) or names[count:] != tuple(event.name for event in EVENTS):
        raise ValueError("Unexpected campaign event order")
    files = {"BigRedSound.bcsar": data,
             "WiiAmbientSounds.hpp": ambient_header(mixer.FIRST_NEW + count)}
    if mount:
        files["WiiRiderSounds.hpp"] = mixer.mount_header(names[:count])
    for name, binary in files.items():
        temporary = output / (name + ".tmp")
        temporary.write_bytes(binary)
        temporary.replace(output / name)
    print("Verified", mixer.FIRST_NEW & 0xFFFFFF, "prior events,",
          count, "mount and", len(EVENTS), "campaign cues")
    print("Sound archive", len(data), "bytes", mixer.digest(data))


def install(source, romfs, generated=mixer.OUTPUT):
    source, generated = Path(source), Path(generated)
    sound_dir = Path(romfs) / "Sound"
    sound_dir.mkdir(parents=True, exist_ok=True)
    copyfile(generated / "WiiAmbientSounds.hpp", source / "WiiAmbientSounds.hpp")
    copyfile(generated / "BigRedSound.bcsar", sound_dir / "BigRedSound.bcsar")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--no-mount", action="store_true")
    parser.add_argument("--output", type=Path, default=mixer.OUTPUT)
    parser.add_argument("--gold", type=Path, default=mixer.GOLD / "Sound" / "BigRedSound.bcsar")
    parser.add_argument("--wii", type=Path, default=mixer.WII_SOUND)
    args = parser.parse_args()
    build(not args.no_mount, args.output, args.gold, args.wii)
