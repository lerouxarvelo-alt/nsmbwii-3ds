"""Run after the map, map-motion and map-action generators."""
from pathlib import Path
import os
import runpy
import shlex
import subprocess
import tempfile

import action
from action import DEST, HERE, read_png


def frame_data():
    groups,roots=action.atlas()
    assert len(roots)==3
    assert len(groups['poses'])==8*14
    assert len(groups['flags'])==12

    def check(sheet,width,cells):
        allocated={}
        for cell in cells:
            u,v,x,y,w,h=cell
            assert w>0 and h>0 and -32<=x<32 and -42<=y<22
            assert any(sheet[((v+j)*width+u+i)*4+3]>127 for i in range(w) for j in range(h))
            for a,b in [(u+i,v+j) for i in range(-1,w+1) for j in (-1,h)]+[(u+i,v+j) for i in (-1,w) for j in range(h)]:
                assert sheet[4*(b*width+a)+3]==0, (cell,a,b)
            for j in range(v,v+h):
                for i in range(u,u+w):
                    assert allocated.setdefault((i,j),tuple(cell))==tuple(cell)
    for world in range(1,9):
        old=read_png(DEST/f'W{world}.png',128,128,4)
        new=read_png(DEST/f'Action{world}.png',128,128,4)
        assert old[96*512:]==new[96*512:]
        poses=groups['poses'][(world-1)*14:world*14]
        extras={1:groups['pennants'],8:groups['bars']}.get(world,[])
        check(new,128,poses+extras)
        if world==1:
            for i,(u,v,x,y,w,h) in enumerate(poses[:8]):
                assert (u-x,v-y)==(16+i%4*32,28+i//4*32)
    old=read_png(DEST/'Props.png',256,96,4)
    new=read_png(DEST/'ActionProps.png',256,96,4)
    for y in range(96):
        for x in range(256):
            if (y<32 and x>=128) or (81<=y<95 and x<224):continue
            k=4*(y*256+x)
            assert old[k:k+4]==new[k:k+4]
    check(new,256,[(u,v-416,x,y,w,h)for u,v,x,y,w,h in groups['flags']])


def replay():
    emit=runpy.run_path(str(HERE.parents[1]/'select'/'events.py'))['emit']
    os.environ['TWIN_MAP_PROPS']='1'
    with tempfile.TemporaryDirectory(dir=DEST) as scratch:
        dest=Path(scratch)/'EventPoints.hpp'
        for enabled in (False,True):
            os.environ['TWIN_MAP_ACTION']='1' if enabled else '0'
            emit(dest)
            assert ('namespace action_data' in dest.read_text())==enabled
        command=shlex.split(os.environ.get('CXX','c++'))
        binary=dest.with_name('action-test'+('.exe' if os.name=='nt' else ''))
        for pages in ('0','1'):
            subprocess.run(command+['-std=c++17','-Wall','-Wextra','-Werror','-I',scratch,
                                    '-DTWIN_LANDSCAPES='+pages,
                                    str(HERE/'action_host.cpp'),'-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)


if __name__=='__main__':
    action.emit()
    frame_data()
    replay()
