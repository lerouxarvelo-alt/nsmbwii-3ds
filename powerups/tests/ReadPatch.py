"""Independent, bounded reader for this project's no-new-files BPM format.

Read only into memory. Never extract archive paths onto the filesystem.
"""
import struct
from zlib import crc32


def check(ok, message):
    if not ok:
        raise ValueError(message)


class Reader:
    def __init__(self, data, magic, tail):
        check(data[:4] == magic and len(data) >= 5 + tail, "Header")
        check(crc32(data[:-4]) == struct.unpack_from("<I", data, len(data) - 4)[0], "Patch CRC")
        self.data = data[4:-tail]
        self.pos = 0

    def read(self, n):
        check(0 <= n <= len(self.data) - self.pos, "Truncated field")
        self.pos += n
        return self.data[self.pos-n:self.pos]

    def number(self):
        result = 0
        for shift in (0, 7, 14, 21, 28):
            val = self.read(1)[0]
            result += (val & 127) << shift
            if val & 128:
                check(result < 2**32, "Integer overflow")
                return result
            result += 128 << shift
        raise ValueError("Unterminated integer")

    def offset(self):
        value = self.number()
        return (-1 if value & 1 else 1) * (value >> 1)

    def command(self):
        value = self.number()
        return value & 3, (value >> 2) + 1

    def more(self):
        return self.pos < len(self.data)


def decode(data, original):
    patch = Reader(data, b"BPS1", 12)
    before, after = struct.unpack_from("<II", data, len(data)-12)
    check(patch.number() == len(original) and crc32(original) == before, "Wrong source")
    size = patch.number()
    check(0 < size <= 16 * 1024 * 1024 and patch.number() == 0, "Unexpected output or metadata")
    result = bytearray()
    source = target = 0
    while patch.more():
        kind, n = patch.command()
        check(len(result) + n <= size, "Output overrun")
        if kind == 0:
            check(len(result) + n <= len(original), "Source read overrun")
            result.extend(original[len(result):len(result)+n])
        elif kind == 1:
            result.extend(patch.read(n))
        elif kind == 2:
            source += patch.offset()
            check(0 <= source <= len(original) - n, "Source copy out of range")
            result.extend(original[source:source + n])
            source += n
        else:
            target += patch.offset()
            check(0 <= target < len(result), "Forward target copy")
            block = result[target:target + n]
            quotient, remainder = divmod(n, len(block))
            result.extend(block * quotient + block[:remainder])
            target += n
    check(size == len(result) and crc32(result) == after, "Wrong output")
    return bytes(result)


def apply(data, sources):
    reader = Reader(data, b"BPM1", 4)
    check(reader.number() == 0, "Unexpected metadata")
    check(len(sources) <= 11, "Unexpected input count")
    directories = {""}
    outputs = {}
    while reader.more():
        command, n = reader.command()
        check(n <= 128, "Oversize component path")
        name = reader.read(n).decode("ascii")
        check(name.rpartition("/")[0] in directories, "Missing parent")
        check(not any(p in ("", ".", "..") for p in name.split("/")), "Bad relative path")
        check(":" not in name and "\\" not in name, "Bad separator")
        check(name not in directories and name not in outputs, "Duplicate component")
        if command == 0:
            check(any(key.startswith(name + "/") for key in sources), "Unexpected folder")
            directories.add(name)
        else:
            check(command == 2 and name in sources and reader.number() == 0,
                  "Only modification of known inputs is allowed")
            outputs[name] = decode(reader.read(reader.number()), sources[name])
    check(outputs.keys() == sources.keys(), "Missing output files")
    return outputs
