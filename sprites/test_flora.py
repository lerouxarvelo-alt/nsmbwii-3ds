"""Small source-only checks for the optional Wii 1-4 flower renderer."""
import os
from pathlib import Path
from struct import unpack_from
from tempfile import TemporaryDirectory
from unittest.mock import patch
if __package__:
    from . import flora_assets as source
else:
    import flora_assets as source
wii, tiles = source.wii, source.tiles


def check():
    with TemporaryDirectory() as folder:
        source.generate(Path(folder))
        b=(Path(folder)/'Meadow.bin').read_bytes()
        assert len(b)==16400 and unpack_from('<4I',b)==(0x31544853,256,32,32)
        used=set()
        for row in range(4):
            for j in range(8):
                start=16+(row*8+j)*512
                if any(b[start:start+512]):
                    used.add(j)
        assert used==set(range(7))
    for n in ('01-01','01-02','01-03','01-04','04-01'):
        arc=wii.load_wii(wii.STAGE/(n+'.arc'))
        for i in wii.areas(arc):
            b=wii.blocks(arc[f'course/course{i}.bin'])
            src=wii.layers(arc,i)
            def convert(flag):
                with patch.dict(os.environ,TWIN_FLORA=flag):
                    return tiles.convert(n,i,b,src,{})
            base=convert('0')
            now=convert('1')
            if (n,i)!=('01-04',1):
                assert base==now
                continue
            assert base[0]==now[0]
            initial=base[1][1]
            rows=[initial[j:j+16] for j in range(0,len(initial)-2,16)]
            tag=lambda row:unpack_from('<H',row)[0] in {0x1000+x for x in (41,42,45,48,50)}
            assert sum(map(tag,rows))==5
            assert b''.join(x for x in rows if not tag(x))+b'\xff\xff'==now[1][1]
    print('Private atlas bounds and visibility scope passed for five courses.')


if __name__=='__main__':
    check()
