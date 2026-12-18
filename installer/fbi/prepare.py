"""Collect only the six pinned public inputs and generate the app's manifest."""
from hashlib import sha256
from pathlib import Path
import argparse
import shutil

HERE = Path(__file__).resolve().parent
FILES = [f"World1-0.1.0-{n:02d}.bpm" for n in range(1, 6)] + ["World1.gm9"]


def check(condition, what):
    if not condition:
        raise ValueError(what)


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
        target = root / name
        shutil.copyfile(src, target)
        check(sha256(target.read_bytes()).hexdigest() == digest, "Digest mismatch for " + name)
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
