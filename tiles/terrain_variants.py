"""Bind matching Wii surface runs to the native Gold tile selector.

Gold stores the direction in the high nibble and choice count in the low
nibble of each 1 x 1 object's final descriptor word. Selection runs always
advance by one atlas cell. Consecutive Wii side faces instead advance by 16.
"""
from struct import pack_into, unpack_from

# These Wii archives use all five 1 x 1 repeat objects with the same
# coordinate layout. Towers, house interiors, ghost stages, and moving
# sand have distinct multi-cell patterns and retain their authored runs.
SETS = {
    'Pa1_chika', 'Pa1_daishizen', 'Pa1_gake', 'Pa1_gake_yougan',
    'Pa1_kaigan', 'Pa1_koopa_out', 'Pa1_korichika', 'Pa1_kurayami_chika',
    'Pa1_nohara', 'Pa1_nohara2', 'Pa1_sabaku_chika', 'Pa1_setsugen',
    'Pa1_shiro', 'Pa1_shiro_boss1', 'Pa1_shiro_koopa', 'Pa1_shiro_yogan',
    'Pa1_suichu',
}
RUNS = (
    (2, 3, 4, 5, 6, 7),
    (18, 19, 20, 21, 22, 23),
    (34, 35, 36, 37, 38, 39),
    (16, 32, 48, 64),
    (17, 33, 49, 65),
)
SIDES = 328


def spans(index):
    for row in range(3):
        start = ((index // 21 * 3 + row)*64 + index % 21 * 3)*64
        yield slice(start, start + 192)


def tile(atlas, index):
    return b''.join(atlas[span] for span in spans(index))


def reserve(name, art, chk, obj, start, stop):
    """Check image, collision and descriptor ownership before writing."""
    if not 0 <= start < stop <= 441:
        raise ValueError('Invalid terrain reservation')
    if len(art) != 512*512 or len(chk) != 441*8:
        raise ValueError('Expected a full Gold main atlas and collision table')
    for i in range(start, stop):
        if any(tile(art, i)) or any(chk[i*8:i*8+8]):
            raise ValueError(f'{name} already occupies variant cell {i}')
    pos = 0
    while pos < len(obj):
        op = obj[pos]
        pos += 1
        if op < 128:
            cell, = unpack_from('<H', obj, pos)
            if 512 + start <= (cell & 2047) < 512 + stop:
                raise ValueError(f'{name} already references variant cell {cell-512}')
            pos += 2


def install(name, obj, hd, art, chk):
    if name not in SETS:
        return
    reserve(name, art, chk, obj, SIDES, SIDES + 8)
    for i, cells in enumerate(RUNS):
        off, w, h, flags = unpack_from('<HBBH', hd, 6*i)
        code, first = unpack_from('<BH', obj, off)
        if ((w, h, flags) != (1, 1, 0) or first != 512 + cells[0] or
                code >= 128 or obj[off+3:off+5] != b'\xfe\xff'):
            raise ValueError(f'Unexpected {name} surface object {i}')
        behavior = chk[cells[0]*8:cells[0]*8+8]
        for cell in cells:
            if not any(tile(art, cell)) or chk[cell*8:cell*8+8] != behavior:
                raise ValueError(f'Incompatible {name} surface cell {cell}')
        if i >= 3:
            base = SIDES + 4*(i-3)
            for j, cell in enumerate(cells):
                for dst, src in zip(spans(base+j), spans(cell)):
                    art[dst] = art[src]
                chk[(base+j)*8:(base+j+1)*8] = behavior
            pack_into('<H', obj, off+1, 512+base)
        flags = (0x20 if i >= 3 else 0x10) | len(cells)
        pack_into('<H', hd, 6*i+4, flags)
