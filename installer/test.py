"""Data-free checks for the World 1 download builder."""
from pathlib import Path
import tempfile
import unittest
import json
import re
from zipfile import ZipFile

from gold import digest
import beat
import world1 as w
from inspect_parts import apply_file, verify


class Sample:
    def __init__(self, directory):
        self.root = directory
        self.rows = {}
        self.inputs = {}
        self.writer = beat.Patch()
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
        self.parts = [directory / w.PATCH_NAME]
        self.writer.write(self.parts[0])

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
        self.assertEqual(len(self.s.parts), 1)
        self.assertEqual(set(self.s.read()), {p.name for p in self.s.parts})
        self.assertEqual(len(self.s.rows), 5)

    def test_no_automatic_split(self):
        writer = beat.Patch(limit=30)
        with self.assertRaisesRegex(ValueError, "Single BPM"):
            writer.add("romfs/small", b"x" * 31)
        self.assertFalse(writer.dirs)
        with self.assertRaises(ValueError):
            writer.write(self.s.root / "empty.bpm")
        for parts in ([], self.s.parts * 2, [Path("Other.bpm")]):
            with self.assertRaises(ValueError):
                w.us_store(parts)
            with self.assertRaises(ValueError):
                w.gm9(self.s.rows, parts)

    def test_repeated_padding_and_periodic_data(self):
        # The first matching zero run is a poor anchor. A long run and a
        # short repeating seed should each need only a few operations.
        src = b"x" + bytes(32) + b"a" + bytes(4096) + b"z"
        for dst in (bytes(32768), bytes(2048) + b"x" + bytes(20480)):
            raw, used = beat.bps(src, dst, False)
            self.assertLess(len(raw), 80)
            expect = dict(source=digest(src), target=digest(dst), output=len(dst), source_copied=used)
            self.assertEqual(apply_file(raw, src, expect), dst)
        for native in (False, True):
            src = bytes(range(64)) + b"Z" * 12
            dst = bytes(range(64)) * 130 + b"end"
            raw, used = beat.bps(src, dst, native)
            self.assertLess(len(raw), 80)
            expect = dict(source=digest(src), target=digest(dst), output=len(dst), source_copied=used)
            self.assertEqual(apply_file(raw, src, expect), dst)

    def test_one_download(self):
        script = self.s.root / w.SCRIPT
        script.write_bytes(w.gm9(self.s.rows, self.s.parts))
        archive = self.s.root / w.ZIP
        w.manual(archive, self.s.parts, script)
        store = w.us_store(self.s.parts)
        [entry] = store["storeContent"]
        self.assertEqual(set(entry), {"info", "Download World 1"})
        fetch, extract, remove = entry["Download World 1"]
        self.assertEqual([x["type"] for x in (fetch, extract, remove)],
                         ["downloadFile", "extractFile", "deleteFile"])
        self.assertEqual(fetch["file"], w.BASE + archive.name)
        self.assertTrue(fetch["output"].endswith(".uu-tmp.zip"))
        self.assertEqual(fetch["output"], extract["file"])
        self.assertEqual(remove["file"], fetch["output"])
        pattern = re.compile(extract["input"])
        # Universal-Updater appends the unmatched suffix to the output.
        actual = {}
        with ZipFile(archive) as z:
            for name in z.namelist():
                match = pattern.search(name)
                if match:
                    actual[extract["output"] + name[match.end():]] = z.read(name)
        targets = ["sdmc:/" + w.PATCH_DIR + w.PATCH_NAME, "sdmc:/" + w.SCRIPT_SD]
        self.assertEqual(list(actual), targets)
        self.assertEqual(actual[targets[0]], self.s.parts[0].read_bytes())
        self.assertEqual(actual[targets[1]], script.read_bytes())
        self.assertEqual(entry["info"]["installed_files"], targets[:1])
        for bad in ("../" + w.SCRIPT_SD, w.SCRIPT_SD + ".old", "gm9/../boot.firm", "gm9/scripts/World1xgm9",
                    "/gm9/scripts/World1.gm9", "gm9/in/World1/unknown.bpm", "gm9/scripts/Other.gm9"):
            self.assertIsNone(pattern.search(bad), bad)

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
        self.assertEqual(script.count("mv -n -k "), 3)
        self.assertIn('set OLD "0:/gm9/out/Gold-backup-$[STAMP]"', script)
        self.assertIn('set WORK "0:/gm9/out/World1-$[STAMP]"', script)
        self.assertEqual(script.count("$[TIMESTAMP]"), 1)
        self.assertIn("Back up the current Gold mod", script)
        self.assertNotIn("Back it up and move it aside", script)
        self.assertNotIn("ftp", script.lower())
        backup = script.index('mv -n -k "$[DEST]" "$[OLD]"')
        switch = script.index('mv -n -k "$[NEW]" "$[DEST]"')
        restore = script.index('mv -n -k "$[OLD]" "$[DEST]"')
        self.assertLess(script.index("if not ask"), backup)
        self.assertLess(script.rindex("if not sha"), backup)
        self.assertLess(backup, switch)
        self.assertLess(switch, restore)
        self.assertIn('if exist "$[DEST]"', script[backup:switch])
        self.assertIn('if not isdir "$[OLD]"', script[backup:switch])
        self.assertIn('if exist "$[DEST]"', script[script.index("@undo"):restore])
        self.assertIn('if exist "$[OLD]"', script[restore:])
        self.assertNotIn('rm ', script[script.index("@recovery"):script.index("@occupied")])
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
        self.assertEqual(store["storeInfo"]["revision"], 3)
        self.assertIn("HOME > Scripts > World1", entry["info"]["preinstall_message"])
        self.assertEqual(script.count("applybpm "), 1)
        self.assertIn("Offline install", script)
        self.assertTrue(all(line.count('"') % 2 == 0 for line in script.splitlines() if not line.startswith("#")))

    def test_live_store_has_no_queue_prompts(self):
        pairs = (w.HERE/"fbi"/"files.sha256").read_text().splitlines()
        names = [Path(line.split()[1]) for line in pairs]
        self.assertEqual(names[-1].name, w.SCRIPT)
        live = json.loads((w.HERE.parent/"3ds"/"World1.unistore").read_text())
        self.assertEqual(w.us_store(names[:-1]), live)
        message = live["storeContent"][0]["info"]["preinstall_message"]
        self.assertIn("No HOME icon", message)
        self.assertEqual(names[:-1], [Path(w.PATCH_NAME)])
        self.assertEqual(w.digest((w.HERE.parent/"3ds"/w.SCRIPT).read_bytes()), pairs[-1].split()[0])
        self.assertLessEqual(max(map(len, message.splitlines())), 35)


if __name__ == "__main__":
    unittest.main()
