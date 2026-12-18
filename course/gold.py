"""Read and build the little-endian 3DS course SARC format."""
import os
from pathlib import Path
from struct import pack, pack_into, unpack_from

from wii import rows

ROOT = Path(__file__).resolve().parent.parent
BASE = Path(os.getenv("NSMB2_ROMFS", ROOT.parent / "assets")).expanduser().resolve()
COURSES = BASE / "Course"
if not os.getenv("NSMB2_ROMFS") and (ROOT / "native" / "Course").is_dir():
    COURSES = ROOT / "native" / "Course"

SECTION_COUNT = 17
HASH_MULTIPLIER = 101
VERSION = 0x100


def hashname(name):
    value = 0
    for byte in name.encode("ascii"):
        value = (value * HASH_MULTIPLIER + byte) & 0xFFFFFFFF
    return value


def load_gold(path):
    """Validate the SFAT and SFNT tables, returning raw named members."""
    data = Path(path).read_bytes() if isinstance(path, (str, Path)) else bytes(path)
    if len(data) < 40:
        raise ValueError("Truncated SARC")
    magic, size, bom, length, offset, version = unpack_from("<4sHHIII", data)
    if (magic, size, bom, length, version) != (b"SARC", 20, 0xFEFF, len(data), VERSION):
        raise ValueError("Invalid course SARC header")
    magic, size, count, multiplier = unpack_from("<4sHHI", data, 20)
    if (magic, size, multiplier) != (b"SFAT", 12, HASH_MULTIPLIER):
        raise ValueError("Invalid SARC allocation table")
    strings = 40 + 16 * count
    if not strings <= offset <= length or data[strings - 8:strings] != b"SFNT\x08\0\0\0":
        raise ValueError("Invalid SARC name table")

    files = {}
    for index in range(count):
        digest, flags, start, end = unpack_from("<IIII", data, 32 + index * 16)
        cursor = strings + (flags & 0xFFFFFF) * 4
        terminator = data.find(b"\0", cursor, offset)
        if not flags >> 24 or terminator <= cursor:
            raise ValueError("Invalid SARC member name")
        name = data[cursor:terminator].decode("ascii")
        if name in files or digest != hashname(name) or not 0 <= start <= end <= length - offset:
            raise ValueError(f"Invalid SARC member {name}")
        files[name] = data[offset + start:offset + end]
    return files


def blocks(data):
    """Read a Gold area, indexing the 17 sections from zero."""
    table_size = SECTION_COUNT * 8
    if len(data) < table_size:
        raise ValueError("Truncated Gold section table")
    parts = []
    for index in range(SECTION_COUNT):
        offset, size = unpack_from("<II", data, 8 * index)
        if (size and offset < table_size) or offset + size > len(data):
            raise ValueError(f"Invalid Gold section {index}")
        parts.append(bytes(data[offset:offset + size]))
    return parts


def align(buffer):
    buffer.extend(b"\0" * (-len(buffer) % 4))


def sarc(files):
    """Pack a deterministic SARC ordered by the native filename hash."""
    names = bytearray(b"SFNT\x08\0\0\0")
    body = bytearray()
    fat = bytearray(pack("<4sHHI", b"SFAT", 12, len(files), HASH_MULTIPLIER))
    for name, value in sorted(files.items(), key=lambda item: (hashname(item[0]), item[0])):
        if not name or "\0" in name:
            raise ValueError("Invalid SARC member name")
        align(names)
        align(body)
        name_word = 0x01000000 + (len(names) - 8) // 4
        fat += pack("<IIII", hashname(name), name_word, len(body), len(body) + len(value))
        names += name.encode("ascii") + b"\0"
        body += value
    header = bytearray(pack("<4sHHIII", b"SARC", 20, 0xFEFF, 0, 0, VERSION))
    header += fat + names
    align(header)
    pack_into("<II", header, 8, len(header) + len(body), len(header))
    return bytes(header + body)


def rebuild(parts):
    """Build a new 17-entry offset/size table. Padding belongs to no section."""
    if len(parts) != SECTION_COUNT:
        raise ValueError("A Gold area needs 17 sections")
    data = bytearray(SECTION_COUNT * 8)
    for index, section in enumerate(parts):
        align(data)
        pack_into("<II", data, 8 * index, len(data), len(section))
        data += section
    return bytes(data)


def iter_areas(skip_offline=False):
    for path in sorted(COURSES.glob("*.sarc")):
        if skip_offline and getattr(path.stat(), "st_flags", 0) & 0x40000000:
            continue
        for name, data in load_gold(path).items():
            if "_bgdat" not in name:
                yield path.stem, int(name[13]), blocks(data)


def names(data):
    return [raw.split(b"\0")[0].decode("ascii") for raw in rows(data, 32)]


def encode_names(items):
    if len(items) != 4 or any("\0" in name or len(name.encode("ascii")) >= 32 for name in items):
        raise ValueError("Invalid Gold tileset names")
    return b"".join(pack("32s", name.encode("ascii")) for name in items)
