"""Validate terrain archives and course layers. Optionally run the host reward tests."""
import argparse
from collections import Counter, defaultdict
import os
from pathlib import Path
import shutil
from struct import unpack_from
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parent
sys.path[:0] = [str(ROOT), str(ROOT.parent / 'course')]
import gold
import tilepacks as packs
import tiles
import wii


def commands(data, cursor, source=False):
    """Decode either tile command stream into the same format."""
    result = []
    while True:
        opcode = data[cursor]
        cursor += 1
        result.append(opcode)
        if opcode == 255:
            return cursor, result
        if opcode < 128:
            cell, = unpack_from('<H', data, cursor)
            cursor += 2
            if source:
                cell = (cell & 255) | ((cell & 0xff00) << 1)
            result.append(cell)


def cells(raw):
    pages = set()
    for offset in range(0, len(raw) - 2, 16):
        x, y, w, h = unpack_from('<4H', raw, offset + 2)
        for row in range(y // 16, (y + h - 1) // 16 + 1):
            for col in range(x // 16, (x + w - 1) // 16 + 1):
                pages.add(row * 64 + col)
    return pages


def alpha(texture, cell, x, y):
    """Read one ETC1A4 sample in native 8-by-8 tile order."""
    x += (cell % 21) * 24
    y += (cell // 21) * 24
    tile = (x // 8 + 64 * (y // 8)) * 64
    sub = ((x // 4) % 2 + 2 * ((y // 4) % 2)) * 16
    pixel = (x % 4) * 4 + y % 4
    return texture[128 + tile + sub + pixel // 2] >> (4 * (pixel % 2)) & 15


def unit(src, name, path, counts):
    files = gold.load_gold(path)
    tex = files[f'BG_tex/{name}.ctpk']
    assert tex[:4] == b'CTPK' and len(tex) == 262272
    assert unpack_from('<II', tex, 8) == (128, 262144)
    assert unpack_from('<IHH', tex, 44) == (13, 512, 512)
    assert path.read_bytes().index(tex) % 128 == 0
    crc = unpack_from('<I', tex, 16)[0]
    assert unpack_from('<I', tex, crc)[0] == zlib.crc32((name + '.tga').encode())
    chk = files[f'BG_chk/d_bgchk_{name}.bin']
    hd = files[f'BG_unt/{name}_hd.bin']
    obj = files[f'BG_unt/{name}.bin']
    assert len(chk) == 441 * 8 and len(hd) % 6 == 0 and len(obj) < 65536

    original = packs.load(src)
    old_hd = original[src + '_hd.bin']
    old_obj = original[src + '.bin']
    old_chk = original['d_bgchk_' + src + '.bin']
    old_count = len(old_hd) // 4
    count = len(hd) // 6
    from terrain_variants import SETS, SIDES, RUNS, tile as image_tile
    variants = packs.os.getenv('TWIN_TILE_VARIANTS') == '1'
    added = 6 if variants and src.startswith('Pa1_') else 0
    primary = count - added
    additions = 24 if src.startswith('Pa1_') else 0
    if src.startswith('Pa1_'):
        power=packs.os.getenv('TWIN_POW_BLOCKS')=='1'
        if power:
            additions+=1
            assert packs.pow_id(src)==0x1000+primary-1
            assert unpack_from('<II',chk,378*8)==(0,0x101) and alpha(tex,378,12,12)==0
        for i,idx in enumerate((packs.ice_cube_id(src), packs.command_id(src))):
            assert idx == 0x1000 + primary - 2 + i - int(power)
            offset, w, h, _ = unpack_from('<HBBH', hd, (idx-0x1000) * 6)
            assert (w, h) == (1, 1) and commands(obj, offset)[1] == [0, 0x377+i, 254, 255]
        for tile in (375,376,377):
            assert unpack_from('<II', chk, tile * 8) == (0, 0x101)
            assert (alpha(tex, tile, 12, 12)>0)==(tile==375)
    if src in ('Pa1_setsugen', 'Pa1_korichika'):
        additions += 2
        assert packs.switch_id(src, True) == packs.switch_id(src, False) + 1
        assert unpack_from('<II', chk, 373 * 8) == (0, 0)
        assert unpack_from('<II', chk, 374 * 8) == (0, 1)
    if src in ('Pa1_nohara', 'Pa1_nohara2', 'Pa1_daishizen'):
        for cell in (176, 177, 178, 192, 193, 194):
            samples = [alpha(tex, cell, x, y) for x in range(2, 22) for y in range(2, 22)]
            assert samples.count(0) > 20 and samples.count(15) > 20, (src, cell)
    assert primary == old_count + additions
    if added:
        for group, theme in enumerate(packs.SHARED_THEMES):
            source = packs.texture(theme)
            for j, old in enumerate(packs.SHARED_CELLS):
                pos = primary + group*3 + j
                dst = packs.SHARED_START + group*3 + j
                assert packs.shared_id(src, 53+j, theme) == 0x1000 + pos
                key, w, h, flags = unpack_from('<HBBH', hd, 6*pos)
                assert (w, h, flags) == (1, 1, 0)
                assert commands(obj, key)[1] == [0, 512+dst, 254, 255]
                assert unpack_from('<II', chk, 8*dst) == (0, 2 if j == 2 else 1)
                assert image_tile(tex[128:], dst) == image_tile(source, old)
    for i in range(count):
        cursor, w, h, random = unpack_from('<HBBH', hd, 6 * i)
        varied = variants and src in SETS and i < len(RUNS)
        assert random == (((0x10 if i < 3 else 0x20) | len(RUNS[i])) if varied else 0)
        end, seq = commands(obj, cursor)
        assert end == (unpack_from('<H', hd, (i + 1) * 6)[0] if i + 1 < count else len(obj))
        cursor2 = cursor
        while cursor2 < end:
            op = obj[cursor2]
            cursor2 += 1
            if op >= 128:
                continue
            tile, = unpack_from('<H', obj, cursor2)
            cursor2 += 2
            idx = tile & 511
            assert idx < 441 and (tile >> 9 == int(src[2]) or tile in (0, 1)), (src, i, tile)
            if i < old_count and tile:
                if varied and i >= 3:
                    assert idx == SIDES + 4*(i-3)
                    idx = RUNS[i][0]
                assert idx < 256
                expected = packs.behavior(*unpack_from('>II', old_chk, 8 * idx))
                assert unpack_from('<II', chk, 8 * idx) == expected
        if i < old_count:
            offset, ow, oh = unpack_from('>HBB', old_hd, 4 * i)
            assert (ow, oh) == (w, h)
            if varied and i >= 3:
                assert len(seq) == 4 and seq[1] == 512 + SIDES + 4*(i-3)
                seq[1] = 512+RUNS[i][0]
            assert commands(old_obj, offset, source=True)[1] == seq
            counts['originalShapes'] += 1
        else:
            counts['additions'] += 1
    return count


def terrain():
    dst = packs.OUTPUT / 'trial' / 'romfs'
    made = tiles.build_units(dst)
    limits = {}
    counts = Counter()
    for src, name in packs.NAMES.items():
        path = dst / 'Unit' / (name + '.sarc')
        assert path.name in made and not (packs.GOLD / path.name).exists()
        limits[name] = unit(src, name, path, counts)
    for name in set(tiles.COMMON.values()):
        files = gold.load_gold(packs.GOLD / (name + '.sarc'))
        hd = next(v for k, v in files.items() if k.endswith('/' + name + '_hd.bin'))
        limits[name] = len(hd) // 6
    sizes = defaultdict(set)
    area_sizes = []
    pages = []
    for name, area, blocks, layers in wii.iter_areas():
        ctx = {}
        names, out = tiles.convert(name, area, blocks, layers, ctx)
        counts['areas'] += 1
        counts.update({k: v for k, v in ctx['stats']['tiles'].items() if isinstance(v, int)})
        selected = {(packs.GOLD if i == 0 else dst / 'Unit') / (n + '.sarc')
                    for i, n in enumerate(names) if n}
        sizes[name].update(selected)
        area_sizes.append((sum(p.stat().st_size for p in selected), name, area))
        for layer, raw in out.items():
            assert len(raw) % 16 == 2 and raw[-2:] == tiles.END
            pages.append((len(cells(raw)), name, area, layer))
            for pos in range(0, len(raw) - 2, 16):
                obj, x, y, w, h = unpack_from('<5H', raw, pos)
                assert names[obj >> 12] and obj & 4095 < limits[names[obj >> 12]]
                assert x + w <= 1024 and y + h <= 512
                assert not any(raw[pos+10:pos+16])
    assert pages and max(pages)[0] < 256
    peak = max((sum(p.stat().st_size for p in group), len(group), n)
               for n, group in sizes.items())
    print('Counts', dict(counts))
    print('Unit files', len(made), 'bytes', sum((dst / 'Unit' / n).stat().st_size for n in made))
    print('Largest area', max(area_sizes), 'max course', peak, 'peak pages', max(pages))


def rewards_test():
    import rewards
    table = rewards.generate()
    source = Path(os.environ.get('NSMB2_POWERUPS', ROOT.parent / 'powerups')) / 'src'
    if not (source / 'Reserve.hpp').is_file():
        raise FileNotFoundError('Set NSMB2_POWERUPS to the power-ups source root')
    with tempfile.TemporaryDirectory(dir=packs.OUTPUT) as tmp:
        cwd = Path(tmp)
        for path in (ROOT / 'reward_host.cpp', ROOT / 'Rewards.hpp', table):
            shutil.copyfile(path, cwd / path.name)
        exe = cwd / ('reward_host.exe' if os.name == 'nt' else 'reward_host')
        args = ['-I', str(source), '-std=c++17', '-O2', 'reward_host.cpp', '-o', str(exe)]
        subprocess.run(packs.compiler() + args, cwd=cwd, check=True,
                       env={**os.environ, 'TMPDIR': tmp})
        subprocess.run([str(exe)], cwd=cwd, check=True)


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('Tests require Python assertions')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rewards', action='store_true',
                        help='also build and test fixed-location item hooks')
    options = parser.parse_args()
    terrain()
    if options.rewards:
        rewards_test()
