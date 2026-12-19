"""Independent bounded reader for this kit's subset of BPM and BPS."""
from struct import unpack_from
from zlib import crc32
from gold import check, digest
from beat import MAX_PATCH


class Reader:
    def __init__(self, raw, magic):
        check(9 <= len(raw) <= (MAX_PATCH if magic == b"BPM1" else 64 << 20), "Invalid patch size")
        check(raw[:4] == magic, "Wrong patch type")
        check(crc32(raw[:-4]) == unpack_from("<I", raw, len(raw) - 4)[0], "Damaged patch")
        self.buf, self.i, self.stop = raw, 4, len(raw) - 4

    def read(self, n):
        end = self.i + n
        check(n > 0 and end <= self.stop, "Truncated patch")
        data = self.buf[self.i:end]
        self.i = end
        return data

    def uint(self):
        n, weight = 0, 1
        for _ in range(5):
            byte = self.read(1)[0]
            n += weight * (byte & 127)
            if byte & 128:
                check(n <= 0xffffffff, "Integer overflow")
                return n
            weight *= 128
            n += weight
        raise ValueError("Malformed BPS number")

    def offset(self):
        n = self.uint()
        return -(n // 2) if n & 1 else n // 2

    def next(self):
        cmd = self.uint()
        return cmd & 3, (cmd >> 2) + 1


def apply_file(raw, src, expected):
    r = Reader(raw, b"BPS1")
    r.stop -= 8
    size = r.uint()
    check(size == len(src) and digest(src) == expected["source"], "Wrong source")
    out_size = r.uint()
    check(out_size == expected["output"] and out_size < 64 << 20 and r.uint() == 0, "Unexpected output")
    output = bytearray()
    used, source, target = 0, 0, 0
    while r.i < r.stop:
        kind, n = r.next()
        check(len(output) + n <= out_size, "Run exceeds output")
        if kind == 0 or kind == 2:
            pos = len(output)
            if kind == 2:
                pos = source + r.offset()
                source = pos + n
            check(0 <= pos and pos + n <= size, "Invalid source copy")
            output.extend(src[pos:pos + n])
            used += n
        elif kind == 1:
            output.extend(r.read(n))
        else:
            target += r.offset()
            check(0 <= target < len(output), "Invalid target copy")
            chunk = output[target:target+n]
            output.extend((chunk * ((n + len(chunk) - 1) // len(chunk)))[:n])
            target += n
    check(len(output) == out_size and used > 0 and used == expected["source_copied"], "Unexpected BPS action")
    check(unpack_from("<II", raw, r.stop) == (crc32(src), crc32(output)), "BPS file CRC")
    check(digest(output) == expected["target"] and src not in raw and output not in raw,
          "Invalid file content")
    return output


def verify(parts, rows, gold, overlay):
    seen = set()
    in_parts = {}
    for path in parts:
        parser = Reader(path.read_bytes(), b"BPM1")
        check(parser.uint() == 0, "Unexpected metadata")
        folders = set()
        entries = []
        while parser.i < parser.stop:
            kind, n = parser.next()
            key = parser.read(n).decode("ascii")
            components = key.split("/")
            check(all("/".join(components[:j]) in folders for j in range(1, len(components))),
                  "Missing parent")
            if kind == 0:
                check(key not in folders and any(k.startswith(key + "/") for k in rows),
                      "Unexpected directory")
                folders.add(key)
                continue
            check(kind == 2 and key in rows and key not in seen, "Unexpected or duplicate file")
            seen.add(key)
            entries.append(key)
            check(parser.uint() == 0, "Unexpected origin")
            encoded = parser.read(parser.uint())
            item = rows[key]
            actual = apply_file(encoded, gold.get(item["original"]), item)
            check(actual == (overlay / key).read_bytes(), "Mismatch " + key)
        check(entries, "Empty BPM part")
        in_parts[path.name] = entries
    check(seen == set(rows), "Incomplete patch")
    return in_parts
