"""Compile a host simulation with the integrated ARM source headers."""
import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from host import TMP


def host(source):
    if (source/'Transit.hpp').read_bytes() != (HERE/'Transit.hpp').read_bytes():
        raise ValueError('Rebuild the ARM source directory with the current Transit.hpp')
    TMP.mkdir(exist_ok=True, parents=True)
    compiler = shlex.split(os.environ.get('CXX', 'clang++' if shutil.which('clang++') else 'c++'))
    if sys.platform == 'darwin' and shutil.which('xcrun'):
        sdk = os.environ.get('SDKROOT') or subprocess.check_output(['xcrun', '--show-sdk-path'], text=True).strip()
        compiler += ['-isysroot', sdk]
    exe = TMP/('transit_host.exe' if os.name == 'nt' else 'transit_host')
    for value in (0, 1):
        subprocess.run(compiler+['-std=c++17', '-O2', '-I', str(source), f'-DTWIN_UNLOCKS={value}',
                       f'-DTWIN_VINE_EVENTS={int((source/"VinePaths.inc").exists())}',
                       str(HERE/'transit_host.cpp'), '-o', str(exe)], check=True,
                       env={**os.environ, 'TMPDIR': str(TMP)})
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--arm-source', type=Path, required=True)
    host(parser.parse_args().arm_source)
