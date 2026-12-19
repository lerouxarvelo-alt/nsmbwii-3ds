"""Streaming-friendly, source-dependent beat patches for GodMode9.

GM9 2.2.3 resolves the source and destination at the same relative path.
Only BPM directory and modify actions are emitted. No create-file actions.
"""
import struct
import re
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


# The reader streams blocks. This bound applies to our complete World 1 patch.
MAX_PATCH = 176 << 20


def matches(src, dst, native):
    """Yield (output start, input start, source bytes, repeat bytes).

    Matching the first all-zero anchor caused tens of thousands of 32-byte
    seeks on a single music file. Index the longest padding run instead.
    Treat adjacent repeats as a single span, even for very short sources.
    """
    grain = 16 if native else 32
    index = {}
    for i in range(0, len(src) - grain + 1, grain):
        index.setdefault(src[i:i+grain], i)
    best = max(re.finditer(b"\0{32,}", src), key=lambda m: m.end()-m.start(), default=None)
    pad = bytes(grain)
    if best:
        index[pad] = best.start()
    at = boundary = 0
    while at < len(dst):
        if at < 256 or native:
            step, match = 1, 8
        else:
            step, match = (8 if at < 8192 else 16), grain
        if at + match > len(dst):
            break
        key = dst[at:at+grain]
        if key == pad and best:
            pos = best.start()
        elif at + match <= len(src) and dst[at:at+match] == src[at:at+match]:
            pos = at
        elif at < 256 and not native:
            pos = src.find(dst[at:at+match], 0, 65536)
        else:
            pos = index.get(key, -1)
        if pos < 0:
            at += step
            continue
        # A native anchor can match fewer than 'grain' bytes near a header.
        while at > boundary and pos > 0 and src[pos-1] == dst[at-1]:
            at -= 1
            pos -= 1
        size = span(src, pos, dst, at)
        repeat = 0
        if size >= 32 and at + size + 32 <= len(dst) and dst[at:at+32] == dst[at+size:at+size+32]:
            repeat = span(dst, at, dst, at + size)
            if repeat < 512:
                repeat = 0
        yield at, pos, size, repeat
        at += size + repeat
        boundary = at


def bps(src, dst, native):
    """Keep substantial source runs and coalesce small actions into literals.

    Every file must reuse data from its matching, verified Gold input.
    A file with only short matches keeps its strongest one. The BPS reader
    can stream the intervening bytes with one command instead of many seeks.
    """
    check(src and dst and src != dst, "Unexpected empty or unmodified file")
    stream = bytearray(b"BPS1") + number(len(src)) + number(len(dst)) + number(0)
    keep = []
    strongest = None
    minimum = 512 if native else 2048
    for record in matches(src, dst, native):
        at, pos, size, repeat = record
        if size + repeat >= minimum:
            keep.append(record)
        if strongest is None or size > strongest[2]:
            strongest = record
    check(strongest is not None, "Target has no reusable data in its Gold counterpart")
    if not keep or strongest[2] > max(m[2] for m in keep):
        keep.append(strongest)
        keep.sort()
    run = rel = ref = copied = 0
    for at, pos, size, repeat in keep:
        if run < at:
            stream += action(1, at - run)
            stream += dst[run:at]
        if at == pos:
            stream += action(0, size)
        else:
            stream += action(2, size) + signed(pos - rel)
            rel = pos + size
        if repeat:
            # Always behind the write cursor. GM9 repeats the seed in RAM.
            stream += action(3, repeat) + signed(at - ref)
            ref = at + repeat
        copied += size
        run = at + size + repeat
    if run < len(dst):
        stream += action(1, len(dst) - run)
        stream += dst[run:]
    check(copied > 0, "No Gold data copied")
    stream += struct.pack("<II", crc32(src), crc32(dst))
    result = finish(stream)
    check(src not in result and dst not in result, "Whole file in BPS")
    return result, copied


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


class Patch:
    """Accumulate one BPM. Never silently split a release into more parts."""
    def __init__(self, limit=MAX_PATCH):
        self.limit = limit
        self.buf = bytearray(b"BPM1") + number(0)
        self.dirs = set()

    def add(self, path, patch):
        dirs = self.dirs.copy()
        chunk = entry(path, patch, dirs)
        check(len(self.buf) + len(chunk) + 4 <= self.limit, "Single BPM size limit exceeded")
        self.dirs = dirs
        self.buf += chunk

    def write(self, path):
        check(len(self.buf) > 5, "Empty World 1 patch")
        with path.open("xb") as out:
            out.write(self.buf)
            out.write(struct.pack("<I", crc32(self.buf)))
