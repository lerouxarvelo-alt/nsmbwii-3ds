"""Run after opening.py with a private pair of source games."""
from pathlib import Path
from struct import unpack_from
from tempfile import TemporaryDirectory
import os
import sys

from opening import OUTPUT, ROMFS, SHAPES, pages, shapes
from backdrops import wii
import wdeep

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'course'))
os.environ['NSMB_DUAL_BACKDROPS'] = str(OUTPUT)
import backgrounds
import extras


def views():
    for base, alias, changed in (('Nohara_Castle', 'WStart_Castle', 12),
                                 ('Chika', 'WDeep', 10),
                                 ('Chika', 'WVein', 10)):
        src = (ROMFS / 'Model' / 'Distant_View' / f'dv_{base}.bcres').read_bytes()
        dst = (OUTPUT / f'dv_{alias}.bcres').read_bytes()
        assert len(src) == len(dst)
        assert pages(src) == pages(dst)
        assert dst.count(f'dv_{alias}\0'.encode()) == 1
        edits = 0
        for page in pages(src).values():
            section = slice(page.offset, page.offset + page.size)
            edits += src[section] != dst[section]
        assert edits == changed, (alias, edits)
        if alias == 'WStart_Castle':
            assert shapes(src) == shapes(dst)
            for i in (0, 1, 2, 5):
                for at in shapes(dst)[i]:
                    u, v = unpack_from('<2f', dst, at+12)
                    assert 0 <= u <= 1 and 0 <= v <= 1
            assert [len(span) for span in shapes(src)] == [n for n, stride in SHAPES]
        if alias in ('WDeep','WVein'):
            assert wdeep.streams(src) == wdeep.streams(dst)
            for m, v, stride, idx, size in wdeep.streams(dst):
                assert unpack_from('<3f', dst, m+0x74) == (.5,)*3
                fmt = '<6H' if stride == 36 else '<6B'
                assert unpack_from(fmt, dst, idx) == (0, 1, 2, 2, 1, 3)
                assert not any(dst[idx+(12 if stride == 36 else 6):idx+size])
                if alias=='WDeep':
                    assert unpack_from('<2f', dst, v+stride-12) == (0, 1)
                    assert unpack_from('<2f', dst, v+4*stride-12) == (1, 0)
                else:
                    uv=[unpack_from('<2f', dst, v+(k+1)*stride-12) for k in range(4)]
                    assert uv[0][0]==uv[1][0] and uv[2][0]==uv[3][0]
                    assert uv[2][0]-uv[0][0] > 3 and uv[0][1]>uv[1][1]
    assert len((OUTPUT / 'dv_WClear.bctex').read_bytes()) == 896


def framing():
    course = wii.load_wii(wii.STAGE / '01-01.arc')
    for enabled in (False, True):
        os.environ['TWIN_OPENING_VIEW'] = str(int(enabled))
        stats = {}
        for area in (1, 2):
            b = wii.blocks(course[f'course/course{area}.bin'])
            zones = []
            for row in wii.rows(b[9], 24):
                x, y, w, h = unpack_from('>4H', row)
                zones.append(dict(x=x, y=y, w=w, h=h, id=row[12], bound=row[13],
                                  tracking=0, progress=0))
            ctx = dict(zones=zones, entrances=[], stats={}, native_layers={})
            extras.adapt_transfers('01-01', area, ctx, [])
            data, models = backgrounds.encode(ctx, '01-01', area, b)
            stats[area] = ctx['stats']
            if area == 1:
                x, _, width, _ = unpack_from('<4H', data)
                assert x == (632 if enabled else 672) and x + width == 7328
                assert models[8:].startswith(b'WStart_Castle' if enabled else b'Nohara_Castle')
            else:
                assert models[8:].startswith(b'WDeep') == enabled
                for index, center in enumerate((1248, 2016)):
                    x, y, width, height = unpack_from('<4H', data, index*28)
                    assert x + width//2 == center and width == (496 if enabled else 512)
                    assert height == (298 if enabled else 272)
                    assert y + height//2 == (344, 376)[index]
        with TemporaryDirectory() as out:
            backgrounds.audit(Path(out) / 'test.csv', {'01-01': stats})
        assert backgrounds.replacement('01-40', 'Nohara_Castle', 0x102, 0x102) == 'Nohara_Castle'


def vaults():
    course=wii.load_wii(wii.STAGE/'01-02.arc')
    for enabled in (False,True):
        os.environ['TWIN_OPENING_VIEW']=str(int(enabled))
        b=wii.blocks(course['course/course2.bin'])
        zones=[]
        for row in wii.rows(b[9],24):
            x,y,w,h=unpack_from('>4H',row)
            zones.append(dict(x=x,y=y,w=w,h=h,id=row[12],bound=row[13],
                              tracking=0,progress=0))
        ctx=dict(zones=zones,entrances=[],stats={},native_layers={})
        extras.adapt_transfers('01-02',2,ctx,[])
        data,labels=backgrounds.encode(ctx,'01-02',2,b)
        assert labels[8:].startswith(b'WVein')==enabled
        assert unpack_from('<4H',data)==(320,272,5520,321)
        for index,center,w,height in ((1,4800,512,336),(2,2784,768,384)):
            x,y,width,h=unpack_from('<4H',data,index*28)
            assert (y,h)==(944,height)
            assert width==(496 if enabled else w)
            if enabled:assert x+width//2==center
        assert backgrounds.replacement('02-02','Chika',0x302,0x302)!='WVein'


def pasture():
    course=wii.load_wii(wii.STAGE/'01-03.arc')
    for enabled in (False,True):
        os.environ['TWIN_OPENING_VIEW']=str(int(enabled))
        for area,label in enumerate(('WField','WVein','WCloud'),1):
            b=wii.blocks(course[f'course/course{area}.bin'])
            zones=[]
            for row in wii.rows(b[9],24):
                x,y,w,h=unpack_from('>4H',row)
                zones.append(dict(x=x,y=y,w=w,h=h,id=row[12],bound=row[13],
                                  tracking=0,progress=0))
            ctx=dict(zones=zones,entrances=[],stats={})
            start=[(z['x'],z['y'],z['w'],z['h']) for z in zones]
            data,labels=backgrounds.encode(ctx,'01-03',area,b)
            assert labels[8:].startswith(label.encode())==enabled, (area,labels)
            # Both short vaults are horizontally scrollable. The vertical
            # adjustment is applied at run time without moving course bounds.
            for i,box in enumerate(start):
                assert unpack_from('<4H',data,28*i)==box
        assert backgrounds.replacement('01-04','Nohara',0x102,0x102,0,1)!='WField'


if __name__ == '__main__':
    vaults()
    pasture()
    views()
    framing()
    print('Opening views, source markers, alias isolation and native layouts passed.')
