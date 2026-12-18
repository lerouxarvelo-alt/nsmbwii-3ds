"""Prepare a private workspace from eight already extracted Wii files.

The importer only accepts the published file hashes for USA revision 2.
It has no code for disc images, downloads, keys or absolute user paths.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import tempfile

import motion
import wind
import wii_audio
from wii_mesh import H, u, s, string, brres, group

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "manifests" / "wii-usa-r2.json"


def read_verified(folder, name, size, sha):
    path = folder / name
    if not path.is_file():
        raise ValueError(f"Missing {path}")
    if path.stat().st_size != size:
        raise ValueError(f"Unexpected size for {name}. Check the region and revision.")
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != sha:
        raise ValueError(f"Hash mismatch for {name}. Expected the USA revision 2 version.")
    return data


def unpack(archive):
    """Index U8 files in memory. Never extract by an archive-supplied path."""
    if archive[:4] != b'U\xaa8-':
        raise ValueError("Expected an uncompressed U8 archive")
    root = u(archive, 4)
    count = u(archive, root + 8)
    text = root + count * 12
    stack = [("", count)]
    entries = {}
    for i in range(1, count):
        while i >= stack[-1][1]:
            stack.pop()
        tag, pos, length = struct.unpack_from(">III", archive, root + 12*i)
        name = string(archive, text + (tag & 0xffffff))
        if not name or name in (".", "..") or "/" in name or "\\" in name:
            raise ValueError("Invalid archive component")
        name = stack[-1][0] + name
        if tag >> 24:
            stack.append((name + "/", length))
        elif pos + length <= len(archive) and name not in entries:
            entries[name] = archive[pos:pos+length]
        else:
            raise ValueError("Invalid archive entry")
    return entries


def standalone(b, offset):
    """Relocate CHR0 string references, leaving original keyframes intact."""
    length = u(b, offset+4)
    assert b[offset:offset+4] == b"CHR0" and u(b, offset+8) == 5
    assert s(b, offset+12) == -offset and offset + length <= len(b)
    assert not s(b, offset+20) and not s(b, offset+28)
    directory = offset + s(b, offset+16)
    references = [(offset+24, offset)]
    for i, (_, track, label) in enumerate(group(b, directory)):
        assert label == track+s(b, track) and directory <= track < offset+length
        references.extend([(directory+32+16*i, directory), (track, track)])
    assert len(references) == 1 + 2*H(b, offset+34)
    clip = bytearray(b[offset:offset+length])
    clip += bytes(-len(clip) % 4)
    struct.pack_into(">i", clip, 12, 0)
    strings = {}
    for ref, base in references:
        key = base + s(b, ref)
        if key not in strings:
            end = b.index(b"\0", key)
            assert end - key == u(b, key-4)
            strings[key] = len(clip)+4
            clip += b[key-4:end+1]
            clip += bytes(-len(clip) % 4)
        struct.pack_into(">i", clip, ref-offset, strings[key]-(base-offset))
        assert string(clip, base-offset+s(clip, ref-offset)) == string(b, key)
    return bytes(clip)


def textures(b):
    """NW4R REFT lengths exclude the 64-byte texture header."""
    assert b[:4] == b'REFT'
    start = 24 + u(b, 24)
    p = start + 8
    for _ in range(H(b, start + 4)):
        name = string(b, p+2)
        p += 2 + H(b, p)
        off = start + u(b, p)
        size = u(b, p+4) + 64
        assert off + size <= len(b)
        yield name, b[off:off+size]
        p += 8


def prepare(archives, destination):
    def put(name, content):
        out = destination / name
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(content)

    models = unpack(archives["Object/P_rcha.arc"])["g3d/model.brres"]
    offsets = {name: pos for _, name, pos in brres(models) if models[pos:pos+4] == b"CHR0"}
    groups = {"Ice-block selection": motion.ACTIONS, "Suits": motion.SUITS,
              "Transitions": motion.TRANSITIONS}
    for folder, names in groups.items():
        for name in names:
            put(f"Animations/{folder}/{name}.chr0", standalone(models, offsets[name]))

    for model in ("Mario", "Luigi", "I_penguin", "I_propeller"):
        entry = model if model.startswith("I_") else "model"
        data = unpack(archives[f"Object/{model}.arc"])
        put(f"Suits/{model}.brres", data[f"g3d/{entry}.brres"])

    stock = unpack(archives["Layout/stockItem/stockItem.arc"])
    for name in ("im_penguin_02.tpl", "im_propeller_02.tpl"):
        put(f"Inventory/{name}", stock["arc/timg/" + name])

    effects = dict(textures(archives["Effect/effect_wnmario.breft"]))
    for name, digest in wind.CHECKS.items():
        data = effects["wmy_" + name]
        assert hashlib.sha256(data).hexdigest() == digest
        put(f"Effects/wmy_{name}.reft", data)

    wii_audio.export(archives["Sound/wii_mj2d_sound.brsar"], destination / "Sound")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", type=Path, help="Extracted Wii files root with Object, Effect, Layout and Sound")
    parser.add_argument("--out", type=Path, required=True, help="New folder for private build inputs")
    args = parser.parse_args()
    if not __debug__:
        parser.error("Run without -O so all structural checks are enabled.")
    destination = args.out.resolve()
    if destination.exists() or args.out.is_symlink():
        parser.error("Choose a new directory for --out. Existing files are never replaced.")
    try:
        expected = json.loads(MANIFEST.read_text(encoding="utf-8"))
        archives = {k: read_verified(args.files, k, *v) for k, v in expected.items()}
        destination.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=destination.parent) as working:
            stage = Path(working) / "assets"
            prepare(archives, stage)
            if destination.exists():
                raise ValueError("Destination already exists")
            stage.rename(destination)
    except (OSError, ValueError, AssertionError, KeyError, struct.error) as exc:
        parser.error(str(exc) or "Input archive failed structural checks.")
    print(f"Prepared 65 clips, four models, two icons, six effects and 37 cues in {destination}")


if __name__ == "__main__":
    main()
