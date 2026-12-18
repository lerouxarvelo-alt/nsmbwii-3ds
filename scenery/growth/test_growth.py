"""Verify reversible pipe overlays and the source timing of the climbing stems."""
import json
import os
import shlex
import shutil
import subprocess
import sys

from growth_art import HERE, OUT, ROUTES, read_png
from host import TMP


def verify():
    data = json.loads((OUT/'growth.json').read_text())
    atlas = read_png(OUT/'Pipes.png', 128, 64, 4)
    restored = bytearray(read_png(OUT/'Base6.png', 512, 1024))
    assert len(data['pipes']) == 5 and len(data['anchors']) == 3
    for x, y, u, v, w, h, stage, delay, mode, offset, n in data['pipes']:
        sizes = data['lengths'][offset:offset+n]
        assert 0 < u < u+w < 128 and 0 < v < v+h < 64
        assert len(sizes) == n and sorted(sizes) == sizes
        assert sizes[-1] == (h if mode == 1 else w)
        assert delay+n <= 110 and stage in (1, 3, 5)
        for row in range(h):
            for col in range(w):
                src = 4*((v+row)*128+u+col)
                dst = 3*((y+row)*512+x+col)
                assert atlas[src+3] in (0, 255)
                if atlas[src+3]:
                    restored[dst:dst+3] = atlas[src:src+3]
    assert restored == read_png(ROUTES/'Base6.png', 512, 1024)
    leaves = read_png(OUT/'Stems.png', 128, 128, 4)
    assert data['growing'] == 37 and len(data['stems']) == 45
    last = -1
    for j, (t, dx, dy, u, v, w, h) in enumerate(data['stems']):
        assert 0 < u < u+w < 128 and 0 < v < v+h < 128
        if j == data['growing']:
            assert last == 210
            last = -1
        assert t > last and -51 <= dy <= -4
        assert any(leaves[4*(v*128+u)+3:4*(v*128+u+w):4])
        last = t
    assert last == 28
    TMP.mkdir(parents=True, exist_ok=True)
    compiler = shlex.split(os.environ.get('CXX', 'clang++' if shutil.which('clang++') else 'c++'))
    if sys.platform == 'darwin' and shutil.which('xcrun'):
        sdk = os.environ.get('SDKROOT') or subprocess.check_output(['xcrun', '--show-sdk-path'], text=True).strip()
        compiler += ['-isysroot', sdk]
    exe = TMP / ('growth_host.exe' if os.name == 'nt' else 'growth_host')
    for active in (0, 1):
        subprocess.run(compiler+[f'-DTWIN_SKY_GATE={active}', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror', '-I', str(OUT),
                       str(HERE/'growth_host.cpp'), '-o', str(exe)], check=True,
                       env={**os.environ, 'TMPDIR': str(TMP)})
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    verify()
