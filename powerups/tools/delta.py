"""Generate a beat multi-file patch. Only make directories and modify existing files.

A match can refer to a different position in the source. This matters when an
archive gains a new table and millions of unchanged bytes move by a few KiB.
Keep runs large enough for a streaming patcher on an SD card.
"""
import struct
from zlib import crc32


def number(n):
    """Encode an unsigned BPS variable-length integer."""
    if n < 0 or n >= 1 << 32:
        raise ValueError("Integer outside the 32-bit patch format")
    encoded = bytearray()
    while n >= 128:
        encoded.append(n & 127)
        n = (n >> 7) - 1
    encoded.append(n | 128)
    return encoded


def relative(offset):
    return number(abs(offset) * 2 + (offset < 0))


def action(kind, length):
    if length <= 0 or kind not in range(4):
        raise ValueError("Invalid command")
    return number(((length - 1) << 2) | kind)


def finish(buffer):
    buffer.extend(struct.pack("<I", crc32(buffer)))
    return bytes(buffer)


def span(a, i, b, j):
    maximum = min(len(a) - i, len(b) - j)
    n = 0
    for step in (65536, 2048, 64, 8, 1):
        while n + step <= maximum and a[i+n:i+n+step] == b[j+n:j+n+step]:
            n += step
    return n


def bps(original, target):
    """Greedy source matches, reference repeated padding and inline only new data."""
    if not original or not target:
        raise ValueError("Every mod component requires a nonempty input and output")
    stream = bytearray(b"BPS1") + number(len(original)) + number(len(target)) + number(0)
    anchors = {}
    for off in range(0, len(original) - 15, 16):
        anchors.setdefault(original[off:off+16], off)
    source_relative = target_relative = bias = 0
    literal = pos = 0

    def flush(stop):
        if literal < stop:
            stream.extend(action(1, stop - literal))
            stream.extend(target[literal:stop])

    while pos < len(target):
        src = -1
        sample = target[pos:pos+8]
        if sample == original[pos:pos+8]:
            src = pos
        elif bias and pos + bias >= 0 and sample == original[pos+bias:pos+bias+8]:
            src = pos + bias
        elif pos and target[pos-1:pos+63] == bytes([target[pos]]) * 64:
            length = span(target, pos - 1, target, pos)
            flush(pos)
            stream.extend(action(3, length))
            stream.extend(relative(pos - 1 - target_relative))
            target_relative = pos - 1 + length
            pos += length
            literal = pos
            continue
        else:
            src = anchors.get(target[pos:pos+16], -1)
        if src < 0:
            pos += 1
            continue

        # Include any matching bytes back to the end of the previous command.
        while pos > literal and src and target[pos-1] == original[src-1]:
            pos -= 1
            src -= 1
        length = span(original, src, target, pos)
        flush(pos)
        if pos == src:
            stream.extend(action(0, length))
        else:
            stream.extend(action(2, length))
            stream.extend(relative(src - source_relative))
            source_relative = src + length
        bias = src - pos
        pos += length
        literal = pos

    flush(pos)
    stream.extend(struct.pack("<II", crc32(original), crc32(target)))
    return finish(stream)


def bpm(files):
    """Use identical relative paths in the installer's input and output directories."""
    patch = bytearray(b"BPM1") + number(0)
    paths = set()
    for name, original, target in files:
        parts = name.split("/")
        if (name in paths or not name.isascii() or len(name) > 128 or
                any(c in name for c in "\\:\x00") or
                any(p in ("", ".", "..") for p in parts)):
            raise ValueError("Invalid or duplicate component name")
        for depth in range(1, len(parts)):
            parent = "/".join(parts[:depth])
            if parent not in paths:
                patch.extend(action(0, len(parent)))
                patch.extend(parent.encode("ascii"))
                paths.add(parent)
        paths.add(name)
        nested = bps(original, target)
        patch.extend(action(2, len(name)))
        patch.extend(name.encode("ascii"))
        patch.extend(number(0))  # Input has the same relative name.
        patch.extend(number(len(nested)))
        patch.extend(nested)
    if not paths:
        raise ValueError("Missing mod components")
    return finish(patch)
