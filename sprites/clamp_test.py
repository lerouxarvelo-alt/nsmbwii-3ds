"""Offline checks using the local course files and the original Wii model."""
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest import TestCase, main
from struct import unpack_from

if __package__:
    from . import clamp_assets as art, clamp_install as installer
else:
    import clamp_assets as art, clamp_install as installer


class ShellfishTests(TestCase):
    def test_sites(self):
        sites = sorted(art.placements())
        self.assertEqual(len(sites), 13)
        self.assertEqual([s[1] for s in sites if s[0] == 0x104 and s[4] == 1], [4704, 5008])
        self.assertEqual([s[1] for s in sites if s[0] == 0x401], [384, 504, 624])
        self.assertEqual(sum(s[3] in (3, 0x13) for s in sites), 6)
        self.assertEqual(sum(s[3] == 0x12 for s in sites), 6)

    def test_assets(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            target = root / "source"
            target.mkdir()
            for name, anchor, _, _ in installer.POINTS:
                (target / name).write_text(anchor + "\n")
            art.generate(root)
            installer.apply(target, root / "romfs", root)
            first = {p: p.read_bytes() for p in target.iterdir()}
            installer.apply(target, root / "romfs", root)
            self.assertEqual(first, {p: p.read_bytes() for p in target.iterdir()})
            self.assertEqual((target / "WiiClampData.hpp").read_text().count("    {{{"), 301)
            for name in installer.ITEMS:
                m = (root / "romfs/Model/Item" / name).read_bytes()
                self.assertEqual(m[:4], b"CGFX")
                self.assertEqual(unpack_from("<I", m, 12)[0], len(m))
                vbytes, rel = unpack_from("<II", m, 0x9E0)
                self.assertEqual(vbytes % 36, 0)
                self.assertLessEqual(0x9E4 + rel + vbytes, len(m))
                self.assertLess(vbytes // 36, 65536)

if __name__ == "__main__":
    main()
