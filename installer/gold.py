"""Read the unmodified, decrypted USA digital Gold CXI. Never writes game data."""
from hashlib import sha256
from struct import unpack_from

TITLE = "0004000000137E00"
CODE = "91747853caebc232daa6187e273b51b896de5961e73d935089f3343f826256f9"
EXHEADER = "c0112fe5dc8f9ae1b416862d5646065e0af289f5b6948a3013ca078661772358"


def check(valid, why):
    if not valid:
        raise ValueError(why)


def digest(data):
    return sha256(data).hexdigest()


def decompress(data):
    packed, extra = unpack_from("<II", data, len(data) - 8)
    cursor = len(data) - (packed >> 24)
    start = len(data) - (packed & 0xffffff)
    stop = len(data) + extra
    check(0 <= start < cursor < len(data) <= stop <= 32 << 20, "Invalid code range")
    out = bytearray(data) + bytearray(extra)
    while cursor > start:
        cursor -= 1
        flags = data[cursor]
        for bit in (128, 64, 32, 16, 8, 4, 2, 1):
            if cursor <= start:
                break
            if flags & bit:
                cursor -= 2
                pair = data[cursor] + (data[cursor + 1] << 8)
                offset, count = (pair & 4095) + 3, (pair >> 12) + 3
                check(cursor >= start and stop - count >= start and stop + offset <= len(out),
                      "Invalid back-reference")
                for _ in range(count):
                    stop -= 1
                    out[stop] = out[stop + offset]
            else:
                cursor -= 1
                stop -= 1
                check(stop >= start, "Invalid literal")
                out[stop] = data[cursor]
    check(cursor == stop == start and digest(out) == CODE, "Wrong USA Gold code.bin")
    return bytes(out)


class Gold:
    def __init__(self, filename):
        self.path = filename
        header = self.read(0, 512)
        check(header[256:260] == b"NCCH" and header[0x18f] & 4 and
              header[0x118:0x120][::-1].hex().upper() == TITLE, "Need decrypted USA Gold CXI")
        self.exheader = self.read(0x200, 2048)
        check(digest(self.exheader) == EXHEADER, "Wrong Gold exheader")
        exe = unpack_from("<I", header, 0x1a0)[0] << 9
        entry, pos, size = unpack_from("<8sII", self.read(exe, 16))
        check(entry.rstrip(b"\0") == b".code", "Missing .code in ExeFS")
        self.code = decompress(self.read(exe + 512 + pos, size))
        rom = unpack_from("<I", header, 0x1b0)[0] << 9
        check(self.read(rom, 4) == b"IVFC", "Missing RomFS")
        bits = unpack_from("<I", self.read(rom + 0x4c, 4))[0]
        check(8 <= bits <= 20, "Unrecognized IVFC block size")
        fs = rom + (1 << bits)
        meta = unpack_from("<10I", self.read(fs, 40))
        check(meta[0] == 40, "Invalid RomFS header")
        dirs = self.read(fs + meta[3], meta[4])
        files = self.read(fs + meta[7], meta[8])
        self.index = {}
        seen_dirs, seen_files = set(), set()

        def scan(p, prefix):
            check(p not in seen_dirs and len(prefix) < 250, "Invalid RomFS directory")
            seen_dirs.add(p)
            _, sibling, child, q, _, width = unpack_from("<6I", dirs, p)
            name = dirs[p + 24:p + 24 + width].decode("utf-16le")
            if name:
                prefix += name + "/"
            while q != 0xffffffff:
                check(q not in seen_files, "Invalid file chain")
                seen_files.add(q)
                _, nxt, off, count, _, width = unpack_from("<IIQQII", files, q)
                local = files[q + 32:q + 32 + width].decode("utf-16le")
                check(prefix + local not in self.index, "Duplicate RomFS name")
                self.index[prefix + local] = (fs + meta[9] + off, count)
                q = nxt
            while child != 0xffffffff:
                child = scan(child, prefix)
            return sibling
        scan(0, "romfs/")

    def read(self, pos, size):
        check(pos >= 0 and 0 < size <= 64 << 20, "Invalid CXI range")
        with self.path.open("rb") as stream:
            stream.seek(pos)
            data = stream.read(size)
        check(len(data) == size, "Truncated CXI")
        return data

    def get(self, name):
        if name == "code.bin":
            return self.code
        if name == "exheader.bin":
            return self.exheader
        return self.read(*self.index[name])
