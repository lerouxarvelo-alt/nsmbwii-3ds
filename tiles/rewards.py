"""Generate custom-form reward locations and moving-block geometry from converted campaign layers."""
import argparse
import math
from collections import Counter
from pathlib import Path
from struct import unpack_from
import sys

ROOT = Path(__file__).resolve().parent
sys.path[:0] = [str(ROOT), str(ROOT.parent / 'course'), str(ROOT.parent / 'sprites')]
import tiles
import wii
from tilepacks import OUTPUT

TILE = {
    23: 'Propeller', 24: 'Penguin', 25: 'Ice',
    34: 'Propeller', 35: 'Penguin', 37: 'Ice',
    45: 'Propeller', 46: 'Penguin', 48: 'Ice',
}
SPRITE = {4: 'Propeller', 5: 'Penguin', 15: 'Ice'}
CARRIERS = {6, 20, 32}


def areas(with_sprites):
    """Use the exact final Gold layers, including room merges and donor rooms."""
    if not with_sprites:
        for name, area, _, layers in wii.iter_areas():
            yield name, area, layers, [], None
        return

    import build
    import gold
    for path in wii.levels():
        source = wii.load_wii(path)
        inputs = {i: (wii.blocks(source[f'course/course{i}.bin']), wii.layers(source, i))
                  for i in wii.areas(source)}
        if path.stem == '08-24':
            build.boss.join_bowser_lobby(inputs)
        packed, stats = build.build(path)
        native = gold.load_gold(packed)
        for area, (_, layers) in inputs.items():
            if stats[area].get('nativeBattle'):
                continue
            raw = native.get(f'course/course{area}_bgdatL1.bin', tiles.END)
            rows = {unpack_from('<3H', raw, offset)
                    for offset in range(0, len(raw) - 2, 16)}
            sprites = stats[area].get('spriteRewards', [])
            for item in sprites:
                if item.get('actor') != 100:
                    continue
                stream = gold.blocks(native[f'course/course{area}.bin'])[7]
                matches = [r for r in wii.rows(stream, 24, b'\xff'*4)
                           if unpack_from('<3H', r) == (100, item['x'], item['y'])]
                if len(matches) != 1 or matches[0][18] or matches[0][12] != 2:
                    raise ValueError(f'Wrong static question block in {path.stem} area {area}')
            yield path.stem, area, layers, sprites, rows


def places(with_sprites=True, fixed=None):
    result = {}
    counts = Counter()
    for name, area, layers, sprites, rows in areas(with_sprites):
        world, stage = map(int, name.split('-'))
        key = world << 8 | stage

        def save(x, y, power, source):
            idx = key, area - 1, x, y
            if not (0 <= x < 1024 and 0 <= y < 512 and 1 <= area <= 4):
                raise ValueError(f'Out-of-range reward {idx}')
            if idx in result:
                raise ValueError(f'Duplicate reward {idx}')
            if rows is not None and not any((i, x, y) in rows for i in CARRIERS):
                raise ValueError(f'No Flower carrier in {name} area {area} at {x},{y}')
            result[idx] = power
            counts[source, power] += 1

        for slot, item, x, y, w, h in tiles.wii_rows(layers.get(1, tiles.END)):
            if slot or item not in TILE:
                continue
            if w != 1 or h != 1 or tiles.OBJECTS[item] not in CARRIERS:
                raise ValueError(f'Unsupported reward shape {item} in {name}')
            save(x, y, TILE[item], 'tile')
        for sprite in sprites:
            if sprite.get('actor') == 100:
                # A controller-free t100 spawns a Flower at its exact pixel
                # center with a -9 or -6 adjustment to Y (Gold 0x302078).
                # Its launch is within two pixels of y+16 in course space.
                if fixed is not None:
                    x, y = sprite['x']+8, sprite['y']+16
                    fixed.append((key, area-1, x, y, 0, 4, SPRITE[sprite['reward']]))
                continue
            if sprite['reward'] in SPRITE:
                save(sprite['x'], sprite['y'], SPRITE[sprite['reward']], 'sprite')
    if not result:
        raise ValueError('No rewards found. Check NSMBW_STAGE.')
    return result, counts


def moving_rewards():
    """Derive moving drops from linked Wii blocks and wheels from t176.

    Native t100 and t203 release items from their current centers. Their
    unwound source coordinates alone would miss any rotating block. A two
    pixel radial tolerance covers fixed-point rounding, while the build
    fails if a stationary Flower can also land on that arc.
    """
    orbits, wheels = [], []
    for name, area, blocks, layers in wii.iter_areas():
        world, stage = map(int, name.split('-'))
        key = world << 8 | stage
        actors = [unpack_from('>HHH2xIB', row)
                  for row in wii.rows(blocks[7], 16, b'\xff'*4)]
        if not any(t in (176, 255, 256) for t, *_ in actors):
            continue
        pivots = {(z, d & 255): (x+8, y+8) for t, x, y, d, z in actors
                  if t in (96, 149)}
        for t, x, y, d, z in actors:
            if t == 176:
                form = ('Plain', 'Propeller', 'Ice', 'Penguin')[d & 3]
                wheels.append((key, area-1, x+8, y+17, form))
                continue
            power = (d >> 8) & 15
            if t not in (255, 256) or power not in SPRITE:
                continue
            if (z, d & 255) not in pivots:
                continue  # Unlinked blocks are converted to tiles.
            cx, cy = pivots[z, d & 255]
            radius = math.hypot(x+8-cx, y+8-cy)
            low = math.floor(max(0, radius-2)**2)
            high = math.ceil((radius+2)**2)
            for slot, item, tx, ty, *_ in tiles.wii_rows(layers.get(1, tiles.END)):
                if not slot and tiles.OBJECTS.get(item) in CARRIERS:
                    if low <= (16*tx+8-cx)**2 + (16*ty+16-cy)**2 <= high:
                        raise ValueError(f'Ambiguous moving reward in {name} A{area} at {x},{y}')
            orbits.append((key, area-1, cx, cy, low, high, SPRITE[power]))
    return sorted(orbits), sorted(wheels)


def generate(with_sprites=True, output=OUTPUT):
    fixed = []
    result, counts = places(with_sprites, fixed)
    lines = ['// Generated from local course data by tiles/rewards.py.',
             '// Level key, zero-based area, tile x and y, form.']
    for (key, area, x, y), form in sorted(result.items()):
        lines.append(f'    {{0x{key:04x},{area},{x},{y},outfit::{form}}},')
    if with_sprites:
        orbits, wheels = moving_rewards()
        lines.insert(1, '#if defined(TWIN_ORBIT_REWARDS)')
        lines[2:2] = [
            f'    {{0x{k:04x},{a},{cx},{cy},{lo},{hi},outfit::{form}}},'
            for k, a, cx, cy, lo, hi, form in sorted(orbits + fixed)
        ] + ['#elif defined(TWIN_ROULETTE_REWARDS)'] + [
            f'    {{0x{k:04x},{a},{x},{y},outfit::{form}}},'
            for k, a, x, y, form in wheels
        ] + ['#else']
        lines.append('#endif')
        print('Mapped', len(orbits), 'rotating drops,', len(fixed),
              'offset blocks and', len(wheels), 'roulettes')
    text = '\n'.join(lines) + '\n'
    output.mkdir(parents=True, exist_ok=True)
    target = output / ('RewardTable.hpp' if with_sprites else 'TileRewardsOnly.hpp')
    if not target.is_file() or text != target.read_text():
        target.write_text(text)
    print('Mapped', len(result), 'custom rewards', dict(counts))
    return target


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tiles-only', action='store_true',
                        help='audit raw Wii tile rewards without building levels')
    parser.add_argument('--output', type=Path, default=OUTPUT)
    options = parser.parse_args()
    generate(not options.tiles_only, options.output)
