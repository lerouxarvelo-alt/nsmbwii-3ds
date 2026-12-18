"""Test the 1-Tower arena against private Wii and Gold inputs."""
import os
import sys
from pathlib import Path
from struct import unpack_from
from unittest.mock import patch

import gold
import stone_room


def verify():
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tiles"))
    import tilepacks
    from terrain_variants import tile
    unit = tilepacks.NAMES[stone_room.UNIT]
    files = gold.load_gold(tilepacks.make(stone_room.UNIT))
    hd = files['BG_unt/' + unit + '_hd.bin']
    obj = files['BG_unt/' + unit + '.bin']
    art = files['BG_tex/' + unit + '.ctpk'][128:]
    chk = files['BG_chk/d_bgchk_' + unit + '.bin']
    for i, (width, height) in enumerate(((16, 3), (2, 13), (2, 13))):
        off, w, h, flags = unpack_from('<HBBH', hd, 6*i)
        assert (w, h, flags) == (width, height, 0)
        for y in range(height):
            for x in range(width):
                opcode, cell = unpack_from('<BH', obj, off)
                off += 3
                assert opcode == (2 if i and y else 0)
                cell -= 512
                assert unpack_from('<II', chk, cell*8) == (0, 1)
                # Reject a hidden outer tile with full collision.
                cell_data = tile(art, cell)
                assert any(any(cell_data[j:j+8]) for j in range(0, len(cell_data), 16))
            assert obj[off] == 254
            off += 1
        assert obj[off] == 255
    source = gold.load_gold(gold.COURSES / '7-16.sarc')
    key = 'course/course3'
    original = gold.blocks(source[key+'.bin'])
    for enabled in (False, True):
        with patch.dict(os.environ, TWIN_OPENING_VIEW=str(int(enabled))):
            out = dict(source)
            parts = original.copy()
            stone_room.apply(parts, out, key)
            assert gold.names(parts[0]) == ['J_Chika', unit, '', '']
            assert key+'_bgdatL2.bin' not in out
            expected = 'WStoneCourt' if enabled else 'Boss_Normal'
            assert parts[4][8:24].rstrip(b'\0').decode() == expected
            assert parts[4][:8] + parts[4][24:] == original[4][:8] + original[4][24:]
            assert all(parts[i] == original[i] for i in range(len(parts)) if i not in (0,4))
            data = out[key+'_bgdatL1.bin']
            assert len(data) == 9*16+2 and data[-2:] == b'\xff\xff'
            rows = [unpack_from('<5H', data, pos) for pos in range(0, len(data)-2, 16)]
            assert rows == stone_room.geometry()
            for tile_y in (31, 32, 33):
                occupied = {k for _,x,y,w,h in rows if y <= tile_y < y+h for k in range(x, x+w)}
                assert occupied == {29, 30, 53, 54} | set(range(34, 50))
                assert all(x//16 in occupied for x in range(544, 800))
        print('Verified the tower stage and both wall columns, including both pits.', expected)


if __name__ == '__main__':
    verify()
