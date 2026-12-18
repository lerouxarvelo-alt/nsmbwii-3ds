"""Run the production copy and verification code on a temporary host SD card."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess as sp
from tempfile import TemporaryDirectory
from prepare import FILES, HERE, prepare


def previous_bytes(script):
    """Use a local copy, or the release committed in this project's history."""
    if script:
        data = script.read_bytes()
    else:
        try:
            data = sp.check_output(
                ["git", "show", "233d945aed8e9c386bdd0dcdbef90513ba373d7c:3ds/World1.gm9"],
                cwd=HERE, stderr=sp.DEVNULL, env=dict(os.environ, GIT_NO_LAZY_FETCH="1"))
        except (FileNotFoundError, sp.CalledProcessError):
            print("Skipping upgrade tests. Pass --previous-script with the v0.1.0 World1.gm9.")
            return None
    assert len(data) == 98051 and hashlib.sha256(data).hexdigest() == (
        "2abfacb2bccd2ffa9958ddbb6a397244f76de216b416af97a6b1503e16495852")
    return data


def validate(release, sanitizer=False, previous_script=None):
    with TemporaryDirectory() as tmp:
        base = Path(tmp)
        prepare(release, base)
        sanitize = ["-fsanitize=address,undefined"] if sanitizer else []
        sp.run(["cc", "-Wall", "-Wextra", "-Werror", "-O2", "-DW1_TESTING", *sanitize,
                "-I", str(base), str(HERE/"setup.c"), str(HERE/"host.c"),
                "-o", str(base/"check")], check=True)
        (base/"romfs").rename(base/"romfs:")
        dst = base/"sdmc:"
        dst.mkdir()
        def run(expected, free=512, fault="none"):
            proc = sp.run(["./check", str(free), fault], text=True,
                          capture_output=True, cwd=base)
            if fault == "power-cut":
                assert proc.returncode == 55, proc.stderr
            else:
                assert proc.returncode == 0 and proc.stdout.strip() == expected, (
                    proc.stdout, proc.stderr, expected)
            assert save.read_bytes() == b"do not touch"
            if mod.exists():
                assert list(mod.iterdir()) == [mod/"code.bin"]
                assert (mod/"code.bin").read_bytes() == b"already modded"
            print("OK", expected, fault if fault != "none" else "", flush=True)
        def check_files():
            for f in target:
                assert hashlib.sha256(f.read_bytes()).digest() == hashlib.sha256(
                    (release/f.name).read_bytes()).digest(), f

        save = dst/"NSMB2-WiiSave.dat"
        save.write_bytes(b"do not touch")
        mod = dst/"luma/titles/0004000000137E00"
        mod.mkdir(parents=True)
        (mod/"code.bin").write_bytes(b"already modded")
        run("NO_SPACE 0", 511)
        assert not (dst/"gm9").exists()
        target = [dst/"gm9/in/World1"/name for name in FILES[:-1]]+[dst/"gm9/scripts"/FILES[-1]]
        target[-1].parent.mkdir(parents=True)
        target[-1].write_bytes(b"somebody else's script")
        run("COLLISION 0")
        assert not target[0].exists() and target[-1].read_bytes() == b"somebody else's script"
        target[-1].unlink()
        run("CANCELLED 0", fault="pause")
        assert target[0].exists() and not target[1].exists() and not target[-1].exists()
        assert not list(dst.rglob("*.tmp*"))
        run("Simulated power cut", fault="power-cut")
        assert not target[1].exists() and not target[-1].exists()
        part, = list(dst.rglob("*.tmp*"))
        old_bytes = part.read_bytes()
        run("READY 1")
        check_files()
        assert part.read_bytes() == old_bytes
        times = [f.stat().st_mtime_ns for f in target]
        run("READY 6", 390)
        assert times == [f.stat().st_mtime_ns for f in target]
        assert (mod/"code.bin").read_bytes() == b"already modded"

        script = target[-1]
        current = script.read_bytes()
        for size in {98051, len(current)}:
            unknown = b"?" * size
            script.write_bytes(unknown)
            run("COLLISION 5")
            assert script.read_bytes() == unknown
        old = previous_bytes(previous_script)
        if old is not None:
            assert old != current, "Supply a release with a new World1.gm9 for upgrade testing"
            script.write_bytes(old)
            rom_script = base/"romfs:"/script.name
            parts = target[0].parent
            occupied = parts/"World1-0.1.0.gm9.bak00"
            backup = parts/"World1-0.1.0.gm9.bak01"
            occupied.write_bytes(b"existing backup")
            def unchanged():
                assert occupied.read_bytes() == b"existing backup"
                assert script.read_bytes() == old and not backup.exists()
                assert list(script.parent.iterdir()) == [script]

            run("CANCELLED 5", fault="pause-script")
            unchanged()
            rom_script.write_bytes(bytes([current[0] ^ 1]) + current[1:])
            run("HASH_ERROR 5")
            unchanged()
            rom_script.write_bytes(current)
            run("COLLISION 5", fault="change-script")
            assert script.read_bytes() == b"!" + old[1:] and not backup.exists()
            script.write_bytes(old)
            run("SD_ERROR 5", fault="backup-conflict")
            assert backup.read_bytes() == b"other file" and script.read_bytes() == old
            backup.unlink()
            run("SD_ERROR 5", fault="publish-error")
            unchanged()
            run("SD_ERROR 5", fault="publish-conflict")
            assert script.read_bytes() == b"other file" and backup.read_bytes() == old
            script.unlink()
            backup.rename(script)
            run("READY 5")
            run("READY 6")
            check_files()
            assert list(script.parent.iterdir()) == [script]
            assert occupied.read_bytes() == b"existing backup" and backup.read_bytes() == old
            assert set(parts.glob("*.bak*")) == {occupied, backup}
            print("Verified upgrade, backup conflicts, rollback and retries with the old script")
        assert (mod/"code.bin").read_bytes() == b"already modded"
        mod.rename(dst/"backup")
        target[0].unlink()
        target[-1].unlink()
        with target[2].open("r+b") as f:
            b = f.read(1)[0]
            f.seek(0)
            f.write(bytes([b^1]))
        run("COLLISION 1")
        assert not target[0].exists() and not target[-1].exists()
        for f in target:
            if f.exists():
                f.unlink()
        original = base/"romfs:"/FILES[0]
        with original.open("r+b") as f:
            b = f.read(1)[0]
            f.seek(0)
            f.write(bytes([b^1]))
        run("HASH_ERROR 0")
        assert not target[0].exists() and not target[-1].exists()
        original.write_bytes(b"too short")
        run("PACK_ERROR 0")
        assert not target[0].exists() and not target[-1].exists()
        original.write_bytes((release/FILES[0]).read_bytes())
        run("READY 0")
        check_files()
        print("Verified all six files on a clean run and on resume")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("release", type=Path)
    p.add_argument("--sanitize", action="store_true")
    p.add_argument("--previous-script", type=Path, help="Original v0.1.0 World1.gm9")
    args = p.parse_args()
    validate(args.release.resolve(), args.sanitize, args.previous_script)
