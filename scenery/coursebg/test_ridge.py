"""Check 1-6 reuse, unit zoom, visible cloud positions and stereo pages."""
from struct import unpack_from

import backdrops as b
import highsky
from reef import meshes
from ridge import frame


def pair(stage,area):
    files = b.wii.load_wii(b.wii.STAGE/(stage+'.arc'))
    raw = b.wii.blocks(files[f'course/course{area}.bin'])
    return raw[4][:24],raw[5][:24]


def test():
    assert pair('01-06',1)==pair('01-03',1)
    assert pair('01-06',2)==pair('01-01',2)
    for row,y in zip(pair('01-06',3),(-340,-50)):
        assert unpack_from('>2H2h',row,2)==(0,0,y,0)
        assert unpack_from('>H',row,12)==(0x5202,)
        assert unpack_from('>H',row,18)==(0,)
    source = (b.OUTPUT/'dv_WAir.bcres').read_bytes()
    out = (b.OUTPUT/'dv_WSix.bcres').read_bytes()
    assert frame(source)==out
    assert b.pages(source)==b.pages(out)
    assert len(b.pages(out))==12
    for page in b.pages(source).values():
        span = slice(page.offset,page.offset+page.size)
        assert source[span]==out[span]
    highsky.guard_alias(out,'WSix')
    assert list(meshes(source))==list(meshes(out))
    assert len(out)==len(source)
    # Five visible rows retain the Wii Y values measured from the plane
    # at the screen center, with no 1-5 zoom gain left over.
    _,rows = highsky.cloud_rows('5202')
    parts = list(meshes(out))
    for _,idx,y0,y1,*_ in rows:
        if y1-350 < -205 or y0-350 > 205:
            continue
        i = (4,6,6,3,0,7)[idx]
        positions = parts[i][0]
        low = unpack_from('<f',out,positions[0]+4)[0]-96
        high = unpack_from('<f',out,positions[2]+4)[0]-96
        assert abs(low-(y0-340)) < .001
        assert abs(high-(y1-340)) < .001
    # A1 and A2 reuse the earlier generated models. The static WSix
    # background extends past the full 496 x 297.6 camera in both axes.
    vs = list(meshes(out))[1][0]
    left,bottom = unpack_from('<ff',out,vs[0])
    right,top = unpack_from('<ff',out,vs[3])
    assert left<-88 and right>408 and bottom<-52.8 and top>244.8


if __name__=='__main__':
    test()
    print('1-6 source rows, sky speed, offsets, overscan and stereo pages passed.')
