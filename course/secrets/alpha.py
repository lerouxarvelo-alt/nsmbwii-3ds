"""Generate the optional Wii foreground fade samples in an existing Gold atlas."""
from struct import pack, unpack_from


# Only slot 1 of a converted M_WC atlas is eligible. No object points into
# these cells. The renderer reads UVs directly from Gold's lookup table.
PIPES = 379
PIPE_ART = {"Pa1_nohara": "Pa0_jyotyu", "Pa1_chika": "Pa0_jyotyu_chika",
            "Pa1_suichu": "Pa0_jyotyu"}
# Correspond to the native groups in Secrets.hpp, preserving object order.
PIPE_CELLS = (
    96, 97, 101, 102, 112, 113, 117, 118, 128, 129, 133, 134,
    98, 99, 100, 103, 104, 105, 114, 115, 116, 119, 120, 121,
    148, 149, 164, 165,
)
# The underwater zone of 1-4 uses green and red in place of green and
# amber. Reuse the same 28 atlas slots for the two original pipe colours.
REEF_CELLS = (
    96, 97, 106, 107, 112, 113, 122, 123, 128, 129, 138, 139,
    98, 99, 100, 108, 109, 110, 114, 115, 116, 124, 125, 126,
    148, 149, 164, 165,
)
SHADOW = 407
FADE = 436
END = 441
FILL = 18
# Companion runs for the other five original soil textures in varied terrain.
# The padded lava and pipe slots between these intervals are left alone.
SOIL_RUNS = (436, 336, 340, 344, 353, 304)


def _cell(index):
    """Yield 4 by 4 ETC1A4 blocks in native 8 by 8 macrotile order."""
    for row in range(3):
        base = ((index // 21 * 3 + row) * 64 + index % 21 * 3) * 64
        yield from range(base, base + 192, 16)


def _samples(art, cell):
    """Average 3 by 3 samples, including the original edge padding."""
    sums = [0] * 64
    for i, off in enumerate(_cell(cell)):
        x0 = (i // 4 % 3) * 8 + (i % 2) * 4
        y0 = (i // 12) * 8 + (i // 2 % 2) * 4
        alpha = unpack_from("<Q", art, off)[0]
        for k in range(16):
            x = (x0 + k // 4) // 3
            y = (y0 + k % 4) // 3
            sums[y * 8 + x] += (alpha >> (4 * k)) & 15
    return [(v * 4 + 67) // 135 for v in sums]


def _check(art, collision, commands, start, end=END):
    if len(art) != 512 * 512 or len(collision) != 441 * 8:
        raise ValueError("Expected one 512 by 512 ETC1A4 atlas and its Gold collision table")
    for i in range(start, end):
        if (any(collision[8 * i:8 * i + 8]) or
                any(any(art[p:p + 16]) for p in _cell(i))):
            raise ValueError(f"The foreground fade needs free Unit cell {i}")
    pos = 0
    while pos < len(commands):
        op = commands[pos]
        pos += 1
        if op >= 128:
            continue
        if pos + 2 > len(commands):
            raise ValueError("Truncated Gold tile command")
        value = unpack_from("<H", commands, pos)[0] & 0x7ff
        pos += 2
        if 512 + start <= value < 512 + end:
            raise ValueError(f"Terrain object uses reserved cell {value - 512}")


def install(art, collision, commands, source=None, texture=None, *, varied=False):
    """Fill reserved cells, rejecting an occupied range before writing."""
    pipes = PIPE_ART.get(source)
    _check(art, collision, commands, PIPES if pipes else SHADOW)
    if varied:
        # Reject any occupied slot before altering even the pipe cells.
        for first in SOIL_RUNS[1:]:
            _check(art, collision, commands, first, first + 4)
    if pipes:
        cells = REEF_CELLS if source == "Pa1_suichu" else PIPE_CELLS
        if texture is None or PIPES + len(cells) != SHADOW:
            raise ValueError("Missing pipe texture decoder or inconsistent cell table")
        original = texture(pipes)
        if len(original) != len(art):
            raise ValueError(f"Unexpected ETC1A4 dimensions in {pipes}")
        for i, cell in enumerate(cells):
            for dst, src in zip(_cell(PIPES + i), _cell(cell)):
                art[dst:dst + 16] = original[src:src + 16]
    # Nine 8 by 8 shape masks share each unplaced 24 by 24 cell. ETC
    # selector 2 subtracts two from zero, saturating to black. Use the
    # original opacity so slopes never cast a full rectangular shadow.
    for cell in range(256):
        mask = _samples(art, cell)
        index, tile = divmod(cell, 9)
        offsets = list(_cell(SHADOW + index))
        for part in range(4):
            x = part % 2 * 4
            y = part // 2 * 4
            alpha = sum(mask[(y + k % 4) * 8 + x + k // 4] << (4 * k)
                        for k in range(16))
            dst = offsets[tile * 4 + part]
            art[dst:dst + 16] = pack("<QQ", alpha, 0xFFFF0000)
    # Alpha nibbles occupy the low 64 bits of each 4 by 4 block. Preserve
    # exact source color, coverage and resolution on the soil filler.
    for variant, first in enumerate(SOIL_RUNS if varied else SOIL_RUNS[:1]):
        fade(art, FILL + variant, first, include_shadow=not variant)


def fade(art, source, first, *, include_shadow):
    for p in range(1, 6 if include_shadow else 5):
        for dst, src in zip(_cell(first - 1 + p), _cell(source)):
            alpha = unpack_from("<Q", art, src)[0]
            old = [(alpha >> k) & 15 for k in range(0, 64, 4)]
            if p < 5:
                a = [(v * p + 2) // 5 for v in old]
                rgb = art[src + 8:src + 16]
            else:
                a = [(v * 4 + 7) // 15 for v in old]
                rgb = pack("<Q", 0xFFFF0000)
            art[dst:dst + 8] = pack("<Q", sum(v << (4 * k) for k, v in enumerate(a)))
            art[dst + 8:dst + 16] = rgb
