"""Validate 1-3 against the user's local Gold Nohara model after build()."""
from math import isfinite
from struct import unpack_from

from backdrops import OUTPUT, ROMFS, pages
from pasture import _buffers, geometry, streams


def verify(model, donor, alias):
    expected = bytearray(donor.replace(b'dv_Nohara\0', b'dv_' + alias + b'\0'))
    geometry(expected)
    assert len(model) == len(donor) and pages(model) == pages(donor)
    for image in pages(model).values():
        span = slice(image.offset, image.offset+image.size)
        assert model[span] != donor[span] and len(set(model[span])) > 8
        expected[span] = model[span]
    assert expected == model, 'Unexpected change to Nohara'
    color, buffers = _buffers(model)
    assert unpack_from('<3f', model, color) == (1., 1., 1.)
    shapes = streams(model)
    for shape in shapes:
        for at in shape:
            assert all(isfinite(v) for v in unpack_from('<3f', model, at))
            uv = at + (24 if shape.step == 32 else 12)
            assert all(isfinite(v) for v in unpack_from('<2f', model, uv))
    for group, active in ((3, 48), (4, 18)):
        start, count = buffers[group]
        indices = model[start:start+count]
        assert max(indices) < len(shapes[group])
        assert all(len(set(indices[n:n+3])) == 3 for n in range(0, active*3, 3))
        assert not any(indices[active*3:])
    centers = [unpack_from('<f', model, at)[0] for at in shapes[3][2:72:6]]
    assert len(centers) == 12
    assert all(b-a == 381 for a, b in zip(centers, centers[2:]))
    assert all(g-b == 129 for b, g in zip(centers[::2], centers[1::2]))


def main():
    donor = (ROMFS / 'Model/Distant_View/dv_Nohara.bcres').read_bytes()
    for alias in ('WField', 'WCloud'):
        verify((OUTPUT / f'dv_{alias}.bcres').read_bytes(), donor, alias.encode())
    print('Verified 1-3 parallax, both stereo variants and native buffers')


if __name__ == '__main__':
    main()
