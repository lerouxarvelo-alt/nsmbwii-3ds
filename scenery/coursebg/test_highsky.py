"""Validate private 1-5 sky outputs after running highsky.build()."""
import math
from struct import unpack_from

import highsky as sky
import backdrops as b
from reef import meshes


def stage_inputs():
    course = b.wii.load_wii(b.wii.STAGE/'01-05.arc')
    for area,code,near,far in ((1,0x4502,(-20,0),(40,230)),(2,0x5202,(-350,0),(-50,0))):
        section = b.wii.blocks(course[f'course/course{area}.bin'])
        a,c = section[4][:24],section[5][:24]
        assert unpack_from('>2H2h',a,2)==(2,2,*near)
        assert unpack_from('>2H2h',c,2)==(1,1,*far)
        assert unpack_from('>H',a,12)==unpack_from('>H',c,12)==(code,)
        assert unpack_from('>H',a,18)==(1,) and unpack_from('>H',c,18)==(2,)
        _,rows = sky.cloud_rows('%04X'%code)
        assert len(rows)==(7 if area==1 else 14)
        assert {row[0] for row in rows}=={'kumoA5','kumoA6'}
        planes = sky.draw_lists(rows,area==2)
        if area==1:
            assert list(map(len,planes))==[2,24,1,2,1,1,1,1]
        else:
            assert list(map(len,planes))==[1,1,0,1,1,1,1,1]


def project_landmarks():
    # Three different camera positions. On the 836-pixel Dolphin capture
    # the first yellow hill was centred at 296, 155 and 89, respectively.
    _,rows = sky.cloud_rows('4502')
    planes = sky.draw_lists(rows,False)
    first_hill = planes[1][7]
    assert first_hill[:2]==planes[1][6][:2]
    left,right = first_hill[:2]
    yellow = left+(right-left)*86/256
    for cx,reference in ((763,296),(1373,155),(1650,89)):
        dx = yellow - 160 - (cx-480)*(1-sky.tracks(False)[1])
        assert abs(418+dx*836/496-reference)<4

    # The whole view stays covered while jumping and during the earlier
    # narrower entrance camera. Include margin around the taller 3DS crop.
    for area,xs,ys in ((1,(525,7603),(500,875)),(2,(768,768),(632,632))):
        _,rows = sky.cloud_rows('4502' if area==1 else '5202')
        bg = sky.draw_lists(rows,area==2)[1]
        rate = 1-sky.tracks(area==2)[1]
        for x in xs:
            for y in ys:
                local_x=160+rate*(x-(480 if area==1 else 672))
                local_y=96+rate*((896 if area==1 else 672)-y)
                for dx in (-253,0,253):
                    for dy in (-154,0,154):
                        assert any(l<=local_x+dx<=r and bottom<=local_y+dy<=top
                                   for l,r,bottom,top,*_ in bg)


def geometry():
    source = b.ROMFS/'Model/Distant_View'
    donor = (source/'dv_Sora.bcres').read_bytes()
    for name in ('WSky','WAir'):
        file = 'dv_'+name+'.bcres'
        data = (b.OUTPUT/file).read_bytes()
        assert not (source/file).exists()
        assert len(data)==len(donor)
        assert b.pages(data)==b.pages(donor)
        assert list(meshes(data))==list(meshes(donor))
        sky.guard_alias(data,name)
        bad = data.replace(('dv_'+name+'\0').encode(),b'dv_BAD5\0')
        try:
            sky.guard_alias(bad,'BAD5')
        except ValueError:
            pass
        else:
            raise AssertionError('Digit alias would select the null Patricia branch')
        sections = list(meshes(data))
        for verts,idx,kind,n in sections:
            refs = data[idx:idx+n]
            assert kind==0x1401 and max(refs)<len(verts)
            for j in set(refs):
                assert all(math.isfinite(v) for v in unpack_from('<3f',data,verts[j]))
        images = {}
        for slot,page in b.pages(data).items():
            rg = slice(page.offset,page.offset+page.size)
            assert data[rg]!=donor[rg], slot
            images[slot[8:]]=data[rg]
        assert images['Cloud03Volume3D']==images['Cloud03bVolume3D']
        assert images['mountain1Volume3D']==images['mountain1Vjolume3D']
        for p in (0x5260,0x52c4):
            for coord in (p,p+16):
                assert unpack_from('<f',data,coord)==((-4 if name=='WSky' else -5),)


if __name__=='__main__':
    stage_inputs()
    project_landmarks()
    geometry()
    print('1-5 source rows, motion, parallax, coverage, Sora dictionaries and stereo pages passed.')
