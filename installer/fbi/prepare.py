"""Package one pinned World 1 patch and its GodMode9 script."""
from hashlib import sha256
from pathlib import Path
import argparse
import shutil

HERE = Path(__file__).resolve().parent
VERSION = "0.1.2"
FILES = [f"World1-{VERSION}.bpm", "World1.gm9"]
MAX_PATCH = 180 * 1024 * 1024


def check(condition, what):
    if not condition:
        raise ValueError(what)


def file_digest(path):
    state = sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            state.update(chunk)
    return state.hexdigest()


def prepare(release, out):
    rows = [line.split("  ") for line in (HERE / "files.sha256").read_text().splitlines()]
    check([name for _, name in rows] == FILES, "Unexpected file list or order")
    root = out / "romfs"
    check(not root.is_symlink() and not root.exists(), "Use a fresh build folder")
    root.mkdir(parents=True)
    manifest = ["static const Entry entries[] = {"]
    for digest, name in rows:
        src = release / name
        check(src.is_file() and not src.is_symlink(), "Need " + name)
        if name == FILES[0]:
            check(0 < src.stat().st_size <= MAX_PATCH, "Patch must be 1 byte to 180 MiB")
        target = root / name
        shutil.copyfile(src, target)
        check(file_digest(target) == digest, "Digest mismatch for " + name)
        folder = "SCRIPTS" if name == FILES[-1] else "PARTS"
        manifest.append(f'    {{"{name}", {folder} "{name}", {target.stat().st_size}U, "{digest}"}},')
    check(sorted(p.name for p in root.iterdir()) == FILES, "Unexpected RomFS content")
    (out / "payload.h").write_text("\n".join(manifest) + "\n};\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("release", type=Path)
    parser.add_argument("build", type=Path)
    args = parser.parse_args()
    prepare(args.release, args.build)
