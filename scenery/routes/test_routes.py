"""Exercise the generated atlas coordinates and replay all gate states on the host."""
import json
import os
from pathlib import Path
from unittest.mock import patch
import subprocess
import sys

from route_art import BASES, DEST, GATES, tables
from host import ROOT, compile_cpp
# The campaign also has an independent course/verify.py.
sys.path.insert(0,str(ROOT))
from verify import read_png

HERE=Path(__file__).resolve().parent


def verify(dest=DEST):
    manifest=json.loads((dest/'routes.json').read_text())
    data=manifest['worlds']
    assert set(map(int,data))==set(BASES)
    inc=dest/'RouteData.inc'
    with patch.dict(os.environ,TWIN_GRASSLAND='1' if 'rhythm' in data['1'] else '0'):
        assert inc.read_text()==tables(data)
    roads=data['1']['roads']
    street=read_png(dest/'W1Roads.png',512,128,4)
    assert len(roads['stops'])==5
    assert {(r[0],r[1]) for r in roads['paths']}=={(i,1) for i in (1,2,3,4,5,6,22)}|{(3,2)}
    if 'rhythm' in data['1']:assert len(roads['lit'])==7
    for row in roads['stops']+roads.get('lit',[])+roads['paths']:
        u,v,du,dv=row[-4:]
        assert 0<u<u+du<512 and 0<v<v+dv<128
        assert any(street[4*(r*512+u)+3:4*(r*512+u+du):4].strip(b'\0') for r in range(v,v+dv))
    total=0
    for key,entry in data.items():
        w=int(key)
        W,H=entry['sheet']
        assert W==256 and H in (128,256)
        width,height=entry['width'],entry['height']
        sheet=read_png(dest/f'Atlas{w}.png',W,H,4)
        read_png(dest/f'Base{w}.png',width,height)
        tracks=entry['tracks']
        assert 0<len(tracks)<=(9 if w==8 else 4)
        assert {t['clip'] for t in tracks}==set(BASES[w][1])
        for track in tracks:
            name=track['clip']
            assert (track['stage'],track['gate'])==GATES[name]
            previous=-1
            poses=track['poses']
            assert poses
            for tick,x,y,dx,dy,u,v,du,dv in poses:
                assert previous<tick<=track['duration']
                assert 0<dx<=255 and 0<dy<=255
                assert 0<du<=255 and 0<dv<=255
                assert 0<u<u+du<W and 0<v<v+dv<H
                assert x<width and y<height and x+dx>0 and y+dy>0
                previous=tick
                total+=1
            # A long pier needs all 14 nested sanbashi bones to reach the tower.
            if name=='RW803W8T0':
                assert poses[0][0]==11 and poses[-1][0]>=120 and poses[-1][3]>=180
            if track['part'].startswith('tobiishi'):
                assert all(p[2]+p[4]==poses[-1][2]+poses[-1][4] for p in poses)
            if track['part'].startswith('MoveCloud'):
                assert poses[0][0]==0 and poses[0][1:3]!=poses[-1][1:3]
            assert any(sheet[4*(r*W+u)+3:4*(r*W+u+du):4].strip(b'\0') for r in range(v,v+dv))
    print(f'Checked {len(data)} route atlases and {total} poses',flush=True)


if __name__=='__main__':
    verify()
    # A generated wrapper under the local output directory keeps the private
    # header next to the build and avoids adding an include path to host.py.
    path=DEST/'probe.cpp'
    host=(HERE/'route_host.cpp').read_text()
    header=(HERE/'RouteEvents.hpp').read_text()
    island='rhythm' in json.loads((DEST/'routes.json').read_text())['worlds']['1']
    path.write_text(f'#define TWIN_GRASSLAND {int(island)}\n'+
                    host.replace('#include "RouteEvents.hpp"',header.replace('#pragma once','')))
    exe=compile_cpp(path,DEST/'RouteData.inc')
    subprocess.run([str(exe)],check=True)
