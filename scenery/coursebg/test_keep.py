"""Use the user-supplied Wii and Gold files to check the 1-Tower projection."""
from struct import unpack_from

from backdrops import ROMFS, pages
from keep import build, streams


def verify():
    donor = (ROMFS / 'Model/Distant_View/dv_Toride.bcres').read_bytes()
    path = build()
    scene = path.read_bytes()
    assert path.name == 'dv_WStone.bcres'
    assert len(donor) == len(scene)
    assert scene.count(b'dv_WStone\0') == 1
    assert pages(donor) == pages(scene)
    changed = set()
    for label, page in pages(donor).items():
        part = slice(page.offset, page.offset + page.size)
        if donor[part] != scene[part]:
            assert any(scene[part])
            changed.add(label)
    expected = {'dv_Toride_' + page + suffix
                for page in ('Piller1', 'Piller2', 'Backwall')
                for suffix in ('', 'Volume3D')}
    assert changed == expected | {'dv_Toride_Light01'}
    lights, columns, ledges, wall = streams(scene)
    assert len(lights) == 4 * 60 and len(columns) == 18 * 60
    centers = []
    for n in range(60):
        lo = unpack_from('<2f', scene, lights[4*n])
        hi = unpack_from('<2f', scene, lights[4*n+3])
        cx, cy = tuple((a+b)/2 for a, b in zip(lo, hi))
        pillar, = unpack_from('<f', scene, columns[18*n])
        assert abs(pillar-cx) < .01
        centers.append((cx, cy))
    assert abs(centers[0][0] - centers[2][0] - 360) < .2
    assert abs(centers[12][1] - centers[0][1] - 499) < .2
    for i, (x,y) in enumerate(centers):
        row = 2*(i//12) + i%2
        target = 38 if row % 3 == 0 else 221
        assert abs((x % 360) - target) < 1
        assert abs(y - (134+row*249.5)) < 2
    halo = pages(scene)['dv_Toride_Light01']
    colors = unpack_from('<1024H', scene, halo.offset)
    assert min(colors) == 0 and max(colors) >> 11 == 6
    assert all((v >> 11)*2 >= ((v >> 5) & 63) for v in colors)
    assert all(scene[i+23] == 255 for i in wall)
    print('Verified 1-Tower lamp registration and all seven scenery pages.')


if __name__ == '__main__':
    verify()
