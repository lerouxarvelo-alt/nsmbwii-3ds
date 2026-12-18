"""Verify the three castle scenes against Wii stage rows and native allocations."""
from struct import unpack_from

import backdrops as b
from reef import meshes
from fortress import warm_stone


def model(alias,donor,shape_count):
    original = (b.ROMFS/'Model'/'Distant_View'/('dv_'+donor+'.bcres')).read_bytes()
    data = (b.OUTPUT/('dv_'+alias+'.bcres')).read_bytes()
    assert len(data)==len(original)
    assert list(meshes(data))==list(meshes(original))
    assert len(list(meshes(data)))==shape_count
    assert b.pages(original)==b.pages(data)
    # Every scene dictionary still routes its high branch to the new name.
    name = ('dv_'+alias+'\0').encode('ascii')
    assert data.count(name)==1
    target = data.index(name)
    hits = 0
    for at in range(0,min(p.offset for p in b.pages(data).values()),4):
        if data[at:at+4]!=b'DICT':
            continue
        count, = unpack_from('<I',data,at+8)
        for i in range(count):
            entry = at+28+16*i
            bit,lo,hi,off = unpack_from('<IHHi',data,entry)
            if entry+8+off==target:
                assert name[bit//8]&(1<<(bit%8))
                hits+=1
    assert hits==2
    return data,original


def rect(data,index,n=0):
    span = list(meshes(data))[index][0]
    return tuple(unpack_from('<3f',data,i) for i in span[4*n:4*n+4])


def test():
    raw=b.wii.load_wii(b.wii.STAGE/'01-24.arc')
    for i,(code,speed,zone) in enumerate((
            (0x4002,((2,2),(1,1)),(224,256,8160,320)),
            (0x2A02,((7,0),(7,0)),(1568,1408,1456,224)),
            (0x3402,((0,0),(0,0)),(256,288,560,272))),1):
        blocks=b.wii.blocks(raw[f'course/course{i}.bin'])
        assert unpack_from('>4H',blocks[9])==zone
        for row,rate in zip(blocks[4:6],speed):
            assert unpack_from('>2H2h',row,2)==(*rate,0,0)
            assert unpack_from('>H',row,12)==(code,)
            assert unpack_from('>H',row,18)==(0,)

    fire,donor = model('WCastleFire','Shiro_Yogan',6)
    for page in b.pages(fire).values():
        start,end=page.offset,page.offset+page.size
        assert fire[start:end]!=donor[start:end]
    # Whole width of A1 at the 496-unit camera. Native joint movement
    # subtracts the source scroll component from the screen movement.
    arches = rect(fire,1)
    assert arches[0][0] <= 130 + .1875*248 - 248
    assert arches[3][0] >= 130 + .1875*(8160-248) + 248
    assert rect(fire,5)[0][0] <= 140 + .125*248 - 248
    assert rect(fire,5,3)[3][0] >= 140 + .125*(8160-248) + 248
    assert rect(fire,5)[0][1] < 101 - 148.8
    assert rect(fire,5)[3][1] > 101 + 148.8
    assert [rect(fire,4,j)[0][0]+64 for j in range(4)]==[120,840,1560,2280]
    assert (arches[3][0]-arches[0][0])/15==144
    for i,rate in ((1,.1875),(4,.25)):
        assert rect(fire,i)[3][1]>96+rate*(320-148.8-96)+148.8
        assert rect(fire,i)[0][1]<96+rate*(148.8-96)-148.8
    # Both ETC1 endpoints must be representable after warm quantization.
    for base in (0x000000d0,0x43333318,0xffffff40,0x10000021,0x30313218):
        output=warm_stone(base)
        assert output&0xfd==base&0xfd
        for shift in (8,16,24):
            channel=(output>>shift)&255
            delta=(channel&7)-(8 if channel&4 else 0)
            assert 0<=(channel>>3)+delta<=31 or base==output

    room,donor = model('WBrickCourt','Boss_Normal',13)
    crest=rect(room,5,1)
    assert 512+(crest[0][0]+crest[3][0])/2==672
    for face in (1,6):
        assert rect(room,face,3)[0][1]-496 < -432-123.84
        assert rect(room,face,1)[3][1]-496 > -432+123.84
    # The unrelated second model and its six meshes stay in place.
    for span,offset,kind,size in list(meshes(room))[7:]:
        assert room[offset:offset+size]==donor[offset:offset+size]
        for p in span:
            assert room[p:p+span.step]==donor[p:p+span.step]

    cellar,_ = model('WKeep','Shiro',4)
    wall=rect(cellar,3)
    assert wall[0][0]<160-248 and wall[3][0]>160+248
    assert wall[0][1]<96-148.8 and wall[3][1]>96+148.8


if __name__=='__main__':
    test()
    print('Wii 1-Castle source, geometry, stereo and dictionary checks passed.')
