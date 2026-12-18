"""Streaming-friendly, source-dependent beat patches for GodMode9.

GM9 2.2.3 resolves the source and destination at the same relative path.
Only BPM directory and modify actions are emitted. No create-file actions.
"""
import struct
from zlib import crc32
from gold import check


def number(n):
    check(0 <= n < 2**32, "BPS integer out of range")
    v = bytearray()
    while n >= 128:
        v.append(n & 127)
        n = (n >> 7) - 1
    v.append(n | 128)
    return v


def action(kind, length):
    check(length > 0, "Empty operation")
    return number(4 * (length - 1) + kind)


def signed(delta):
    return number(2 * abs(delta) + (delta < 0))


def finish(stream):
    stream += struct.pack("<I", crc32(stream))
    return bytes(stream)


def span(src, a, dst, b):
    maximum = min(len(src) - a, len(dst) - b)
    n = 0
    for size in (65536, 4096, 256, 16, 1):
        while n + size <= maximum and src[a+n:a+n+size] == dst[b+n:b+n+size]:
            n += size
    return n


def bps(src, dst, native):
    """Look up aligned anchors, extending either side of a matching block.

    Use denser anchors on a native file, where unchanged code and archive
    members often move by a few bytes. On adapted resources, favor long
    matches over random seeks on the console's SD card.
    """
    check(src and dst and src != dst, "Unexpected empty or unmodified file")
    stream = bytearray(b"BPS1") + number(len(src)) + number(len(dst)) + number(0)
    index = {}
    grain = 16 if native else 32
    for i in range(0, len(src) - grain + 1, grain):
        index.setdefault(src[i:i+grain], i)
    at = run = rel = ref = 0
    copy = 0

    def flush(end):
        if run < end:
            stream.extend(action(1, end - run))
            stream.extend(dst[run:end])

    # Sources with different resource headers can still share texture tables,
    # channel headers and padding. Include short header matches at the start.
    while at < len(dst):
        if at < 256 or native:
            step = 1
            match = 8
        else:
            step = 8 if at < 8192 else 16
            match = grain
        if at + match > len(dst):
            break
        if at + match <= len(src) and dst[at:at+match] == src[at:at+match]:
            pos = at
        elif at < 256 and not native:
            pos = src.find(dst[at:at+match], 0, 65536)
        else:
            pos = index.get(dst[at:at+grain], -1)
        if pos < 0:
            if at > 0 and dst[at] == dst[at-1] and dst[at-1:at+127] == dst[at:at+1] * 128:
                size = span(dst, at-1, dst, at)
                flush(at)
                stream.extend(action(3, size) + signed(at - 1 - ref))
                ref = at - 1 + size
                at += size
                run = at
            else:
                at += step
            continue
        while at > run and pos > 0 and src[pos-1] == dst[at-1]:
            at -= 1
            pos -= 1
        size = span(src, pos, dst, at)
        flush(at)
        if at == pos:
            stream += action(0, size)
        else:
            stream += action(2, size) + signed(pos - rel)
            rel = pos + size
        copy += size
        at += size
        run = at
    flush(len(dst))
    check(copy > 0, "Target has no reusable data in its Gold counterpart")
    stream += struct.pack("<II", crc32(src), crc32(dst))
    result = finish(stream)
    check(src not in result and dst not in result, "Whole file in BPS")
    return result, copy


def entry(path, patch, dirs):
    commands = bytearray()
    parts = path.split("/")
    for n in range(1, len(parts)):
        folder = "/".join(parts[:n])
        if folder not in dirs:
            commands += action(0, len(folder)) + folder.encode("ascii")
            dirs.add(folder)
    commands += action(2, len(path)) + path.encode("ascii")
    commands += number(0) + number(len(patch)) + patch
    return commands


class Parts:
    def __init__(self, directory, prefix, limit=32 << 20):
        self.directory, self.prefix, self.limit = directory, prefix, limit
        self.files = []
        self.reset()

    def reset(self):
        self.buf = bytearray(b"BPM1") + number(0)
        self.dirs = set()

    def add(self, path, patch):
        chunk = entry(path, patch, self.dirs)
        if len(self.buf) + len(chunk) + 4 > self.limit:
            self.flush()
            chunk = entry(path, patch, self.dirs)
        check(len(self.buf) + len(chunk) + 4 <= self.limit, "Output exceeds single-part size")
        self.buf += chunk

    def flush(self):
        if len(self.buf) > 5:
            name = self.directory / (self.prefix + "-%02d.bpm" % (len(self.files) + 1))
            name.write_bytes(finish(self.buf))
            self.files.append(name)
            self.reset()
