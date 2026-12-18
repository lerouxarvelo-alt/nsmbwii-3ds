"""Run beside tilepacks.py with the normal source archives configured."""
from os import environ
from pathlib import Path
from struct import unpack_from
from tempfile import TemporaryDirectory
from unittest.mock import patch

import tilepacks
from terrain_variants import RUNS, SETS, SIDES, tile
from gold import load_gold
from course.secrets.alpha import SOIL_RUNS, FILL, _cell


def test():
    with TemporaryDirectory() as output:
        for n in sorted(SETS):
            code = tilepacks.NAMES[n]
            path = Path(output) / (code+'.sarc')
            def build(enabled):
                with patch.dict(environ, TWIN_TILE_VARIANTS=str(enabled)):
                    raw = tilepacks.make(n)
                path.write_bytes(raw)
                return len(raw), load_gold(path)
            a, before = build(0)
            b, after = build(1)
            # Appending six 1x1 shared-style descriptors can cross the
            # next alignment boundary of the containing SARC.
            assert 0 <= b - a <= 256 and before.keys() == after.keys()
            for key in before:
                extra = {'BG_unt/'+code+'.bin': 30,
                         'BG_unt/'+code+'_hd.bin': 36}.get(key, 0)
                assert len(after[key]) == len(before[key]) + extra
            tex = 'BG_tex/'+code+'.ctpk'
            obj = after['BG_unt/'+code+'.bin']
            hdr = after['BG_unt/'+code+'_hd.bin']
            chk = 'BG_chk/d_bgchk_'+code+'.bin'
            for i, cells in enumerate(RUNS):
                offset, w, h, flags = unpack_from('<HBBH', hdr, 6*i)
                assert w == h == 1 and flags == ((0x10 if i < 3 else 0x20) | len(cells))
                base = unpack_from('<H', obj, offset+1)[0] - 512
                assert base == (cells[0] if i < 3 else SIDES+4*(i-3))
                for j, cell in enumerate(cells):
                    assert tile(after[tex][128:], base+j) == tile(before[tex][128:], cell)
                    assert after[chk][8*(base+j):8*(base+j+1)] == before[chk][8*cell:8*(cell+1)]
            for group, theme in enumerate(tilepacks.SHARED_THEMES):
                source = tilepacks.texture(theme)
                for j, cell in enumerate(tilepacks.SHARED_CELLS):
                    dst = tilepacks.SHARED_START + 3*group + j
                    assert tile(after[tex][128:], dst) == tile(source, cell)
                    assert unpack_from('<II', after[chk], dst*8) == (0, 2 if j == 2 else 1)
            samples = set()
            if environ.get('TWIN_SECRETS') == '1':
                for variant, first in enumerate(SOIL_RUNS[1:], 1):
                    for j in range(4):
                        samples.add(first+j)
                        for dst, src in zip(_cell(first+j), _cell(FILL+variant)):
                            data = after[tex]
                            dst += 128
                            src += 128
                            # Each of the 20 introduced cells must have its own
                            # original color bits and the expected opacity.
                            assert data[dst+8:dst+16] == before[tex][src+8:src+16]
                            a = unpack_from('<Q', before[tex], src)[0]
                            b = unpack_from('<Q', data, dst)[0]
                            for k in range(0, 64, 4):
                                assert (b >> k) & 15 == round(((a >> k) & 15)*(j+1)/5)
            for i in range(441):
                if tilepacks.SHARED_START <= i < tilepacks.SHARED_START + 6:
                    continue
                if not SIDES <= i < SIDES+8:
                    assert after[chk][8*i:8*i+8] == before[chk][8*i:8*i+8]
                    if i not in samples:
                        assert tile(after[tex][128:], i) == tile(before[tex][128:], i)
            print(n, 'checked five objects, original Wii variants and reserved cells')


if __name__ == '__main__':
    test()
