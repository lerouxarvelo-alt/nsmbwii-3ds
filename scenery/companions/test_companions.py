"""Check all 131,072 RGBA4 texels against the local credits companion renders."""
import json
from struct import unpack_from

from companions import ACTORS, HEIGHT, WIDTH, OUT, poses
from verify import read_png


def verify():
    source = read_png(OUT/'Cast.png',WIDTH,HEIGHT,4)
    meta = json.loads((OUT/'Cast.json').read_text())
    header = (OUT/'Cast.inc').read_text().splitlines()
    assert header[0]=='alignas(128) static const unsigned char partyAtlas[]={' and header[-1]=='};'
    tiled = bytes(int(v) for v in ''.join(header[1:-1]).rstrip(',').split(','))
    assert len(tiled)==262144 and len(poses())==32 and len(meta['actors'])==4
    # Decode the three interleaved bit pairs independently of the encoder.
    pixels = bytearray(len(source))
    for n in range(0,len(tiled),2):
        tile,off = divmod(n//2,64)
        x = (tile%32)*8 + (off&1) + ((off&4)>>1) + ((off&16)>>2)
        y = (tile//32)*8 + ((off&2)>>1) + ((off&8)>>2) + ((off&32)>>3)
        k = 4*(y*WIDTH+x)
        rgba, = unpack_from('<H',tiled,n)
        value = tuple(((rgba>>shift)&15)*17 for shift in (12,8,4,0))
        expected = source[k:k+4] if source[k+3] else bytes(4)
        assert max(abs(a-b) for a,b in zip(expected,value))<=8
        pixels[k:k+4] = bytes(value)

    for slot, (actor,palette,_) in enumerate(ACTORS):
        item = meta['actors'][slot]
        assert item['model']==actor and item['palette']==palette
        assert len(item['bounds'])==32
        unique = set()
        for i,(x,y,w,h) in enumerate(item['bounds']):
            assert 0<x and 0<y and x+w<=31 and y+h<=31
            if 16<=i<20:
                assert abs(y+y+h-32)<=1
            else:
                assert y+h==30
            starts = (4*((128*slot+32*(i//8)+row)*WIDTH+32*(i%8)) for row in range(32))
            tile = b''.join(pixels[j:j+128] for j in starts)
            assert tile not in unique,(actor,i)
            unique.add(tile)
            alpha = tile[3::4]
            assert sum(bool(a) for a in alpha)>160
            for border in (alpha[:32],alpha[-32:],alpha[::32],alpha[31::32]):
                assert not any(border)
        if slot in (2,3):
            pane = pixels[slot*128*WIDTH*4:(slot+1)*128*WIDTH*4]
            diff = sum((pane[i]-pane[i+2])*pane[i+3] for i in range(0,len(pane),4))
            assert (diff>0)==(slot==2)
    print('Verified 128 distinct per-character poses and 131072 PICA texels')


if __name__ == '__main__':
    verify()
