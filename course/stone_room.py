"""Install the original 1-Tower arena in the native Larry encounter.

Call apply inside arrange_tower after writing the donor layer but before
gold.rebuild(parts). The caller owns camera bounds, actors and entrance.
"""
import os
from struct import pack, unpack_from

import gold
import wii


UNIT = 'Pa1_toride_boss1'
SOURCE = (288, 416, 448, 224)
TARGET = (448, 320, 448, 224)
FIELD = 'WStoneCourt'


def geometry():
    """Translate complete source objects, including the wall overdraw."""
    arc = wii.load_wii(wii.STAGE / '01-22.arc')
    blocks = wii.blocks(arc['course/course2.bin'])
    layers = wii.layers(arc, 2)
    if (gold.names(blocks[0]) != ['Pa0_jyotyu_chika', UNIT, '', '']
            or unpack_from('>4H', blocks[9]) != SOURCE or set(layers) != {1}):
        raise ValueError('Unexpected 1-Tower arena source')
    dx = (TARGET[0] - SOURCE[0]) // 16
    dy = (TARGET[1] - SOURCE[1]) // 16
    placements = []
    for raw in wii.rows(layers[1], 10, b'\xff\xff'):
        handle, x, y, width, height = unpack_from('>HhhHH', raw)
        placements.append((handle, x+dx, y+dy, width, height))
    # Keep the intentional three-block gaps open on both sides. Only the
    # three 16x3 slabs and the intact two-tile side walls have collision.
    floor = {(0x1000, 34, y, 16, 3) for y in (31, 34, 37)}
    walls = {(handle, x, y, 2, 14)
             for handle, x in ((0x1001, 29), (0x1002, 53))
             for y in (6, 20, 34)}
    if len(placements) != 9 or set(placements) != floor | walls:
        raise ValueError('Unexpected 1-Tower platform or walls')
    return placements


def apply(parts, out, key):
    """Use the slot-one Unit made by tilepacks, retaining native slot zero."""
    import tilepacks
    names = gold.names(parts[0])
    if names[0] != 'J_Chika' or any(names[2:]):
        raise ValueError('Unexpected Larry arena tilesets')
    names[1] = tilepacks.NAMES[UNIT]
    terrain = b''.join(pack('<5H6x', *item) for item in geometry())
    parts[0] = gold.encode_names(names)
    out[key + '_bgdatL1.bin'] = terrain + b'\xff\xff'
    # The castle corridor and rear balcony would reference the previous
    # tileset. The single-screen room has no rear objects on Wii.
    out.pop(key + '_bgdatL2.bin', None)
    if os.getenv('TWIN_OPENING_VIEW') == '1':
        if len(parts[4]) != 28 or parts[4][8:24].rstrip(b'\0') != b'Boss_Normal':
            raise ValueError('Unexpected Larry arena scenery')
        parts[4] = parts[4][:8] + pack('16s', FIELD.encode('ascii')) + parts[4][24:]
