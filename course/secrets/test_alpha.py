"""Synthetic asset tests, requiring no game files."""
import unittest
from struct import pack

if __package__:
    from . import alpha
else:
    import alpha


class ForegroundTests(unittest.TestCase):
    def setUp(self):
        self.atlas = bytearray(512 * 512)
        self.flags = bytearray(441 * 8)
        self.fixture = bytes(range(8))
        for offset in alpha._cell(alpha.FILL):
            self.atlas[offset:offset + 16] = b"\xff" * 8 + self.fixture

    def install(self, obj=b""):
        return alpha.install(self.atlas, self.flags, obj, "Pa1_chika", self.texture)

    @staticmethod
    def texture(name):
        if name != "Pa0_jyotyu_chika":
            raise ValueError("Wrong source palette")
        page = bytearray(512 * 512)
        for cell in range(256):
            for offset in alpha._cell(cell):
                page[offset:offset + 16] = bytes([cell]) * 16
        return page

    def test_guarded_ranges(self):
        self.assertEqual(alpha.PIPES + len(alpha.PIPE_CELLS), alpha.SHADOW)
        self.assertEqual(len(set(alpha.PIPE_CELLS)), 28)
        for cell in (379, 406, 407, 436, 440):
            saved = bytes(self.atlas)
            with self.assertRaises(ValueError):
                self.install(pack("<BHB", 0, cell + 512, 255))
            self.flags[cell * 8] = 1
            with self.assertRaises(ValueError):
                self.install()
            self.flags[cell * 8] = 0
            self.assertEqual(self.atlas, saved)
        self.atlas[next(alpha._cell(alpha.PIPES))] = 255
        with self.assertRaises(ValueError):
            self.install()

    def test_fade_and_pipe_samples(self):
        self.install(pack("<BHB", 1, 378 + 512, 255))
        for i, source in enumerate(alpha.PIPE_CELLS):
            for offset in alpha._cell(alpha.PIPES + i):
                self.assertEqual(self.atlas[offset:offset + 16], bytes([source]) * 16)
        for i in range(4):
            for off in alpha._cell(alpha.FADE + i):
                self.assertEqual(self.atlas[off:off + 8], bytes([(i + 1) * 51]) * 8)
                self.assertEqual(self.atlas[off + 8:off + 16], self.fixture)
        self.assertEqual(alpha._samples(self.atlas, alpha.FILL), [4] * 64)
        self.assertEqual(alpha._samples(self.atlas, 19), [0] * 64)

    def test_soil_uses_each_original_cell(self):
        used = {k for x in alpha.SOIL_RUNS[1:] for k in range(x, x + 4)}
        self.assertEqual(len(used), 20)
        self.assertTrue(used.isdisjoint(range(328, 336)))
        self.assertTrue(used.isdisjoint(range(alpha.PIPES, alpha.END)))
        for variant in range(6):
            for j, pos in enumerate(alpha._cell(alpha.FILL + variant)):
                self.atlas[pos:pos+16] = bytes.fromhex("1032547698badcfe") + bytes([variant, j])*4
        original = bytes(self.atlas)
        alpha.install(self.atlas, self.flags, b"", varied=True)
        for v, first in enumerate(alpha.SOIL_RUNS):
            for weight in range(1, 5):
                for dst, src in zip(alpha._cell(first+weight-1), alpha._cell(alpha.FILL+v)):
                    color = original[src+8:src+16]
                    self.assertEqual(self.atlas[dst+8:dst+16], color)
                    n = int.from_bytes(self.atlas[dst:dst+8], "little")
                    for k in range(16):
                        self.assertEqual(n >> (4*k) & 15, round(k * weight / 5))
        for cell in set(range(alpha.PIPES)) - used:
            for off in alpha._cell(cell):
                self.assertEqual(self.atlas[off:off+16], original[off:off+16])

    def test_varied_cells_fail_before_writes(self):
        for first in alpha.SOIL_RUNS[1:]:
            for k in range(first, first+4):
                for channel in ("alpha", "rgb", "collision", "object"):
                    atlas, flags, obj = self.atlas[:], self.flags[:], b""
                    if channel in ("alpha", "rgb"):
                        atlas[next(alpha._cell(k)) + (8 if channel == "rgb" else 0)] = 1
                    elif channel == "collision":
                        flags[8*k+7] = 1
                    else:
                        obj = pack("<BHB", 0, 512+k, 255)
                    before = bytes(atlas)
                    with self.assertRaisesRegex(ValueError, str(k)):
                        alpha.install(atlas, flags, obj, "Pa1_chika", self.texture, varied=True)
                    self.assertEqual(before, atlas)

    def test_reef_pipe_samples(self):
        def sea(name):
            self.assertEqual(name, "Pa0_jyotyu")
            return self.texture("Pa0_jyotyu_chika")
        alpha.install(self.atlas, self.flags, b"", "Pa1_suichu", sea)
        self.assertEqual(len(set(alpha.REEF_CELLS)), 28)
        self.assertEqual(set(alpha.REEF_CELLS)-set(alpha.PIPE_CELLS),
                         {106,107,108,109,110,122,123,124,125,126,138,139})
        for i, source in enumerate(alpha.REEF_CELLS):
            for offset in alpha._cell(alpha.PIPES + i):
                self.assertEqual(self.atlas[offset:offset + 16], bytes([source]) * 16)

    def test_plain_course(self):
        alpha.install(self.atlas, self.flags, b"", "Pa1_elsewhere", self.texture)
        for i in range(alpha.PIPES, alpha.SHADOW):
            for off in alpha._cell(i):
                self.assertEqual(self.atlas[off:off + 16], bytes(16))


if __name__ == "__main__":
    unittest.main()
