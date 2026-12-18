#!/usr/bin/env python3
"""Check a local build or a copied title directory, without writing anything."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

MANIFESTS = Path(__file__).resolve().parents[1] / "manifests"
TITLE_ID = 0x0004000000137E00


def require(ok, detail):
    if not ok:
        raise ValueError(detail)


def verify(folder, modified=False):
    expected = json.loads((MANIFESTS / "usa-gold.json").read_text())
    regions = json.loads((MANIFESTS / "overlay-regions.json").read_text())
    require(len(expected) == 11 and len(regions) == 6, "Incomplete manifest")
    require(folder.is_dir(), "Supply the directory containing code.bin, exheader.bin and romfs")
    for name, info in expected.items():
        path = folder / name
        require(path.is_file(), f"Missing {name}")
        if not modified:
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            require(digest == info["patched"], f"Wrong release digest for {name}")
    extras = [p.relative_to(folder).as_posix() for p in folder.rglob("*")
              if p.is_file() and not p.name.startswith(".") and p.relative_to(folder).as_posix() not in expected]
    if extras:
        print("WARNING  Additional files may interfere with the mod", sorted(extras))
    if modified:
        print("SKIP  release digests for a modified build")
    else:
        print("PASS  all 11 release SHA-256 checks")

    header = (folder / "exheader.bin").read_bytes()
    code = (folder / "code.bin").read_bytes()
    require(len(header) in (1024, 2048), "Unexpected exheader size")
    require(struct.unpack_from("<Q", header, 0x200)[0] == TITLE_ID, "Wrong title ID")
    segments = [struct.unpack_from("<III", header, address) for address in (16, 32, 48)]
    cursor = 0x100000
    for start, pages, length in segments:
        require(start == cursor and 0 < length <= pages * 4096 and (length+4095)//4096 == pages,
                "Unexpected segment layout")
        cursor += pages * 4096
    require(cursor - 0x100000 == len(code), "Unexpected executable size")
    text_pages, data_pages = segments[0][1], segments[1][1]
    slot = 4096 * text_pages + segments[1][2]
    require(slot + 39 <= 4096 * (text_pages + data_pages) and not any(code[slot:slot+39]),
            "Expected space for the RomFS path")
    for name, region in regions.items():
        start = region["offset"]
        block = code[start:start + region["size"]]
        require(hashlib.sha256(block).hexdigest() == region["sha256"],
                f"Unexpected modification in the {name} region")
    print("PASS  USA Gold title, segment layout, path space and six LayeredFS reference regions")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--modified", action="store_true", help="Skip only the 11 release digests")
    args = parser.parse_args()
    try:
        verify(args.folder, args.modified)
    except (ValueError, OSError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
