"""Check all 12 native pages, using the same offsets as Walker.hpp."""
from struct import unpack_from
from portraits import CACHE,WIDTH,HEIGHT,COUNT,MAGIC,morton


def check(path,actor,form):
    blob=path.read_bytes()
    assert len(blob)==16+512*512*2
    assert unpack_from('<4I',blob)==(MAGIC,actor,form,len(blob)-16)
    table=16+2*WIDTH*HEIGHT
    assert table+8*COUNT<=len(blob)

    def pixel(x,y):
        tile=(y//8)*(WIDTH//8)+x//8
        k=16+2*(tile*64+morton(x)+2*morton(y))
        return (blob[k],blob[k+1])
    occupied=set()
    pictures=[]
    for i in range(COUNT):
        u,v,dx,dy,w,h=unpack_from('<HHbbBB',blob,table+i*8)
        assert 0<u<u+w<WIDTH and 0<v<v+h<HEIGHT
        assert 2<=w<=96 and 2<=h<=96 and not ((w|h)&1)
        assert -24<=dx<0 and -38<=dy<0
        assert -24<=-dx-w//2<=0
        assert dx+w//2<=24 and dy+h//2<=10
        for j in range(v,v+h):
            assert not (pixel(u-1,j)[0]&15 or pixel(u+w,j)[0]&15)
            for x in range(u,u+w):
                address=j*WIDTH+x
                assert address not in occupied
                occupied.add(address)
        for x in range(u,u+w):
            assert not (pixel(x,v-1)[0]&15 or pixel(x,v+h)[0]&15)
        picture=bytes(t for y in range(v,v+h) for x in range(u,u+w) for t in pixel(x,y))
        assert sum(bool(b&15) for b in picture[::2])>160
        pictures.append(picture)
    assert len(set(pictures[:20]))>=15
    for direction in range(3):
        start=20+16*direction
        assert len(set(pictures[start:start+12]))==12
        assert len(set(pictures[start+12:start+16]))>=3


if __name__=='__main__':
    for actor,name in enumerate('ML'):
        for form in range(6):
            check(CACHE/'avatars'/f'{name}{form}.bin',actor,form)
    print('Checked 816 packed map poses, transparent crop borders and mirrored anchors.')
