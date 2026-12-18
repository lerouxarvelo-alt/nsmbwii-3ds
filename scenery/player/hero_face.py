"""Repack the native Luigi life icon into the map's existing 32 x 32 slot."""
from struct import unpack_from


def _index(x, y):
    """RGBA4 byte address in the handheld's Morton-ordered 8 x 8 tiles."""
    def morton(i):
        return (i & 1) | ((i & 2) << 1) | ((i & 4) << 2)
    return 2 * ((y // 8 * 4 + x // 8) * 64 + morton(x) + 2 * morton(y))


def luigi_face(source, template):
    """Accept Gold BCLIM bytes for tt_LuijiSide_00 and tt_IconMario_00."""
    for data, height, size in ((source, 40, 4136), (template, 32, 2088)):
        if (len(data) != size or data[-40:-36] != b'CLIM'
                or unpack_from('<HHI', data, size-12) != (32, height, 8)):
            raise ValueError('Expected Gold RGBA4 player icons')
    # The tall portrait has 33 visible rows. Retain cap and chin intact and
    # omit one repeated scanline from the middle of the cap, before the eyes.
    rows = [r for r in range(3, 36) if r != 9]
    out = bytearray(template)
    for y, row in enumerate(rows):
        for x in range(32):
            a, b = _index(x, row), _index(x, y)
            out[b:b+2] = source[a:a+2]
    return bytes(out)
