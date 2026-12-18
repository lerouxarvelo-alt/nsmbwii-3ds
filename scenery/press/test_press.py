"""Validate the World 3 patch and simulate both settings of the optional path reveal."""
import json
import os
import shlex
import shutil
import subprocess
import sys
from pathlib import Path
from press_art import DEST, HERE, ROOT
from host import TMP
sys.path.insert(0,str(ROOT))
from verify import read_png


def verify():
    read_png(DEST/'Press.png',128,256)
    data=json.loads((DEST/'press.json').read_text())
    on,off=data['frames']['On'],data['frames']['Off']
    assert len(on)==len(off)==len(data['offsets'])==32
    assert on[0]==off[-1] and off[0]==on[-1] and on[-1]!=off[-1]
    assert len(set(data['buttons']))==3
    assert all(0<=id<24 for id in on+off+data['buttons'])
    assert min(data['offsets'])==-5 and data['offsets'][0]==data['offsets'][-1]==0
    TMP.mkdir(parents=True,exist_ok=True)
    compiler=shlex.split(os.environ.get('CXX','clang++' if shutil.which('clang++') else 'c++'))
    if sys.platform=='darwin' and shutil.which('xcrun'):
        sdk=os.environ.get('SDKROOT') or subprocess.check_output(['xcrun','--show-sdk-path'],text=True).strip()
        compiler+=['-isysroot',sdk]
    for setting in (0,1):
        exe=TMP/('press_host.exe' if os.name=='nt' else 'press_host')
        subprocess.run(compiler+['-std=c++17','-O2','-Wall','-Wextra','-Werror',
                       f'-DTWIN_UNLOCKS={setting}','-I',str(DEST),str(HERE/'press_host.cpp'),'-o',str(exe)],
                       check=True,env={**os.environ,'TMPDIR':str(TMP)})
        subprocess.run([str(exe)],check=True)


if __name__=='__main__':
    verify()
