"""Enable Gold's moving launcher mode on Wii rising/falling Bill Blasters."""
from argparse import ArgumentParser
from pathlib import Path
from shutil import copyfile
from struct import pack, unpack_from

import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'course'))
import gold
import wii

HERE = Path(__file__).resolve().parent
HEADERS = ("WiiBlasterGame.hpp",)
HOOKS = (0x0025c940, 0x0025b908)
ROOMS = {"07-02":5, "07-04":9, "07-22":9}
MARKER = 0x57424c32


def placements(stage):
    room = wii.load_wii(wii.STAGE/(stage+".arc"))["course/course1.bin"]
    result = {}
    for row in wii.rows(wii.blocks(room)[7],16,b"\xff"*4):
        kind,x,y,d = unpack_from(">3H2xI",row)
        if kind==338:
            result[x,y] = d
    if len(result)!=ROOMS[stage]:
        raise ValueError("Unexpected Wii moving launcher count for " + stage)
    return result


def patch_course(data,stage):
    src = placements(stage)
    files = gold.load_gold(data)
    key = "course/course1.bin"
    parts = gold.blocks(files[key])
    rows = []
    for row in wii.rows(parts[7],24,b"\xff"*4):
        t,x,y = unpack_from("<3H",row)
        if t==115 and (x,y) in src:
            d = src.pop((x,y))
            # Gold mode 2 accepts the Wii shooting direction, Z-order,
            # endpoint mask, speed and two heights without rearrangement.
            high = max(d&15,(d>>4)&15)
            static = ((d>>20)&3)<<8 | high<<4
            if unpack_from("<II",row,8) not in ((static,0),(d,MARKER)):
                raise ValueError("Conflicting native blaster at " + repr((stage,x,y)))
            row = row[:8]+pack("<II",d,MARKER)+row[16:]
        rows.append(row)
    if src:
        raise ValueError("Missing converted launchers in " + stage)
    parts[7] = b"".join(rows)+b"\xff"*4
    files[key] = gold.rebuild(parts)
    return gold.sarc(files)


def install(romfs):
    updated = {}
    for stage in ROOMS:
        path = Path(romfs)/"Course"/("W"+stage+".sarc")
        updated[path] = patch_course(path.read_bytes(),stage)
    for path,data in updated.items():
        if data!=path.read_bytes():
            path.write_bytes(data)


def apply(source,romfs):
    source = Path(source)
    main = source/"NSMB2.cpp"
    text = main.read_text()
    include = '#include "WiiBlasterGame.hpp"'
    if include not in text:
        before = '#include "WiiTerrain.hpp"'
        if text.count(before)!=1:
            raise ValueError("Expected one campaign header in the source")
        text = text.replace(before,before+"\n"+include)
    install(romfs)
    for filename in HEADERS:
        copyfile(HERE/filename,source/filename)
    main.write_text(text)


if __name__=="__main__":
    if len(sys.argv)==2:
        install(Path(sys.argv[1]))
        sys.exit(0)
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("source",type=Path)
    parser.add_argument("romfs",type=Path)
    args=parser.parse_args()
    apply(args.source,args.romfs)
