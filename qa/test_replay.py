"""Generated journals only. No console, installed game, or emulator is opened."""
import json
import struct
import tempfile
import unittest
import zlib
from pathlib import Path

from replay import entry_inventory, inspect_save, legacy, resume_clear, sha
from route_fixture import fixture


class PracticeCopies(unittest.TestCase):
    def test_relocate_only_host_paths(self):
        from host.practice import relocate
        data=b"frame\0/a/q01/Azahar/sdmc/file\0/a/q01/azahar/nand/test\0journal"
        expected=data.replace(b"/a/q01",b"/a/q02")
        self.assertEqual(relocate(data,"/a/q01","/a/q02"),expected)

    def test_reject_ambiguous_or_shared_paths(self):
        from host.practice import relocate
        base=b"/a/q01/Azahar/sdmc/file"
        with self.assertRaises(ValueError):
            relocate(base,"/a/q01","/a/longer")
        with self.assertRaises(ValueError):
            relocate(base,"/a/q01","/a/q01")
        for field in (b"", b"/a/q01/unexpected", b"/a/q02/", "/a/q01".encode("utf-16-le")):
            with self.subTest(field=field), self.assertRaises(ValueError):
                relocate(base+field if field else field,"/a/q01","/a/q02")


class Restart(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.game="a"*64
        self.level=dict(id="climb",stage="01-22",enter_with={"costume":3,"item":1})
        self.prior=dict(id="saddle",stage="01-03",fixture="journey",exit=1,
                        expected=dict(picker=False,stars=3))
        data=bytearray(fixture(1,22,False,form=3))
        # Give each of the two banks a different suit and reserve.
        for offset,gear in [(0,(0,3,2,1)),(5480,(3,1,2,1))]:
            data[offset+464:offset+468]=bytes(gear)
            struct.pack_into("<I",data,offset+5476,zlib.crc32(data[offset:offset+5476]))
        self.blob=bytes(data)
        (self.root/"journal.bin").write_bytes(data)
        state=inspect_save(data,"01-03")
        self.proof=dict(status="route cleared",relocated=False,fixture="journey",
                        sample_only=False,game_sha256=self.game,id="saddle",stage="01-03",
                        journal=state,journal_sha256=sha(data),clear_mask=state["mask"],build="b"*64)

    def start(self,**edits):
        proof={**self.proof,**edits}
        (self.root/"receipt.json").write_text(json.dumps(proof))
        return resume_clear(self.root,[self.prior],self.game)

    def test_verified_journal_is_used_as_is(self):
        data,record=self.start()
        self.assertEqual(data,self.blob)
        self.assertEqual(record["journal"],sha(data))
        self.assertEqual(record["id"],self.prior["id"])
        self.assertEqual(record["build"],self.proof["build"])
        self.assertEqual(entry_inventory(data,self.level),
                         dict(costume=3,item=1,ordinary=2,extra=1))
        self.assertEqual((self.root/"journal.bin").read_bytes(),data)
        self.assertEqual(entry_inventory(data[5480:]+data[:5480],self.level)["costume"],3)

    def test_refuse_diagnostic_or_wrong_predecessor(self):
        for bad in (dict(id="alternate"),dict(stage="01-04"),dict(relocated=True),
                    dict(fixture="route"),dict(sample_only=True),dict(status="captured"),
                    dict(game_sha256="c"*64),dict(clear_mask=0),dict(journal={})):
            with self.subTest(bad=bad),self.assertRaises(ValueError):
                self.start(**bad)
        with self.assertRaises(ValueError):
            resume_clear(self.root,[],self.game)

    def test_changed_or_partial_save(self):
        for bad in (self.blob[:-1],self.blob[:200]+b"X"+self.blob[201:]):
            (self.root/"journal.bin").write_bytes(bad)
            with self.assertRaisesRegex(ValueError,"changed"):
                self.start()
            with self.assertRaises(ValueError):
                self.start(journal_sha256=sha(bad))

    def test_previous_inventory_must_match(self):
        for k in ("costume","item","extra","ordinary","unknown"):
            with self.subTest(field=k),self.assertRaises(ValueError):
                entry_inventory(self.blob,{**self.level,"enter_with":{k:8}})
        self.assertEqual(entry_inventory(legacy(1,22,0,2,0,False),
                                          dict(stage="01-22"))["ordinary"],2)
        self.assertEqual(entry_inventory(self.blob,self.level)["item"],1)

    def test_exit_and_items_required(self):
        self.prior["expected"]["picker"]=True
        with self.assertRaisesRegex(ValueError,"picker"):
            self.start()
        self.prior["expected"]["picker"]=False
        self.prior["exit"]=32
        with self.assertRaisesRegex(ValueError,"exit"):
            self.start()


class WorldOneSessions(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.where = self.root / "retry"
        self.where.mkdir()
        self.intro = ("Program ID: 0004000000137E00\n"
                      "0004000000137E00/code.bin overriding built-in ExeFS file\n")
        self.done = "READY 4747 400x480 9.0s\n"

    def run_pair(self, text, host):
        from check_world_one import session
        (self.where/"trace.log").write_text(text)
        (self.where/"stdout.log").write_text(host)
        return session(self.root, "retry")

    def test_memory_error_fails_even_when_fight_finishes(self):
        self.assertEqual(self.run_pair(self.intro, self.done)["ticks"], 4747)
        for issue in ("HW.Memory <Error> UnmappedAccess: unmapped Read32 @ 0x00000008",
                      "Core <Critical> exception", "HW.Memory <Error> Bad access"):
            with self.subTest(issue=issue), self.assertRaisesRegex(ValueError, "memory"):
                self.run_pair(self.intro + issue, self.done)

    def test_compare_controls_across_captures(self):
        from check_world_one import controls
        controls("2RX begin loss 3RX end save road tap 20 25 quit", "5RX pic road tap 20 25")
        for changed in ("5LX", "4RX 1R", "5RX load checkpoint", "5RX recall run"):
            with self.subTest(changed=changed), self.assertRaises(ValueError):
                controls(changed, "5RX")

    def test_stale_wrong_or_incomplete_capture(self):
        for log, output in ((self.intro*2, self.done), (self.intro.splitlines()[0], self.done),
                            (self.intro.replace("137E", "1000"), self.done),
                            (self.intro, self.done.replace("4747","4746")),
                            (self.intro, "load 1\n"+self.done), (self.intro, self.done*2)):
            with self.subTest(log=log, host=output), self.assertRaises(ValueError):
                self.run_pair(log, output)


if __name__=="__main__":
    unittest.main()
