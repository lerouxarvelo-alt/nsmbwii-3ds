"""Build the World 1 Setup HOME Menu app offline in an empty directory."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess as sp
from prepare import prepare, HERE, VERSION

CIA = f"World1-Setup-{VERSION}.cia"
QR = "World1-FBI-QR.png"
URL = f"https://github.com/lerouxarvelo-alt/nsmbwii-3ds/releases/download/v{VERSION}/{CIA}"
TITLE = 0x000400000E721F00


def verify_header(path):
    """Check both the ticket and the TMD before handing the CIA to FBI."""
    def align(n):
        return (n + 63) & ~63

    def read(f, pos, count, order="little"):
        f.seek(pos)
        data = f.read(count)
        if len(data) != count:
            raise ValueError("Truncated CIA")
        return int.from_bytes(data, order)
    with path.open("rb") as stream:
        ticket = align(read(stream,0,4)) + align(read(stream,8,4))
        tmd = ticket + align(read(stream,12,4))
        ncch = tmd + align(read(stream,16,4))
        for pos in (ticket, tmd):
            if read(stream,pos,4,"big") != 0x10004:
                raise ValueError("Unexpected CIA record type")
        ids = [read(stream,ticket+0x1dc,8,"big"), read(stream,tmd+0x18c,8,"big"),
               read(stream,ncch+0x108,8), read(stream,ncch+0x118,8)]
        if ids != [TITLE]*4 or read(stream,tmd+0x1de,2,"big") != 1:
            raise ValueError("This setup must be a single, standalone homebrew title")


def build(release, out):
    tools = ("cc", "bannertool", "makerom")
    for name in tools:
        if not shutil.which(name):
            raise ValueError("Missing host tool " + name)
    sdk = Path(os.environ["DEVKITPRO"]).resolve()
    arm = Path(os.environ.get("DEVKITARM",sdk/"devkitARM")).resolve()
    gcc = os.environ.get("W1_ARM_CC",str(arm/"bin"/"arm-none-eabi-gcc"))
    if not shutil.which(gcc):
        raise ValueError("Missing ARM compiler")
    if out.exists():
        raise ValueError("Choose a new build folder outside the repository")
    out.mkdir(parents=True)
    prepare(release, out)

    def run(*args):
        sp.run(args, cwd=out, check=True)
    run("cc", "-std=c11", "-O2", "-Wall", "-Wextra", HERE/"art.c", HERE/"ui.c",
        "-lm", "-o", "art")
    run("./art", "--preview")
    run("python3", "-B", HERE/"assets.py", "--preview")
    run("bannertool", "makesmdh", "-s", "World 1 Setup",
        "-l", "NSMB Wii 3DS Edition - SD card setup", "-p", "lerouxarvelo-alt",
        "-i", "icon.png", "-o", "icon.icn")
    run("bannertool", "makebanner", "-i", "banner.png", "-a", "chime.wav", "-o", "banner.bnr")
    run(gcc, "-std=gnu11", "-O2", "-Wall", "-Wextra", "-D__3DS__", "-march=armv6k",
        "-mtune=mpcore", "-mfloat-abi=hard", "-mfpu=vfp", "-mtp=soft",
        "-ffunction-sections", "-fdata-sections", "-specs=3dsx.specs",
        "-I.", "-isystem", sdk/"libctru/include", "-L"+str(sdk/"libctru/lib"),
        HERE/"main.c", HERE/"setup.c", HERE/"ui.c", "-o", "World1.elf",
        "-Wl,--start-group", "-lctru", "-lm", "-lc", "-lsysbase", "-lgcc", "-Wl,--end-group")
    major, minor, micro = VERSION.split(".")
    run("makerom", "-f", "cia", "-target", "t", "-o", CIA, "-elf", "World1.elf",
        "-rsf", HERE/"world1.rsf", "-major", major, "-minor", minor, "-micro", micro,
        "-icon", "icon.icn", "-banner", "banner.bnr")
    verify_header(out/CIA)
    print(hashlib.sha256((out/CIA).read_bytes()).hexdigest(), CIA)
    print("FBI URL", URL)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("release", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    build(args.release.resolve(), args.out.resolve())
