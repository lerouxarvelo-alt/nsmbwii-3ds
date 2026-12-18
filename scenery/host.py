"""Native helper compilation shared by the map and character renderers."""
from pathlib import Path
import os
import shlex
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
CACHE = Path(os.environ.get("NSMB_DUAL_OUT", ROOT.parent)) / "scenery"
TMP = CACHE / "tmp"

def compile_cpp(src, *deps):
    TMP.mkdir(parents=True, exist_ok=True)
    exe = TMP / (src.stem + (".exe" if os.name == "nt" else ""))
    if exe.exists() and exe.stat().st_mtime >= max(p.stat().st_mtime for p in (src, *deps)):
        return exe
    temp = exe.with_name(f"{src.stem}-{os.getpid()}{exe.suffix}")
    flags = shlex.split(os.environ.get("CXX", "clang++" if shutil.which("clang++") else "c++"))
    if sys.platform == 'darwin' and shutil.which('xcrun'):
        sdk = os.environ.get('SDKROOT') or subprocess.check_output(['xcrun', '--show-sdk-path'], text=True).strip()
        flags.extend(['-isysroot', sdk])
    flags.extend(['-std=c++17', '-O3', '-ffast-math', str(src), '-o', str(temp)])
    subprocess.run(flags, check=True, env={**os.environ, 'TMPDIR': str(TMP)})
    temp.replace(exe)
    return exe
