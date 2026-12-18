"""Verify that both avatar sheets still fit and that the runtime observes all rungs."""
import os
import re
import shlex
import shutil
import subprocess
import sys

from climb_art import ACTORS, CACHE, DEST, HERE, layout, load, read_png, segments
from host import TMP


def verify():
    stats = (DEST/'ClimbData.inc').read_text()
    expr = r'\{([0-9,\-]+)\}'
    grips, data = stats.split('static constexpr Rung rungs[]')
    slots = [tuple(map(int,v.split(','))) for v in re.findall(expr,grips)]
    rows = [tuple(map(int,v.split(','))) for v in re.findall(expr,data)]
    assert rows == [v for v,_ in segments()]
    assert len(slots)==12 and len(rows)==20 and sum(a[4] for a in rows)==4
    used = bytearray(256*448)

    def reserve(u,v,w,h):
        assert 0<u<u+w<256 and 0<v<v+h<448
        for j in range(v-1,v+h+1):
            assert not any(used[j*256+u-1:j*256+u+w+1])
        for j in range(v,v+h):
            used[j*256+u:j*256+u+w] = bytes([1])*w

    boxes = load()
    for (*_,w,h), (u,v) in zip(boxes,layout(boxes)):
        reserve(u,v,w,h)
    expected = bytearray(len(used))
    for u,v,dx,dy,w,h,dw,dh in slots:
        assert 0<-dx<dw and -dh-6<=dy<0
        assert .8*dw<=w<=dw and .8*dh<=h<=dh
        reserve(u,v,w,h)
        for j in range(v,v+h):
            expected[j*256+u:j*256+u+w] = bytes([1])*w
    pairs = [read_png(DEST/f'{a}.png',256,448,4) for a in ACTORS]
    for pixels in pairs:
        assert not any(alpha and not ok for alpha,ok in zip(pixels[3::4],expected))
    for u,v,_,_,w,h,_,_ in slots:
        poses=[]
        for pixels in pairs:
            data = b''.join(pixels[4*(j*256+u):4*(j*256+u+w)] for j in range(v,v+h))
            assert max(data[3::4])==255
            poses.append(data)
        assert poses[0]!=poses[1]
    TMP.mkdir(exist_ok=True,parents=True)
    compiler = shlex.split(os.environ.get('CXX', 'clang++' if shutil.which('clang++') else 'c++'))
    if sys.platform == 'darwin' and shutil.which('xcrun'):
        sdk = os.environ.get('SDKROOT') or subprocess.check_output(['xcrun', '--show-sdk-path'],text=True).strip()
        compiler += ['-isysroot',sdk]
    exe=TMP/('climb_host.exe' if os.name=='nt' else 'climb_host')
    for setting in (0,1):
        include = [flag for path in [HERE, HERE.parent/'player', DEST, CACHE/'hero'] for flag in ['-I',str(path)]]
        subprocess.run(compiler+['-std=c++17','-O2','-Wall','-Wextra','-Werror',
                       f'-DTWIN_UNLOCKS={setting}']+include+[str(HERE/'climb_host.cpp'),'-o',str(exe)],
                       check=True, env={**os.environ, 'TMPDIR': str(TMP)})
        subprocess.run([str(exe)],check=True)


if __name__=='__main__':
    verify()
