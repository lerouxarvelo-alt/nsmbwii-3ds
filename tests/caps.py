"""Verify 1-5 t441 geometry, resource bounds and vanilla fallbacks from local inputs."""
from collections import Counter
from pathlib import Path
import sys
from struct import unpack_from
from tempfile import TemporaryDirectory
from unittest.mock import patch

ROOT=Path(__file__).resolve().parent.parent
sys.path.insert(0,str(ROOT/'sprites'))
import cap_assets as assets
from cap_assets import tiles,wii
import sprites


def conversion(enabled,stage='01-05',area=1):
    env={'TWIN_BOLT_MUSHROOMS':'1','TWIN_COIN_MOTION':'1','TWIN_FLORA':'1','TWIN_CAPS':str(int(enabled))}
    with patch.dict('os.environ',env):
        course=wii.load_wii(wii.STAGE/'01-05.arc')
        blocks=wii.blocks(course['course/course1.bin'])
        layers=wii.layers(course,1)
        ctx={'zones':[dict(id=0,y=208,h=768)],'entrances':[]}
        _,native=tiles.convert(stage,area,blocks,layers,ctx)
        ctx['native_layers']=native
        c=sprites.Convert(stage,area,blocks,layers,ctx)
        for t,x,y,a,b,d,z,l in c.entries:
            if t!=441:
                continue
            c.x,c.y,c.z,c.layer=x,y,z,l
            assert c.motion(t,x,y,a,b,d,z)
        assert c.adapted[441]==17
        return [unpack_from('<H',x)[0]for x in c.out],native


def check():
    caps,plants=assets.sites()
    assert (len(caps),len(plants))==(17,39)
    assert Counter(c[-1] for c in caps)=={0:10,1:2,2:5}
    assert caps[0]==(496,672,16,8,0)
    assert (1768,672,8,3,2) in caps and (4352,688,16,6,1) in caps
    # Window occupancies change only on entry or exit, always at integer x.
    assert max(sum(abs(x-c[0])<=552 for c in caps) for x in range(7809))<=6
    def quads(cell):
        return (cell<=45 or cell>=49)+2*(cell>=46)
    assert max(sum(quads(cell) for x,_,cell in plants if abs(x-p)<=512)
               for p in range(7809))<=24
    plain,raw=conversion(False)
    custom,render=conversion(True)
    assert plain==[124]*17 and custom==[]
    assert conversion(True,'01-03')==(plain,raw)
    assert conversion(True,area=2)==(plain,raw)
    assert set(render)==set(raw)
    for n,content in raw.items():
        if n!=1:
            assert render[n]==content
            continue
        rows=[content[i:i+16]for i in range(0,len(content)-2,16)]
        keep=[x for x in rows if not 0x1029<=unpack_from('<H',x)[0]<=0x1033]
        assert len(keep)==len(rows)-39 and b''.join(keep)+b'\xff\xff'==render[n]
    with TemporaryDirectory() as folder:
        out=Path(folder)
        assets.generate(out)
        for name,size in zip(assets.MODELS,(174720,52352,91776)):
            blob=(out/(name+'.bcres')).read_bytes()
            assert blob[:4]==b'CGFX' and len(blob)==size==unpack_from('<I',blob,12)[0]
        sheet=(out/'SkyGarden.bin').read_bytes()
        assert len(sheet)==16400 and unpack_from('<4I',sheet)==(0x31544853,256,32,16)
        assert (out/'WiiCapData.hpp').read_text().count('{"WiiCap')==3
    print('W1-5 caps: 17 surfaces, 39 plants, 3 CGFX and 1 sheet. Pool bounds, course scoping and fallback passed.')


if __name__=='__main__':
    check()
