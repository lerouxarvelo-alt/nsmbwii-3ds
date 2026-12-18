"""Offline checks. Set the usual NSMBW_*, NSMB2_* input variables first."""
from pathlib import Path
from hashlib import sha256
from struct import unpack_from
from tempfile import TemporaryDirectory
from unittest import TestCase, main

if __package__:
    from . import cloud_assets as assets, cloud_install as install
    from .rider_config import GOLD, OBJECT
else:
    import cloud_assets as assets, cloud_install as install
    from rider_config import GOLD, OBJECT


class CloudTest(TestCase):
    def test_corresponding_lakitu_animations(self):
        blob = (OBJECT / "jugem.arc").read_bytes()
        self.assertEqual(sha256(blob).hexdigest(),
                         "d2ef9409d7d540603462f6629c59617d27946024f41a6681ef181018f517bec0")
        data = assets.load_wii(blob)["g3d/jugem.brres"]
        names = {name for group, name, _ in assets.w.brres(data)
                 if group.startswith(("3DModels", "AnmChr"))}
        self.assertEqual(names, {"jugem", "cloud", "cloud_wait", "cs_wait", "dead",
                                 "throw", "throw_st", "throw_wait", "wait"})
        native = (GOLD / "Model/Enemy/jugem.bcres").read_bytes()
        for name in names:
            self.assertIn(name.encode("ascii") + b"\0", native)

    def test_game_placements(self):
        blocks = assets.placements()
        self.assertEqual([r[0] for r in blocks[:6]], [752, 1584, 2384, 3536, 4288, 5392])
        self.assertEqual([r[2:] for r in blocks[:6]], [(0x14, 0)] * 6)
        self.assertEqual(blocks[6:], [(x, 928, 0x22, 1) for x in (7776, 7880, 7976, 8080)])

    def test_assets_and_patch(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            generated = root / "models"
            source = root / "source"
            source.mkdir()
            for file, marker, _, _ in install.POINTS:
                (source / file).write_text(marker + "\n")
            assets.generate(generated)
            install.apply(source, root / "romfs", generated)
            before = {p.name: p.read_bytes() for p in source.iterdir()}
            install.apply(source, root / "romfs", generated)
            self.assertEqual(before, {p.name: p.read_bytes() for p in source.iterdir()})
            for file, _, line, _ in install.POINTS:
                self.assertEqual((source / file).read_text().count(line), 1)
            for file in install.ITEMS:
                model = (root / "romfs/Model/Item" / file).read_bytes()
                self.assertEqual(model[:4], b"CGFX")
                self.assertEqual(unpack_from("<I", model, 12)[0], len(model))
                self.assertEqual(model[20:24], b"DATA")
                end = 20 + unpack_from("<I", model, 24)[0]
                self.assertEqual(model[end:end+4], b"IMAG")
                self.assertEqual(end + unpack_from("<I", model, end+4)[0], len(model))
            code = (source / "WiiCloudGame.hpp").read_text()
            for addr in install.HOOKS:
                self.assertEqual(code.count("mw_bl(0x%08x)" % addr), 1)

    def test_failed_anchor_does_not_modify_earlier_files(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            for file, marker, _, _ in install.POINTS:
                (root / file).write_text(marker)
            (root / install.POINTS[-1][0]).write_text("unrecognized")
            with self.assertRaises(ValueError):
                install.patch(root)
            for file, marker, _, _ in install.POINTS[:-1]:
                self.assertEqual((root / file).read_text(), marker)


if __name__ == "__main__":
    main()
