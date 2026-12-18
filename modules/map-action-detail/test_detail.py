"""Check the page headers and the map-only texture lifecycle."""
import os
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile
import zlib

import detail
from verify import read_png


def check():
    atlas=detail.DEST
    pages=[atlas/f'W{w}.bin' for w in range(1,9)]
    cloth=None
    for world,path in enumerate(pages,1):
        body=path.read_bytes()
        assert len(body)==16+65536
        assert struct.unpack_from('<4I',body)==(detail.MAGIC,world,65536,zlib.crc32(body[16:]))
        pixels=read_png(path.with_suffix('.png'),256,256,4)
        assert any(pixels[:192*1024])
        if cloth is None:cloth=pixels[192*1024:]
        assert pixels[192*1024:]==cloth
        assert any(cloth[3::4])
    with tempfile.TemporaryDirectory(dir=atlas) as folder:
        target=Path(folder)/('test.exe' if os.name=='nt' else 'test')
        command=shlex.split(os.environ.get('CXX','c++'))
        source=Path(__file__).resolve().with_name('detail_host.cpp')
        subprocess.run(command+['-std=c++17','-Wall','-Wextra','-Werror',str(source),'-o',str(target)],check=True)
        subprocess.run([str(target)]+list(map(str,pages)),check=True)


if __name__=='__main__':check()
