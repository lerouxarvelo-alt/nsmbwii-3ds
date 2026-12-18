"""Verify the generated bramble sheet and replay controller and save-state transitions."""
import argparse
import csv
import json
import os
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

from vine_art import DEST, SEQUENCES, STATES, data_files
from host import ROOT, TMP
from maps import routes
sys.path.insert(0,str(ROOT))
from verify import read_png


def verify():
    data=json.loads((DEST/'vines.json').read_text())
    roads,points,plants=data['roads'],data['points'],data['plants']
    cells,curves=data['cells'],data['curves']
    assert data['sequences']==list(SEQUENCES)
    assert len(roads)==15 and len(plants)==22
    assert all(len(k)==91 for k in curves)
    assert all(0<=a<12 and 0<=coverage<=64 for c in curves for a,coverage in c)
    pixels=read_png(DEST/'Atlas.png',256,512,4)
    for u,v,dx,dy,w,h in cells:
        assert 0<u<u+w<256 and 0<v<v+h<512
        assert any(pixels[(r*256+u)*4+3:(r*256+u+w)*4:4].strip(b'\0') for r in range(v,v+h))
    for plant in plants:
        assert len(plant['cells'])==12 and max(plant['cells'])<len(cells)
        assert len(plant['curves'])==5
        for pair,index in zip(SEQUENCES,plant['curves']):
            a,b=(s in plant['states'] for s in pair)
            if a==b:
                assert index==-1
            else:
                assert 0<=index<len(curves)
                keys=curves[index]
                assert keys[0][1]==64*int(a) and keys[-1][1]==64*int(b)
    source=routes()['W5/routeW5.csv'].decode('shift_jis')
    labels={frozenset((row[0][1:5],row[0][5:])):row[2] if len(row)>2 else ''
            for row in csv.reader(source.splitlines()) if row}
    projected=json.loads((DEST.parent/'out/W5.json').read_text())['points']
    checked=0
    for road in roads:
        assert any(road['paths'])
        for mode,path,(index,count) in zip(STATES,road['paths'],road['lookup']):
            assert len(path)==count
            for a,b in zip(path,path[1:]):
                assert mode not in labels[frozenset((a,b))],(mode,a,b)
                checked+=1
            assert [[*projected[k],0] for k in path]==points[index:index+count]
    paths,poses=data_files(roads,points,cells,curves,plants)
    assert paths==(DEST/'VinePaths.inc').read_text()
    assert poses==(DEST/'VineData.inc').read_text()
    print(f'Checked {len(cells)} bramble cells, {checked} walking segments and five transitions',flush=True)


def host(arm_source):
    for f in ('VineData.inc','VinePaths.inc'):
        if (arm_source/f).read_bytes()!=(DEST/f).read_bytes():
            raise ValueError('Rebuild the ARM source directory with this set of vines')
    TMP.mkdir(parents=True,exist_ok=True)
    compiler=shlex.split(os.environ.get('CXX','clang++' if shutil.which('clang++') else 'c++'))
    if sys.platform=='darwin' and shutil.which('xcrun'):
        sdk=os.environ.get('SDKROOT') or subprocess.check_output(['xcrun','--show-sdk-path'],text=True).strip()
        compiler+=['-isysroot',sdk]
    exe=TMP/('vine_host.exe' if os.name=='nt' else 'vine_host')
    subprocess.run(compiler+['-std=c++17','-O2','-I',str(arm_source),
                   str(Path(__file__).with_name('vine_host.cpp')),'-o',str(exe)],check=True,
                   env={**os.environ,'TMPDIR':str(TMP)})
    subprocess.run([str(exe)],check=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--arm-source',type=Path,help='Integrated ARM source directory from a vine-enabled build')
    args=parser.parse_args()
    verify()
    if args.arm_source:
        host(args.arm_source)
