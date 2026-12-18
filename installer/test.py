"""Data-free checks for the World 1 download builder."""
from pathlib import Path
import tempfile
import unittest
import json

from gold import digest
import beat
import world1 as w
from inspect_parts import verify


class Sample:
    def __init__(self, directory):
        self.root = directory
        self.rows = {}
        self.inputs = {}
        self.writer = beat.Parts(directory, "World1-0.1.0", 400)
        for i, name in enumerate(("code.bin", "exheader.bin", "romfs/Layout/WiiBoard.arc",
                                  "romfs/Layout/WiiWorld01.arc", "romfs/Model/Item/WiiYoshi.bcres")):
            src = bytes(range(256)) + bytes([i]) * 128
            dst = src[32:192] + bytes([50 + i]) * 410 + bytes(range(44, 201)) + src[80:190]
            raw, used = beat.bps(src, dst, i < 2)
            self.writer.add(name, raw)
            origin = name if i != 2 else "romfs/Layout/MapSceneTop.arc"
            self.inputs[origin] = src
            self.rows[name] = dict(original=origin, source=digest(src), target=digest(dst),
                                   input=len(src), output=len(dst), source_copied=used)
            path = directory / name
            path.parent.mkdir(exist_ok=True, parents=True)
            path.write_bytes(dst)
        self.writer.flush()
        self.parts = self.writer.files

    def get(self, key):
        return self.inputs[key]

    def read(self):
        return verify(self.parts, self.rows, self, self.root)


class TestInstaller(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.TemporaryDirectory()
        self.addCleanup(self.work.cleanup)
        self.s = Sample(Path(self.work.name))

    def test_round_trip(self):
        self.assertGreater(len(self.s.parts), 1)
        self.assertEqual(set(self.s.read()), {p.name for p in self.s.parts})
        self.assertEqual(len(self.s.rows), 5)

    def test_no_direct_file(self):
        with self.assertRaises(ValueError):
            beat.bps(b"a" * 2048, b"b" * 1024, False)
        with self.assertRaises(ValueError):
            beat.bps(b"abc", b"abc", False)

    def test_bad_part(self):
        part = self.s.parts[-1]
        data = bytearray(part.read_bytes())
        data[16] ^= 1
        part.write_bytes(data)
        with self.assertRaises(ValueError):
            self.s.read()

    def test_bad_gold(self):
        self.s.inputs["code.bin"] = bytes(len(self.s.inputs["code.bin"]))
        with self.assertRaises(ValueError):
            self.s.read()

    def test_missing_part(self):
        self.s.parts.pop()
        with self.assertRaises(ValueError):
            self.s.read()

    def test_renamed_asset(self):
        for path in ("romfs/Layout/WiiBoard.arc", "romfs/Sound/Twin/C01.bcstm", "romfs/Demo/Opening.bin"):
            with self.assertRaises(ValueError):
                w.validate_kind(path, b"RSTM" + bytes(8192))

    def test_unsafe_paths(self):
        for path in ("code.ips", "game.cxi", "romfs/../dump", "/code.bin", "romfs/F01-01.sarc",
                     "romfs/Course/W02-01.sarc", "romfs/Demo/Ending.bin", "romfs/Demo/Map/W2.bin",
                     "romfs/Model/Item/Bad\\name.bcres", "romfs/Sound/Twin/P02.bcstm",
                     "script.gm9", "save.dat", "romfs/Layout/WiiWorld02.arc"):
            self.assertIsNone(w.ALLOWED.fullmatch(path), path)

    def test_unlisted_files_and_symlinks(self):
        files = dict(self.s.rows)
        for stage in (1, 24):
            name = "romfs/Course/W01-%02d.sarc" % stage
            path = self.s.root / name
            path.parent.mkdir(exist_ok=True)
            path.write_bytes(b"fixture")
            files[name] = {"target": digest(b"fixture")}
        manifest = {
            "title": w.TITLE, "format": 1, "enabled": ["world-one"], "debug": False, "slot": None,
            "files": {p[6:]: "map" for p in files if p.startswith("romfs/")},
            "sha256": {p:v["target"] for p,v in files.items()}
        }
        (self.s.root / "build.json").write_text(json.dumps(manifest))
        with self.assertRaises(ValueError):
            w.verify_overlay(self.s.root)
        for part in self.s.parts:
            part.unlink()
        self.assertEqual(manifest["sha256"], w.verify_overlay(self.s.root))
        code = self.s.root / "code.bin"
        code.unlink()
        code.symlink_to("exheader.bin")
        with self.assertRaises(ValueError):
            w.verify_overlay(self.s.root)

    def test_installer_and_store(self):
        script = w.gm9(self.s.rows, self.s.parts).decode("ascii")
        self.assertIn('if exist "$[DEST]"', script)
        self.assertEqual(script.count("mv -n "), 1)
        self.assertEqual(script.count('if not applybpm '), len(self.s.parts))
        self.assertNotIn(".dat", script)
        for line in script.splitlines():
            if line.startswith("rm "):
                self.assertEqual(line, 'rm -o -s "$[WORK]"')
        for item in self.s.rows.values():
            self.assertIn(item["source"].upper(), script)
            self.assertLess(script.index(item["target"].upper()), script.index("mv -n "))
        store = w.us_store(self.s.parts)
        self.assertEqual(store["storeInfo"]["url"], w.STORE)
        entry = store["storeContent"][0]
        actions = entry["Download World 1"]
        self.assertEqual([a["type"] for a in actions[:3]], ["promptMessage", "mkdir", "mkdir"])
        self.assertEqual([a["output"] for a in actions[3:]], entry["info"]["installed_files"])
        self.assertEqual([a["file"] for a in actions[3:]], [w.BASE + p.name for p in self.s.parts] + [w.BASE + w.SCRIPT])


if __name__ == "__main__":
    unittest.main()
