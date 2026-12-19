"""Exercise the SD copy, continuous progress and both legacy script upgrades."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess as sp
from tempfile import TemporaryDirectory
from prepare import FILES, HERE, MAX_PATCH, file_digest, prepare


PREVIOUS = {
    "0.1.0": (98051, "2abfacb2bccd2ffa9958ddbb6a397244f76de216b416af97a6b1503e16495852",
              "233d945aed8e9c386bdd0dcdbef90513ba373d7c"),
    "0.1.1": (99753, "e57d28a62f3b94d3578393160e18100163ccf30af7abcd252f51bbe25a63441d",
              "v0.1.1"),
}


def previous_bytes(scripts):
    """Identify supplied originals by digest, then try offline Git history."""
    found = {}
    for path in scripts:
        data = path.read_bytes()
        for version, (size, sha, _) in PREVIOUS.items():
            if len(data) == size and hashlib.sha256(data).hexdigest() == sha:
                found[version] = data
                break
        else:
            raise ValueError("Unknown previous script " + str(path))
    for version, (size, sha, ref) in PREVIOUS.items():
        if version in found:
            continue
        try:
            data = sp.check_output(
                ["git", "show", ref + ":3ds/World1.gm9"], cwd=HERE,
                stderr=sp.DEVNULL, env=dict(os.environ, GIT_NO_LAZY_FETCH="1"))
        except (FileNotFoundError, sp.CalledProcessError):
            print("Skipping v" + version + " upgrade. Pass --previous-script with its World1.gm9.")
            continue
        assert len(data) == size and hashlib.sha256(data).hexdigest() == sha
        found[version] = data
    return found


def flip_byte(path):
    with path.open("r+b") as f:
        first = f.read(1)[0]
        f.seek(0)
        f.write(bytes([first ^ 1]))


def validate(release, sanitizer=False, previous_scripts=()):
    originals = previous_bytes(previous_scripts)
    with TemporaryDirectory() as tmp:
        base = Path(tmp)
        # Reject an oversized patch before copying even a single byte.
        huge = base/"oversize"
        huge.mkdir()
        with (huge/FILES[0]).open("wb") as f:
            f.truncate(MAX_PATCH + 1)
        try:
            prepare(huge, base/"oversize-build")
        except ValueError as exc:
            assert "180 MiB" in str(exc)
        else:
            raise AssertionError("Oversized patch accepted")
        assert not (base/"oversize-build/romfs"/FILES[0]).exists()

        prepare(release, base)
        assert sorted(p.name for p in (base/"romfs").iterdir()) == ["World1-0.1.2.bpm", "World1.gm9"]
        sanitize = ["-fsanitize=address,undefined"] if sanitizer else []
        sp.run(["cc", "-Wall", "-Wextra", "-Werror", "-O2", "-DW1_TESTING", *sanitize,
                "-I", str(base), str(HERE/"setup.c"), str(HERE/"host.c"),
                "-o", str(base/"check")], check=True)
        rom = base/"romfs:"
        (base/"romfs").rename(rom)
        dst = base/"sdmc:"
        dst.mkdir()
        parts = dst/"gm9/in/World1"
        patch = parts/FILES[0]
        script = dst/"gm9/scripts"/FILES[1]
        save = dst/"NSMB2-WiiSave.dat"
        save.write_bytes(b"do not touch")
        mod = dst/"luma/titles/0004000000137E00"
        mod.mkdir(parents=True)
        (mod/"code.bin").write_bytes(b"already modded")
        old_patch = parts/"World1-0.1.0-01.bpm"
        digests = {p: file_digest(release/p.name) for p in (patch, script)}

        def run(expected, free=512, fault="none"):
            proc = sp.run(["./check", str(free), fault], text=True,
                          capture_output=True, cwd=base)
            if fault == "power-cut":
                assert proc.returncode == 55, proc.stderr
            else:
                assert proc.returncode == 0 and proc.stdout.strip() == expected, (
                    proc.stdout, proc.stderr, expected)
            assert save.read_bytes() == b"do not touch"
            assert list(mod.iterdir()) == [mod/"code.bin"]
            assert (mod/"code.bin").read_bytes() == b"already modded"
            print("OK", expected, fault if fault != "none" else "", flush=True)

        def check_files():
            for path, sha in digests.items():
                assert file_digest(path) == sha, path

        run("NO_SPACE 0", 511)
        assert not (dst/"gm9").exists()
        script.parent.mkdir(parents=True)
        script.write_bytes(b"somebody else's script")
        run("COLLISION 0")
        assert not patch.exists() and script.read_bytes() == b"somebody else's script"
        script.unlink()
        run("CANCELLED 0", fault="pause")
        assert not patch.exists() and not script.exists() and not list(dst.rglob("*.tmp*"))
        run("Simulated power cut", fault="power-cut")
        assert not patch.exists() and not script.exists()
        partial, = list(dst.rglob("*.tmp*"))
        before = partial.read_bytes()
        run("CANCELLED 0", fault="pause-script")
        assert file_digest(patch) == digests[patch] and not script.exists()
        run("READY 1")
        check_files()
        assert partial.read_bytes() == before
        partial.unlink()
        assert {p for p in (dst/"gm9").rglob("*") if p.is_file()} == {patch, script}
        times = [p.stat().st_mtime_ns for p in (patch, script)]
        credit = (patch.stat().st_size + script.stat().st_size) // (1024 * 1024)
        run("READY 2", 512-credit)
        assert times == [p.stat().st_mtime_ns for p in (patch, script)]

        current = script.read_bytes()
        old_patch.write_bytes(b"older release")
        for size in {len(current), *(entry[0] for entry in PREVIOUS.values())}:
            unknown = b"?" * size
            script.write_bytes(unknown)
            run("COLLISION 1")
            assert script.read_bytes() == unknown
        expected_backups = set()
        for version, old in originals.items():
            assert old != current
            script.write_bytes(old)
            occupied = parts/f"World1-{version}.gm9.bak00"
            backup = parts/f"World1-{version}.gm9.bak01"
            occupied.write_bytes(b"existing backup")

            def unchanged():
                assert occupied.read_bytes() == b"existing backup"
                assert script.read_bytes() == old and not backup.exists()
                assert list(script.parent.iterdir()) == [script]

            run("CANCELLED 1", fault="pause-script")
            unchanged()
            flip_byte(rom/script.name)
            run("HASH_ERROR 1")
            unchanged()
            (rom/script.name).write_bytes(current)
            run("COLLISION 1", fault="change-script")
            assert script.read_bytes() == b"!" + old[1:] and not backup.exists()
            script.write_bytes(old)
            run("SD_ERROR 1", fault="backup-conflict")
            assert backup.read_bytes() == b"other file" and script.read_bytes() == old
            backup.unlink()
            run("SD_ERROR 1", fault="publish-error")
            unchanged()
            run("SD_ERROR 1", fault="publish-conflict")
            assert script.read_bytes() == b"other file" and backup.read_bytes() == old
            script.unlink()
            backup.rename(script)
            # An upgrade from an older release will usually need the new BPM.
            patch.unlink()
            run("READY 0")
            run("READY 2")
            check_files()
            assert list(script.parent.iterdir()) == [script]
            assert occupied.read_bytes() == b"existing backup" and backup.read_bytes() == old
            expected_backups.update((occupied, backup))
            assert set(parts.glob("*.bak*")) == expected_backups
            print("Verified upgrade, rollback and retry from v" + version)
        assert old_patch.read_bytes() == b"older release"

        script.unlink()
        flip_byte(patch)
        altered = file_digest(patch)
        run("COLLISION 0")
        assert file_digest(patch) == altered and not script.exists()
        patch.unlink()
        original = rom/patch.name
        flip_byte(original)
        run("HASH_ERROR 0")
        assert not patch.exists() and not script.exists()
        original.write_bytes(b"")
        run("PACK_ERROR 0")
        assert not patch.exists() and not script.exists()
        shutil.copyfile(release/patch.name, original)
        run("READY 0")
        check_files()
        patch.unlink()
        run("READY 1")
        check_files()
        print("Verified one patch, one script and nondecreasing progress across both passes")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("release", type=Path)
    p.add_argument("--sanitize", action="store_true")
    p.add_argument("--previous-script", type=Path, action="append", default=[],
                   help="Original World1.gm9. Repeat to test both v0.1.0 and v0.1.1.")
    args = p.parse_args()
    validate(args.release.resolve(), args.sanitize, args.previous_script)
