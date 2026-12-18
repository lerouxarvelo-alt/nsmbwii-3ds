"""Exercise importer failure cases and verify the public testing records."""
from collections import Counter
import csv
import hashlib
import itertools
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build
import wii_inputs


def archive(name=b"test", contents=b"abc"):
    # Single synthetic file inside a U8 container, with a deliberately tiny string table.
    header = struct.pack(">4I", 0x55aa382d, 32, 64, 96)
    entries = struct.pack(">6I", 1 << 24, 0, 2, 1, 96, len(contents))
    return (header.ljust(32, b"\0") + entries + b"\0" + name + b"\0").ljust(96, b"\0") + contents


def rows(name):
    with (ROOT / "tests" / name).open(encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


class Inputs(unittest.TestCase):
    def test_u8_reader(self):
        self.assertEqual(wii_inputs.unpack(archive()), {"test": b"abc"})
        for data in [archive()[:-1], archive(b".."), archive(b"../a"), archive(b"a\\b"), b"nope"]:
            with self.assertRaises(ValueError):
                wii_inputs.unpack(data)

    def test_digest_required(self):
        data = b"fixture"
        digest = hashlib.sha256(data).hexdigest()
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            (folder / "item").write_bytes(data)
            self.assertEqual(wii_inputs.read_verified(folder, "item", 7, digest), data)
            for size, sha in [(6, digest), (7, "0"*64)]:
                with self.assertRaises(ValueError):
                    wii_inputs.read_verified(folder, "item", size, sha)

    def test_refuse_missing_or_existing(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)
            out = path / "out"
            def attempt(tool, *args):
                return subprocess.run([sys.executable, "-B", ROOT / "tools" / tool, *args, "--out", out],
                                      capture_output=True, text=True)
            result = attempt("wii_inputs.py", path)
            self.assertIn("Missing", result.stderr)
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(out.exists())
            out.mkdir()
            sentinel = out / "untouched"
            sentinel.write_bytes(b"abc")
            for cmd in [("wii_inputs.py", path), ("build.py", "--input", path)]:
                result = attempt(*cmd)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("Existing files", result.stderr)
                self.assertEqual(list(out.iterdir()), [sentinel])
                self.assertEqual(sentinel.read_bytes(), b"abc")

    def test_wrong_gold_edition(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)
            build.fixture(path)
            dst = path / "output"
            dst.mkdir()
            with self.assertRaisesRegex(SystemExit, "does not match USA Gold"):
                build.verified(path, dst)
            self.assertFalse(list(dst.iterdir()))

    def test_manifests(self):
        wii = json.loads(wii_inputs.MANIFEST.read_text())
        self.assertEqual(len(wii), 8)
        for size, sha in wii.values():
            self.assertGreater(size, 0)
            self.assertRegex(sha, "^[0-9a-f]{64}$")
        gold = build.MANIFEST
        self.assertEqual(set(build.HASHES), {"code.bin", "exheader.bin"})
        self.assertEqual(len(gold), 11)
        bases = {}
        for key, entry in gold.items():
            original = entry.get("original", key)
            self.assertEqual(bases.setdefault(original, entry["base"]), entry["base"])
            for state in ("base", "patched"):
                self.assertRegex(entry[state], "^[0-9a-f]{64}$")
        self.assertEqual(len(bases), 10)


class Records(unittest.TestCase):
    def test_all_ordered_pairs(self):
        switches = rows("Switches-1.1.csv")
        forms = {r["Start"] for r in switches}
        self.assertEqual(len(forms), 10)
        self.assertCountEqual(((r["Start"], r["Requested"]) for r in switches),
                              itertools.permutations(forms, 2))
        for row in switches:
            self.assertEqual(row["Verified both ends"], "Pass")
            self.assertEqual(row["Power ID"], row["Rendered power ID"])
            self.assertEqual(row["Form ID"], row["Rendered form ID"])

    def test_enemy_coverage(self):
        enemies = rows("Playtest.csv")
        self.assertEqual(len({row["Profile ID"] for row in enemies}), 103)
        self.assertEqual(Counter(row["Response group"] for row in enemies),
                         {"Freeze": 58, "Brief": 14, "Cancel": 10, "Immune": 21})


if __name__ == "__main__":
    unittest.main(verbosity=2)
