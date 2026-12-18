"""Exercise the player release with synthetic game data. Uses no SD card or console."""
from pathlib import Path
from unittest.mock import patch
import json
import random
import re
import shlex
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import delta
import installer as kit
from ReadPatch import apply, decode


class ScriptFixture:
    """Model only this script's commands in memory. Never run commands on the host."""

    def __init__(self, original, download):
        self.files = {"0:/" + kit.PATCH_PATH: download}
        self.app = kit.GAME_DIR + "/00000001.app"
        self.contents = [kit.GAME_DIR + "/00000000.app", self.app]
        self.sources = original
        self.granted = True
        self.mounted = None
        self.corrupt_output = False
        self.reject_move = False
        self.dest = "0:/" + kit.TITLE_DIR
        self.work = "0:/gm9/out/NSMB2-261216-120000"
        self.messages = []
        self.moves = 0
        self.folders = set()
        self.extractions = 0
        self.env = {"DATESTAMP": "261216", "TIMESTAMP": "120000"}

    def expand(self, value):
        return re.sub(r"\$\[([A-Z0-9]+)\]", lambda m: self.env[m[1]], value)

    def read(self, path):
        if not path.startswith("G:/"):
            return self.files.get(path)
        if self.mounted != self.app:
            return None
        if path == "G:/extheader.bin":
            return self.sources.get("exheader.bin")
        for name, entry in kit.GOLD.items():
            if "original" in entry and path == "G:/romfs/" + entry["original"]:
                return self.sources.get(name)
        return None

    def execute(self, command, *args):
        a, b = (list(args) + [None, None])[:2]
        if command == "not":
            return not self.execute(*args)
        if command == "set":
            self.env[a] = b
        elif command == "echo":
            self.messages.append(a)
        elif command == "ask":
            return self.granted
        elif command == "exist":
            return a in self.files or a in self.folders or any(f.startswith(a + "/") for f in self.files)
        elif command == "isdir":
            return a in self.folders or (a == kit.GAME_DIR and bool(self.contents))
        elif command == "imgmount":
            self.mounted = a
            return a in self.contents
        elif command == "imgumount":
            self.mounted = None
        elif command == "sha":
            contents = self.read(a)
            return contents is not None and kit.sha(contents) == b.lower()
        elif command == "chk":
            return a == b
        elif command == "mkdir":
            assert a == "0:/luma/titles" or a in (self.work+"/input", self.work+"/overlay")
            self.folders.add(a)
        elif command in ("cp", "extrcode"):
            assert b.startswith(self.work + "/input/") and ".." not in b
            if command == "extrcode":
                assert a == self.app
                self.extractions += 1
                contents = self.sources.get("code.bin")
            else:
                assert a.startswith("G:/")
                contents = self.read(a)
            if contents is None:
                return False
            self.files[b] = contents
        elif command == "applybpm":
            assert list(args) == ["0:/" + kit.PATCH_PATH, self.work+"/input", self.work+"/overlay"]
            sources = {k[len(b)+1:]: v for k, v in self.files.items() if k.startswith(b+"/")}
            result = apply(self.files[a], sources)
            if self.corrupt_output:
                result["code.bin"] += b"!"
            for name, out in result.items():
                self.files[args[2] + "/" + name] = out
        elif command == "mv":
            assert args == ("-n", self.work + "/overlay", self.dest)
            assert not self.execute("exist", self.dest)
            if self.reject_move:
                return False
            self.moves += 1
            for k in list(self.files):
                if k.startswith(b + "/"):
                    self.files[self.dest + k[len(b):]] = self.files.pop(k)
        elif command == "rm":
            assert args == ("-o", "-s", self.work)
            self.files = {k: v for k, v in self.files.items() if not k.startswith(self.work + "/")}
            self.folders = {k for k in self.folders if not k.startswith(self.work + "/")}
        else:
            raise AssertionError("Unexpected command " + command)
        return True

    def run(self, data):
        program = [shlex.split(line, comments=True) for line in data.decode("ascii").splitlines()]
        program = [line for line in program if line]
        labels = {line[0][1:]: i for i, line in enumerate(program) if line[0].startswith("@")}
        blocks, ends = [], {}
        for i, line in enumerate(program):
            if line[0] in ("if", "for"):
                blocks.append(i)
            elif line[0] in ("end", "next"):
                start = blocks.pop()
                assert (program[start][0], line[0]) in (("if", "end"), ("for", "next"))
                ends[start] = i
        assert not blocks
        position, remaining = 0, 1200
        while position < len(program):
            remaining -= 1
            assert remaining > 0, "Infinite script loop"
            verb, *params = [self.expand(x) for x in program[position]]
            if verb == "if":
                if not self.execute(*params):
                    position = ends[position]
            elif verb == "goto":
                position = labels[params[0]]
            elif verb == "for":
                assert params == [kit.GAME_DIR, "*.app"]
                entries = iter(self.contents)
                loop = position
                self.env["FORPATH"] = next(entries)
            elif verb == "next":
                entry = next(entries, None)
                if entry:
                    self.env["FORPATH"] = entry
                    position = loop
            elif verb != "end" and not verb.startswith("@"):
                assert self.execute(verb, *params), verb
            position += 1
        assert self.mounted is None
        return self.messages[-1]


class InstallTests(unittest.TestCase):
    def setUp(self):
        self.inputs = {}
        self.outputs = {}
        synthetic = {}
        for name, info in kit.GOLD.items():
            source = ("fixture " + info.get("original", name)).encode() * 10
            dest = b"edit" + source[3:] + name.encode() + bytes(130)
            self.inputs[name], self.outputs[name] = source, dest
            synthetic[name] = dict(info, base=kit.sha(source), patched=kit.sha(dest))
        self.patch = delta.bpm((k, self.inputs[k], self.outputs[k]) for k in synthetic)
        with patch.dict(kit.GOLD, synthetic, clear=True):
            self.script = kit.script(kit.sha(self.patch))
        self.sd = ScriptFixture(self.inputs, self.patch)

    def test_fresh_and_installed(self):
        self.assertIn("installed!", self.sd.run(self.script))
        actual = {self.sd.dest + "/" + n: value for n, value in self.outputs.items()}
        actual["0:/" + kit.PATCH_PATH] = self.patch
        self.assertEqual(actual, self.sd.files)
        self.assertIn("already installed", self.sd.run(self.script))
        self.assertEqual(self.sd.moves, 1)
        self.assertEqual(actual, self.sd.files)

    def test_other_mod_and_saves_are_untouched(self):
        self.sd.files[self.sd.dest+"/romfs/Other.arc"] = b"prior"
        self.sd.files["A:/title/00040000/00137E00/data/00000001.sav"] = b"save"
        before = self.sd.files.copy()
        self.assertIn("No files replaced", self.sd.run(self.script))
        self.assertEqual(before, self.sd.files)

    def test_missing_game_or_wrong_revision(self):
        self.sd.contents = []
        self.assertIn("not found", self.sd.run(self.script))
        self.sd.contents = [self.sd.app]
        self.inputs["exheader.bin"] = b"wrong"
        self.assertIn("not found", self.sd.run(self.script))
        self.assertEqual((self.sd.extractions, self.sd.moves), (0, 0))

    def test_cancel_and_damaged_download(self):
        self.sd.granted = False
        self.sd.messages.append("cancelled")
        self.assertEqual("cancelled", self.sd.run(self.script))
        self.sd.granted = True
        self.sd.files["0:/" + kit.PATCH_PATH] = self.patch[:-1]
        self.assertIn("damaged patch", self.sd.run(self.script))
        self.assertEqual((self.sd.extractions, self.sd.moves), (0, 0))

    def test_bad_inputs_and_bad_output_never_activated(self):
        for name in ("code.bin", "romfs/Effect/Common_Ctr.ptcl", "romfs/Sound/BigRedSound.bcsar"):
            saved = self.inputs[name]
            self.inputs[name] = b"changed"
            self.assertIn("Could not verify", self.sd.run(self.script))
            self.inputs[name] = saved
        self.sd.corrupt_output = True
        self.assertIn("failed", self.sd.run(self.script))
        self.sd.corrupt_output = False
        self.sd.reject_move = True
        self.assertIn("Could not activate", self.sd.run(self.script))
        self.assertFalse(self.sd.moves)
        self.assertEqual(len(self.sd.files), 1)

    def test_store_script_and_destinations(self):
        store = json.loads((ROOT/"3ds/NSMB2.unistore").read_text())
        self.assertEqual(store, kit.store())
        steps = store["storeContent"][0]["Download 3DS patch"]
        downloads = [s for s in steps if s["type"] == "downloadFile"]
        self.assertEqual([d["output"] for d in downloads],
                         ["sdmc:/" + kit.PATCH_PATH, "sdmc:/" + kit.SCRIPT_PATH])
        data = (ROOT/"3ds"/kit.SCRIPT).read_bytes()
        digest = re.search(rb'if not sha "\$\[PATCH\]" ([0-9A-F]{64})', data)[1].decode()
        self.assertEqual(data, kit.script(digest))

    def test_existing_work_and_title_parent(self):
        self.sd.files[self.sd.work + "/input/file.txt"] = b"private"
        before = self.sd.files.copy()
        self.assertIn("Temporary folder already exists", self.sd.run(self.script))
        self.assertEqual(before, self.sd.files)
        del self.sd.files[self.sd.work + "/input/file.txt"]
        self.sd.folders.add("0:/luma/titles")
        self.assertIn("installed!", self.sd.run(self.script))
        self.assertEqual(self.sd.moves, 1)

    def test_scanned_store(self):
        # A new image or URL needs a fresh independent camera/decoder check.
        verified = {
            "91cd544dbec14f3b21af7d614789f4b06fbd81039391d78ea2bf9d20d3ff24b4":
            "https://raw.githubusercontent.com/lerouxarvelo-alt/nsmb2-wii-powerups/main/3ds/NSMB2.unistore"
        }
        qr = (ROOT / "3ds/NSMB2-QR.svg").read_bytes()
        self.assertEqual(verified.get(kit.sha(qr)), kit.STORE_URL)
        self.assertEqual(kit.store()["storeInfo"]["url"], kit.STORE_URL)

    def test_delta_round_trip(self):
        rng = random.Random(137)
        for n in (1, 8, 64, 127, 128, 512, 16384, 90000):
            src = rng.randbytes(n)
            dst = src[n//2:] + bytes(400) + b"new" + src[:n//2] + rng.randbytes(n//3)
            encoded = delta.bps(src, dst)
            self.assertEqual(decode(encoded, src), dst)
            with self.assertRaises(ValueError):
                decode(encoded[:-1], src)
            with self.assertRaises(ValueError):
                decode(encoded, src + b"x")
        for bad in ("../code.bin", "/code", "D:/file", "foo\\..\\code", "a//b"):
            with self.assertRaises(ValueError):
                delta.bpm([(bad, b"a", b"b")])

    def test_reject_invalid_beat_files(self):
        with self.assertRaises(ValueError):
            apply(self.patch[:-1], self.inputs)
        with self.assertRaises(ValueError):
            apply(self.patch, {"code.bin": self.inputs["code.bin"]})


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run without -O")
    unittest.main(verbosity=2)
