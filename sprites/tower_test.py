"""Host checks for the t356 mesh compiler and common ObjPol renderer."""
from pathlib import Path
from struct import unpack_from
from tempfile import TemporaryDirectory
from unittest import TestCase, main

if __package__:
    from . import tower_assets as tower
    from . import pipe_install
else:
    import tower_assets as tower
    import pipe_install


class GridTest(TestCase):
    def test_inset_spacing(self):
        for width in range(2, 17):
            for height in range(2, 17):
                grid = list(tower.layout(width, height))
                faces = [entry for entry in grid if entry[0] != 'M4']
                self.assertEqual(sum(sx*sy for _, _, _, sx, sy in faces), width*height)
                holes = [(x, -y) for s, x, y, _, _ in grid if s == 'M4']
                self.assertEqual(len(holes), (width+1)//3 * (height//2))
                for axis, size, step in ((0, width, 48), (1, height, 32)):
                    centers = sorted({xy[axis] for xy in holes})
                    self.assertEqual(centers[0]+centers[-1], size*16)
                    self.assertTrue(all(b-a == step for a, b in zip(centers, centers[1:])))
        self.assertEqual([(x, y) for s, x, y, _, _ in tower.layout(4, 16)
                          if s == 'M4'], [(32, -16-j*32) for j in range(8)])

    def test_dispatch(self):
        raw = ('#include "WiiTerrain.hpp"\n'
               'nativeBud.clear();\n'
               'ResourceMgr::loadCourseMergedModelResources();\n'
               'if(draw) { draw->~SimpleRenderer(); }\n')
        installed = pipe_install.patch(raw)
        self.assertEqual(installed, pipe_install.patch(installed))
        self.assertEqual(installed.count('#include "ObjPolDraw.hpp"'), 1)
        self.assertIn('ObjPolDraw.hpp', pipe_install.HEADERS)
        self.assertLess(installed.index('WiiPipeGame.hpp'), installed.index('ObjPolDraw.hpp'))

    def test_private_placements_and_models(self):
        placements = list(tower.sites())
        self.assertEqual(len(placements), 23)
        self.assertEqual(len(set(site[:4] for site in placements)), 23)
        sizes = sorted(set(site[4:] for site in placements))
        self.assertEqual(len(sizes), 11)
        atlas, pieces = tower.parts()
        with TemporaryDirectory() as scratch:
            models = tower.generate(Path(scratch))
            self.assertEqual(len(models), len(sizes))
            for shape, key in zip(sizes, models):
                width, height = shape
                vertices, triangles = tower.assemble(pieces, width, height)
                self.assertTrue(all(0 <= p[0] <= width*16 and -height*16 <= p[1] <= 0
                                    for p, _, _, _ in vertices))
                self.assertTrue(all(0 <= i < len(vertices) for f in triangles for i in f))
                data = (Path(scratch) / (key + '.bcres')).read_bytes()
                self.assertEqual(data[:4], b'CGFX')
                self.assertEqual(unpack_from('<I', data, 12)[0], len(data))
                self.assertEqual(unpack_from('<I', data, 0x9a8)[0], 6*len(triangles))
                self.assertEqual(unpack_from('<I', data, 0x9e0)[0], 36*len(vertices))
                self.assertNotIn(b'CANM', data[:0x4b80])
        vertices, triangles = tower.assemble(pieces, 4, 16)
        # The two front-facing M2 triangles must face the Gold camera.
        center = [f for f in triangles if all(vertices[i][0][2] == 1.25 for i in f)]
        self.assertEqual(len(center), 2)
        for f in center:
            a, b, c = (vertices[i][0] for i in f)
            self.assertGreater((b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]), 0)


if __name__ == '__main__':
    main()
