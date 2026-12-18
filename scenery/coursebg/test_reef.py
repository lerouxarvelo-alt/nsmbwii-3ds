"""Check four private aliases and both zones of both 1-4 areas after opening.py."""
from pathlib import Path
from struct import unpack_from
import os
import sys
from backdrops import OUTPUT, ROMFS, pages, wii

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'course'))
os.environ['NSMB_DUAL_BACKDROPS']=str(OUTPUT)
import backgrounds
from reef import meshes


def geometry():
    for base,aliases in (('Nohara',('WShore','WIslet')),('Suichu',('WReefs','WAtoll'))):
        donor=(ROMFS/'Model/Distant_View'/f'dv_{base}.bcres').read_bytes()
        for alias in aliases:
            data=(OUTPUT/f'dv_{alias}.bcres').read_bytes()
            assert len(data)==len(donor) and pages(data)==pages(donor)
            assert data.count(('dv_'+alias+'\0').encode())==1
            assert list(meshes(data))==list(meshes(donor))
            if base=='Suichu':
                parts=list(meshes(data))
                assert any(data[parts[7][1]:parts[7][1]+parts[7][3]])
                for verts,idx,kind,n in parts:
                    if kind==0x1401:
                        assert max(data[idx:idx+n])<len(verts)
                    else:
                        assert kind==0x1403 and max(unpack_from('<%dH'%(n//2),data,idx))<len(verts)


def zones():
    course=wii.load_wii(wii.STAGE/'01-04.arc')
    for enabled in (False,True):
        os.environ['TWIN_OPENING_VIEW']=str(int(enabled))
        for a,expected in ((1,['WShore','WIslet']),(2,['WReefs','WAtoll'])):
            b=wii.blocks(course[f'course/course{a}.bin'])
            rows=[]
            for row in wii.rows(b[9],24):
                x,y,w,h=unpack_from('>4H',row)
                rows.append(dict(x=x,y=y,w=w,h=h,id=row[12],bound=row[13],
                                 tracking=0,progress=0))
            ctx=dict(zones=rows,entrances=[],stats={})
            data,labels=backgrounds.encode(ctx,'01-04',a,b)
            names=[r[8:24].rstrip(b'\0').decode() for r in wii.rows(labels,28)]
            assert (names==expected)==enabled, (a,names,enabled)
            if enabled:
                assert len(data)==56 and data[24]==0 and data[52]==1
                assert backgrounds.replacement('04-04','Suichu',0x502,0x502,0,1)!='WAtoll'


if __name__=='__main__':
    geometry()
    zones()
    print('Shore, island, reef and alcove selection, isolation, native geometry and stereo layouts passed.')
