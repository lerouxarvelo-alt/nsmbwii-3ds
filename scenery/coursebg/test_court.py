"""Validate the two room meshes and the four texture pages in the private overlay."""
from struct import unpack_from

from backdrops import ROMFS, pages
from court import build, geometry


def verify():
    source = ROMFS / 'Model/Distant_View/dv_Boss_Normal.bcres'
    donor = source.read_bytes()
    target = build()
    scene = target.read_bytes()
    assert target.name == 'dv_WStoneCourt.bcres'
    assert target.resolve() != source.resolve() and donor == source.read_bytes()
    assert len(scene) == len(donor) and pages(scene) == pages(donor)
    assert scene.count(b'dv_WStoneCourt\0') == 1
    assert geometry(donor) == geometry(scene)
    change = bytearray(donor.replace(b'dv_Boss_Normal\0', b'dv_WStoneCourt\0'))
    for label, page in pages(scene).items():
        if any(label.endswith(s + t) for s in ('Window01','Wall01') for t in ('','Volume3D')):
            part = slice(page.offset, page.offset + page.size)
            assert any(scene[part]) and scene[part] != donor[part]
            change[part] = scene[part]
    for i, (start, at, count) in enumerate(geometry(scene)):
        quads = (0, 0, 0, 0, 0, 3, 1)[i]
        end = at + count
        assert not any(scene[at+6*quads:end])
        for j in range(quads):
            idx = scene[at+j*6:at+j*6+6]
            assert set(idx) == set(range(j*4, j*4+4))
            for k in idx:
                x, y, z, s, t = unpack_from('<5f', scene, start+k*20)
                assert -96 <= x <= 416 and -95 <= y <= 280
                assert z in (-152.,-160.) and {s,t} <= {0.,1.}
        change[at:end] = scene[at:end]
        span = slice(start, start+quads*80)
        change[span] = scene[span]
    # No altered headers, animation data, secondary model or hidden textures.
    assert bytes(change) == scene
    print('Verified tower arena geometry, material pages and secondary model.')


if __name__ == '__main__':
    verify()
