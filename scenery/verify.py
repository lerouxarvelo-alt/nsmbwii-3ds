"""Verify generated map projections, state overlays and animation sheets."""
import argparse
import csv
import json
from struct import unpack_from
import zlib

from host import CACHE
from maps import routes

MAPS = CACHE / 'out'
PLAYER = CACHE / 'player' / 'out'
EVENTS = CACHE / 'events'
VARIANTS = CACHE / 'variants'


def read_png(path, width, height, channels=3):
    """Read and checksum the renderer's non-interlaced, filter-zero PNG output."""
    raw = path.read_bytes()
    assert raw[:8] == b'\x89PNG\r\n\x1a\n', path
    cursor = 8
    stream = bytearray()
    while cursor < len(raw):
        size, tag = unpack_from('>I4s', raw, cursor)
        data = raw[cursor+8:cursor+8+size]
        crc, = unpack_from('>I', raw, cursor+8+size)
        assert crc == zlib.crc32(tag + data), path
        if tag == b'IHDR':
            assert unpack_from('>IIBBBBB', data) == (width, height, 8, 6 if channels == 4 else 2, 0, 0, 0)
        if tag == b'IDAT':
            stream.extend(data)
        cursor += 12 + size
    assert cursor == len(raw) and tag == b'IEND'
    pixels = zlib.decompress(stream)
    stride = width * channels + 1
    assert len(pixels) == stride * height
    assert not any(pixels[::stride])
    return b''.join(pixels[off+1:off+stride] for off in range(0, len(pixels), stride))


def verify_maps():
    tables = routes()
    official = 0
    frames = {}
    for world in range(1, 10):
        path = MAPS / f'W{world}'
        desc = json.loads(path.with_suffix('.json').read_text())
        width, height = desc['width'], desc['height']
        if world == 8:
            p = desc['points']
            assert p['K106'][1] > p['W807'][1] > p['K111'][1], '8-7 stop misses its raised stone'
        assert 400 <= width <= 1024 and 240 <= height <= 1024
        assert width % 8 == 0 and height % 8 == 0
        for part, nodes in desc['parts'].items():
            data = tables[f'W{world}/point{part[3:]}.csv'].decode('shift_jis')
            for row in csv.reader(data.splitlines()):
                if len(row) < 2:
                    continue
                point = row[1]
                x, y = nodes[point]
                assert 0 <= x < width and 0 <= y < height, (world, point)
                assert [x, y] in (desc['points'].get(point), desc['points'].get('b_' + point))
                official += 1
        frames[world] = width, height, read_png(path.with_suffix('.png'), width, height)
        read_png(MAPS / f'W{world}@2x.png', 2*width, 2*height)

    assert official > 0
    print(f'Nine maps, {official} route point projections')
    return frames


def variants(frames):
    patches = json.loads((VARIANTS / 'patches.json').read_text())
    assert set(patches) == {'W3off', 'W8broken', 'W8bridgeOnly'}
    for name, desc in patches.items():
        width, height, base = frames[int(name[1])]
        full = read_png(VARIANTS / (name + '.png'), width, height)
        left, top, w, h = (desc[k] for k in ('x', 'y', 'width', 'height'))
        assert all(v % 8 == 0 for v in (left, top, w, h))
        assert left + w <= width and top + h <= height
        primary = 'W8bridgeRaised' if name.endswith('Only') else name[:2] + 'complete'
        for variant, source, target in [(name, base, full), (primary, full, base)]:
            patch = read_png(VARIANTS / (variant + '-patch.png'), w, h)
            image = bytearray(source)
            for row in range(h):
                offset = ((top + row) * width + left) * 3
                image[offset:offset+w*3] = patch[w*3*row:w*3*(row+1)]
            assert image == target, variant
    print('All map state crops reconstruct both versions exactly')


def sheet(path, layout, empty=()):
    w, h, cols = layout['width'], layout['height'], layout['columns']
    ox, oy = layout['origin']
    dx, dy = layout['stride']
    fw, fh = layout['frameSize']
    pixels = read_png(path, w, h, 4)
    read_png(path.with_name(path.stem + '@2x.png'), 2*w, 2*h, 4)
    cells = [[] for _ in range(cols * cols)]
    for idx, alpha in enumerate(pixels[3::4]):
        if not alpha:
            continue
        col, x = divmod(idx % w - ox, dx)
        row, y = divmod(idx // w - oy, dy)
        assert 0 <= col < cols and 0 <= row < cols, path
        assert x < fw and y < fh, f'Non-transparent gutter in {path}'
        cells[row*cols+col].append((x, y))
    assert [i for i, cell in enumerate(cells) if not cell] == list(empty)
    return [[min(xs), min(ys), max(xs), max(ys)]
            for cell in cells if cell for xs, ys in [tuple(zip(*cell))]]


def players(actor):
    fname = 'atlas.json' if actor == 'Mario' else 'Luigi_atlas.json'
    info = json.loads((PLAYER / fname).read_text())
    assert info['directions'] == {'front': 0, 'right': 12, 'back': 24}
    assert len(info['outfits']) == 6 and info['anchor'] == [20, 36]
    for form in info['outfits']:
        boxes = sheet(PLAYER / f'{actor}_{form}.png', info)
        assert boxes == info['bounds'][form] and len(boxes) == 36
    print(actor, 'six outfits, 216 occupied frames, clean transparent borders')


def events(frames):
    info = json.loads((EVENTS / 'events.json').read_text())
    patrols = 0
    for world in range(1, 10):
        width, height, _ = frames[world]
        entry = info['worlds'][str(world)]
        sheet(EVENTS / f'W{world}.png', info, range(8) if world == 9 else ())
        assert len(entry['flags']) == (0 if world == 9 else 2)
        points = list(entry['flags'].values())
        for group in entry['patrols']:
            assert group['clearAny'] and group['motion'] in ('loop', 'bounce', 'trap', 'leap', 'shot')
            assert group['triggers'] and group['path']
            points += group['triggers'] + group['path']
            patrols += 1
        for x, y in points:
            assert 0 <= x < width and 0 <= y < height, (world, x, y)
    print(f'Nine encounter sheets, {patrols} bounded activity groups')


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('Tests require Python assertions')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--luigi', action='store_true')
    options = parser.parse_args()
    maps = verify_maps()
    variants(maps)
    players('Mario')
    if options.luigi:
        players('Luigi')
    events(maps)
