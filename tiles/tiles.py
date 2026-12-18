"""Convert Wii bgdat object streams into native Gold course layers."""
from collections import Counter
import os
from struct import pack, unpack_from

if __package__:
    from . import tilepacks
else:
    import tilepacks

build_units = tilepacks.build_units

# Retain native item, block and pipe actors in slot zero. The other three
# slots point at the locally generated terrain and decoration packs.
COMMON = {
    'Pa0_jyotyu': 'J_Kihon',
    'Pa0_jyotyu_chika': 'J_Chika',
    'Pa0_jyotyu_setsugen': 'J_Setsugen',
    'Pa0_jyotyu_yougan': 'J_Yougan',
    'Pa0_jyotyu_staffRoll': 'J_Kihon',
    '': 'J_Kihon',
}
OBJECTS = {
    0: 0, 1: 1, 2: 54, 3: 74, 16: 4,
    # Invisible blocks, bricks, then question blocks. Rewards.hpp tags
    # eligible native Flower carriers by actor ID after the growth check.
    17: 5, 18: 6, 19: 7, 20: 8, 21: 9, 22: 10, 23: 6, 24: 6, 25: 6,
    26: 16, 27: 17, 28: 18, 29: 20, 30: 24, 31: 26, 32: 27, 33: 23,
    34: 20, 35: 20, 36: 20, 37: 20, 98: 16,
    38: 30, 39: 32, 40: 37, 41: 38, 42: 39, 43: 40, 44: 35,
    45: 32, 46: 32, 47: 32, 48: 32,
    49: 41, 50: 42, 51: 43, 52: 44, 53: 53, 54: 53, 55: 54, 56: 74,
    57: 55, 58: 13, 63: 14, 64: 15,
    **{i: i + 10 for i in range(65, 73)},
    **{i: i + 11 for i in range(73, 85)},
    85: 83, **{i: i + 16 for i in range(86, 95)}, 96: 67,
}
END = b'\xff\xff'


def name_list(data):
    if len(data) != 128:
        raise ValueError('Expected four 32-byte Wii tileset names')
    return [data[i:i+32].split(b'\0')[0].decode('ascii') for i in range(0, 128, 32)]


def wii_rows(data):
    """Read object handle, coordinates and dimensions in source tile units."""
    if len(data) % 10 != 2 or data[-2:] != END:
        raise ValueError('Invalid Wii layer')
    for k in range(0, len(data) - 2, 10):
        handle, x, y, w, h = unpack_from('>HhhHH', data, k)
        yield handle >> 12, handle & 4095, x, y, w, h


def grid(item, w, h):
    """Expand the four spaced or diagonal coin formations."""
    if item in (59, 60):
        for y in range(0, h, 1 + (item == 60)):
            for x in range(0, w, 1 + (item == 59)):
                yield 13, x, y, 1, 1
    elif item in (61, 62):
        for x in range(min(w, h)):
            yield 13, x, x if item == 61 else h - 1 - x, 1, 1


def convert(stage, area, blocks, layers, ctx):
    """Return four Gold Unit names and complete little-endian bgdat layers."""
    source = name_list(blocks[0])
    names = [COMMON[source[0]]] + [tilepacks.NAMES[n] if n else '' for n in source[1:]]
    out = {}
    totals = Counter()
    for layer, data in layers.items():
        result = bytearray()
        flora = (os.getenv('TWIN_FLORA')=='1' and stage=='01-04' and area==1
                 and layer==1 and source[1]=='Pa1_nohara')
        cap_plants=(os.getenv('TWIN_CAPS')=='1' and stage=='01-05' and area==1
                    and layer==1 and source[1]=='Pa1_nohara')
        for slot, item, x, y, w, h in wii_rows(data):
            totals['source'] += 1
            if x + w <= 0 or y + h <= 0 or x >= 1024 or y >= 512:
                totals['offMap'] += 1
                continue
            if min(x, y) < 0 or x + w > 1024 or y + h > 512 or min(w, h) < 1:
                raise ValueError(f'{stage} area {area} invalid bounds {x},{y},{w},{h}')
            if slot==1 and ((flora and item in (41,42,45,48,50)) or (cap_plants and 41<=item<=51)):
                totals['animatedPlants'] += 1
                continue
            if slot:
                if slot > 3 or not names[slot]:
                    raise ValueError(f'{stage} area {area} missing slot {slot}')
                native = (slot << 12) | item
                totals['terrain'] += 1
            elif item == 97:
                totals['coinBattleOnly'] += 1
                continue
            elif item in (53, 54, 55) and source[1]:
                native = tilepacks.shared_id(source[1], item, source[0])
                totals['sharedArt'] += 1
            elif item in tilepacks.EXTRAS:
                native = tilepacks.extra_id(source[1], item)
                totals['special'] += 1
            elif item in (59, 60, 61, 62):
                for gid, dx, dy, c, r in grid(item, w, h):
                    result += pack('<5H6x', gid, x + dx, y + dy, c, r)
                totals['coinFormations'] += 1
                continue
            else:
                native = OBJECTS[item]
                totals['nativeShared'] += 1
            result += pack('<5H6x', native, x, y, w, h)
        if result:
            out[layer] = bytes(result) + END
        totals['dest'] += len(result) // 16
    ctx.setdefault('stats', {})['tiles'] = {
        'sourceSets': source, 'destSets': names, **totals,
    }
    return names, out
