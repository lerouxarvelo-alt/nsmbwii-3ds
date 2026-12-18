"""Check every avatar frame and simulate the ARM layout's drawing rules."""
import os
import shlex
import shutil
import subprocess
import sys

from hero import ACTORS, FORMS, HERE, OUT, SOURCE, WIDTH, HEIGHT, load, layout, read_png, illuminate
from host import TMP


def verify():
    boxes = load()
    slots = layout(boxes)
    assert len(slots) == len(boxes) == 120
    first = []
    for actor in ACTORS:
        sheet = read_png(OUT / f'{actor}.png', WIDTH, HEIGHT, 4)
        raw = {f: read_png(SOURCE / f'{actor}_{f}.png', 256, 256, 4) for f in FORMS}
        touched = bytearray(WIDTH*HEIGHT)
        for n, ((form, k, dx, dy, w, h), (u, v)) in enumerate(zip(boxes, slots)):
            assert 0 < u < u+w < WIDTH and 0 < v < v+h < HEIGHT
            for r in range(v-1, v+h+1):
                assert not any(touched[r*WIDTH+u-1:r*WIDTH+u+w+1])
            frame = bytearray()
            for y in range(40):
                src = 4*((3 + k//6*42 + y)*256 + 3 + k%6*42)
                row = raw[form][src:src+160]
                if not dy <= y < dy+h:
                    assert not any(row[3::4])
                    continue
                dst = (v + y-dy)*WIDTH + u
                line = sheet[4*dst:4*(dst+w)]
                assert not any(row[3:4*dx:4]) and not any(row[4*(dx+w)+3::4])
                assert line == illuminate(row[4*dx:4*(dx+w)])
                touched[dst:dst+w] = bytes([1])*w
                frame.extend(line)
            if actor == ACTORS[0]:
                first.append(frame)
            else:
                assert frame != first[n], (form, k)
        assert not any(a for a, used in zip(sheet[3::4], touched) if not used)
    # The front idle frames show the movement of the rotor above the helmet.
    assert first[100][:300] != first[101][:300]
    TMP.mkdir(parents=True, exist_ok=True)
    compiler = shlex.split(os.environ.get('CXX', 'clang++' if shutil.which('clang++') else 'c++'))
    if sys.platform == 'darwin' and shutil.which('xcrun'):
        sdk = os.environ.get('SDKROOT') or subprocess.check_output(['xcrun', '--show-sdk-path'], text=True).strip()
        compiler += ['-isysroot', sdk]
    for setting in (0, 1):
        exe = TMP / ('hero_host.exe' if os.name == 'nt' else 'hero_host')
        subprocess.run(compiler+['-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
                       f'-DTWIN_UNLOCKS={setting}', '-I', str(OUT), str(HERE/'hero_host.cpp'), '-o', str(exe)],
                       check=True, env={**os.environ, 'TMPDIR': str(TMP)})
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    verify()
