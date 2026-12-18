"""Verify the generated course 1-2 exteriors against the local Gold model."""
from struct import unpack_from
from math import isfinite

from backdrops import OUTPUT, ROMFS, pages
from wgrass import frame, streams


def verify(path, donor, entry):
    alias = b'WEntry' if entry else b'WPlain'
    blob = path.read_bytes()
    assert len(blob) == len(donor)
    assert blob.count(b'dv_'+alias+b'\0') == 1
    assert pages(blob) == pages(donor)
    expected = bytearray(donor.replace(b'dv_Nohara\0', b'dv_'+alias+b'\0'))
    frame(expected, entry)
    for page in pages(blob).values():
        image = slice(page.offset, page.offset+page.size)
        assert donor[image] != blob[image] and len(set(blob[image])) > 8
        expected[image] = blob[image]
    assert expected == blob, 'Unexpected change to Gold scene data'
    spans = streams(blob)
    for group, starts in enumerate(spans):
        for at in starts:
            assert all(isfinite(x) for x in unpack_from('<3f', blob, at))
            assert all(isfinite(x) for x in unpack_from('<2f', blob, at+(24 if starts.step == 32 else 12)))
            if group in (2, 5):
                assert blob[at:at+starts.step] == donor[at:at+starts.step]
    # The new wall must traverse the whole near stripe before entering
    # the short stretch of texture under the visible part of the drop.
    wall = spans[0]
    for top, join, bottom in ((1, 0, 4), (3, 2, 5)):
        ys = [unpack_from('<f', blob, wall[i]+4)[0] for i in (top, join, bottom)]
        vs = [256*(1-unpack_from('<f', blob, wall[i]+16)[0]) for i in (top, join, bottom)]
        assert ys[0] > ys[1] > ys[2]
        assert vs == [154, 252, 255.5]
    return blob


def main():
    donor = (ROMFS/'Model/Distant_View/dv_Nohara.bcres').read_bytes()
    start = verify(OUTPUT/'dv_WEntry.bcres', donor, True)
    goal = verify(OUTPUT/'dv_WPlain.bcres', donor, False)
    assert start != goal
    print('Verified two 1-2 landscapes, sixteen texture pages and both foreground walls.')


if __name__ == '__main__':
    main()
