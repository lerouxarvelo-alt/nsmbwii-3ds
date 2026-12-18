"""Read uncompressed Wii U8 stage archives and their 14 big-endian sections."""
import os
from pathlib import Path
import re
from struct import unpack_from

HERE = Path(__file__).resolve().parent
STAGE = Path(os.getenv("NSMBW_STAGE", HERE.parent / "private" / "Stage")).expanduser().resolve()
U8_MAGIC = 0x55AA382D
SECTION_COUNT = 14


def load_wii(path):
    """Return raw members keyed by POSIX-relative name without extracting files."""
    data = Path(path).read_bytes() if isinstance(path, (str, Path)) else bytes(path)
    if len(data) < 28:
        raise ValueError("Truncated U8 header")
    magic, start, header_size, payload = unpack_from(">IIII", data)
    if magic != U8_MAGIC or not 16 <= start <= payload <= len(data):
        raise ValueError("Expected an uncompressed Wii U8 archive")
    if header_size < 12 or start + header_size > payload:
        raise ValueError("Invalid U8 header size")

    root, _, count = unpack_from(">III", data, start)
    strings = start + count * 12
    if root >> 24 != 1 or count < 1 or strings > start + header_size:
        raise ValueError("Bad Wii U8 node count")

    files = {}
    directories = [(count, "")]
    for index in range(1, count):
        while directories and index >= directories[-1][0]:
            directories.pop()
        if not directories:
            raise ValueError("Bad U8 directory bounds")

        tag, offset, size = unpack_from(">III", data, start + 12 * index)
        pos = strings + (tag & 0xFFFFFF)
        end = data.find(b"\0", pos, start + header_size)
        if end < 0:
            raise ValueError("Unterminated U8 member name")
        name = data[pos:end].decode("ascii")
        if not name or "/" in name or "\\" in name or name in (".", ".."):
            raise ValueError("Invalid U8 member name")
        key = directories[-1][1] + name
        kind = tag >> 24
        if kind == 1:
            if not index < size <= directories[-1][0]:
                raise ValueError("Bad U8 directory range")
            directories.append((size, key + "/"))
        elif kind == 0:
            if key in files or offset + size > len(data) or (size and offset < payload):
                raise ValueError(f"Invalid U8 payload for {key}")
            files[key] = data[offset:offset + size]
        else:
            raise ValueError("Invalid U8 node type")
    return files


def blocks(data):
    """Return a list of raw sections indexed from 0 to 13."""
    table_size = SECTION_COUNT * 8
    if len(data) < table_size:
        raise ValueError("Truncated Wii section table")
    sections = []
    for index in range(SECTION_COUNT):
        offset, size = unpack_from(">II", data, index * 8)
        if (size and offset < table_size) or offset + size > len(data):
            raise ValueError(f"Bad Wii course section {index}")
        sections.append(bytes(data[offset:offset + size]))
    return sections


def areas(files):
    """List room numbers in a Wii archive or a Gold SARC."""
    pattern = re.compile(r"course/course([1-4])\.bin")
    return sorted(int(match[1]) for name in files if (match := pattern.fullmatch(name)))


def layers(files, area):
    result = {}
    for layer in range(3):
        key = f"course/course{area}_bgdatL{layer}.bin"
        if key in files:
            result[layer] = files[key]
    return result


def rows(data, size, tail=b""):
    """Split a fixed-stride table and validate any required sentinel."""
    if size <= 0:
        raise ValueError("A row size must be positive")
    if tail:
        if not data.endswith(tail):
            raise ValueError("Missing record terminator")
        data = data[:-len(tail)]
    if len(data) % size:
        raise ValueError(f"Expected {size}-byte records, got {len(data)} bytes")
    return [data[i:i + size] for i in range(0, len(data), size)]


def levels():
    return sorted(p for p in STAGE.glob("*.arc") if re.fullmatch(r"\d\d-\d\d", p.stem))


def iter_areas(world=None):
    for path in levels():
        if world is not None and not path.stem.startswith(f"{world:02d}-"):
            continue
        files = load_wii(path)
        for area in areas(files):
            yield path.stem, area, blocks(files[f"course/course{area}.bin"]), layers(files, area)


if __name__ == "__main__":
    print(len(levels()), "Wii archives,", sum(1 for _ in iter_areas()), "areas")
