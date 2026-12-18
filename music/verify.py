"""Check the private music build and optionally compare decoded PCM with ffmpeg."""

import argparse
import json
import os
import subprocess
from pathlib import Path
from struct import unpack_from

if __package__:
    from . import music
    from .bcstm import WiiStream, byte_count, require, round32
else:
    import music
    from bcstm import WiiStream, byte_count, require, round32


def layout(data):
    """Read the INFO layout independently of the writer."""
    def read(offset):
        return unpack_from('<I', data, offset)[0]

    def ref(start, index, tag):
        kind, delta = unpack_from('<II', data, start + 4 + 8 * index)
        require(kind == tag, 'incorrect INFO table item')
        return start + delta

    require(data[:8] == b'CSTM\xff\xfe\x40\x00' and read(8) == 0x02010000,
            'expected a Gold CSTM')
    info = read(24) + 8
    stream, tracks, channels = (info + read(info + x) for x in (4, 12, 20))
    ids = []
    params = []
    for i in range(read(tracks)):
        q = ref(tracks, i, 0x4101)
        table = q + read(q + 8)
        ids.append(tuple(data[table + 4:table + 4 + read(table)]))
    for i in range(read(channels)):
        q = ref(channels, i, 0x4102)
        require(read(q) == 0x0300, 'invalid channel codec')
        params.append(unpack_from('<23h', data, q + read(q + 4)))
    require(len(params) == data[stream + 2], 'inconsistent CSTM channel counts')
    return unpack_from('<4B13I', data, stream), ids, params


def check_file(data, song, mapping):
    require(unpack_from('<II', data, 12) == (len(data), 3), 'CSTM size or block count')
    offset = 64
    blocks = []
    for i, tag in enumerate((b'INFO', b'SEEK', b'DATA')):
        kind, pos, size = unpack_from('<3I', data, 20 + i * 12)
        require(kind == 0x4000 + i and pos == offset and size % 32 == 0 and
                unpack_from('<4sI', data, pos) == (tag, size), 'CSTM section bounds')
        blocks.append(data[pos:pos + size])
        offset += size
    require(offset == len(data), 'CSTM length mismatch')
    fields, ids, params = layout(data)
    channels = len(mapping)
    tail = byte_count(song.last_samples + song.loop * 128)
    require(fields == (2, song.loop, channels, 0, song.rate, song.start, song.total,
                       song.blocks, song.block_size, song.block_samples, tail,
                       song.last_samples, round32(tail), 4, 14336, 0x1f00, 24),
            'incorrect CSTM rate, loop points or sample count')
    require([c for track in ids for c in track] == list(range(channels)), 'track routing')
    for i, src in enumerate(mapping):
        required = song.params[src] if src is not None else (0,) * 23
        require(params[i] == required, 'coefficient or loop state mismatch')
    seek = blocks[1]
    audio = blocks[2]
    cursor = 32
    for j in range(song.blocks):
        last = j + 1 == song.blocks
        size = round32(tail) if last else song.block_size
        for i, src in enumerate(mapping):
            hist = song.history(j, src) if src is not None else (0, 0)
            require(unpack_from('<hh', seek, 8 + 4 * (j * channels + i)) == hist,
                    'DSP seek history mismatch')
            raw = audio[cursor:cursor + size]
            if src is None:
                require(raw == bytes(size), 'unused channel must be silent')
            else:
                source = song.block(j, src)
                count = song.last_size if last else size
                odd = last and song.last_samples % 2
                require(raw[:count - odd] == source[:count - odd], 'changed playable DSP data')
                if odd:
                    require((raw[count - 1] ^ source[count - 1]) < 16, 'changed final sample')
            cursor += size
    require(cursor == len(audio), 'CSTM interleaved channel size mismatch')
    return fields, ids


def pcm(path):
    return subprocess.check_output(['ffmpeg', '-nostdin', '-v', 'error', '-xerror',
                                    '-i', str(path), '-f', 's16le', '-'])


def compare_pcm(path, source, song, mapping):
    a, b = pcm(source), pcm(path)
    n = len(mapping)
    require(len(a) == song.total * 2 * song.channels and len(b) == song.total * 2 * n,
            f'{path.name} PCM length mismatch')
    for i, src in enumerate(mapping):
        for j in range(2):
            expected = bytes(song.total) if src is None else a[2 * src + j::2 * song.channels]
            require(b[2 * i + j::2 * n] == expected,
                    f'{path.name} PCM differs in channel {i}')


def check_fanfare_bank(path):
    """Verify the native archive's separate main, override and fanfare players."""
    data = path.read_bytes()
    def u32(offset):
        require(0 <= offset <= len(data)-4, 'sound archive bounds')
        return unpack_from('<I', data, offset)[0]
    require(data[:6] == b'CSAR\xff\xfe', 'expected a Gold sound archive')
    info = u32(0x24) + 8
    require(data[info-8:info-4] == b'INFO' and u32(info) == 0x2100,
            'unexpected sound archive table')
    table = info + u32(info+4)
    require(u32(table) >= 0x63, 'incomplete Gold sound table')
    for player, ids in ((0,(0x2f,0x30,0x31,0x32)), (1,(0x3e,0x42)),
                        (2,(0x4c,0x4d,0x52,0x53,0x5b,0x5c))):
        for sound in ids:
            start = table + u32(table+8+sound*8)
            require(u32(start) == sound and u32(start+4) == (0x04000000 | player),
                    f'unexpected player or file ID for Gold stream {sound:#x}')
    print('Separate Gold players verified for the map, house, overrides and six cues')


def check_code(path):
    data = Path(path).read_bytes()
    for address, instruction in ((0x19ad60, 0xebfe93c2), (0x19adf4, 0xebfe939d),
                                 (0x28b790, 0xebfab649), (0x28b7b0, 0xebfab914),
                                 (0x211694, 0xe59f0004), (0x21169c, 0xeafc9d38),
                                 (0x138b94, 0xe2800060), (0x139d1c, 0xe280602c)):
        require(unpack_from('<I', data, address - 0x100000)[0] == instruction,
                f'unexpected Gold instruction at {address:#010x}')


def check_courses(path, code):
    """Cross-check zone IDs using the table in the actual target executable."""
    data = Path(code).read_bytes()
    songs = unpack_from('<27I', data, 0x56c79c - 0x100000)
    table = {(r.scope, r.sound): r for r in music.routes()}
    count = skipped = 0
    for stage, areas in json.loads(Path(path).read_text()).items():
        world, number = map(int, stage.split('-'))
        scope = 'Ship' if number == 38 else 'Arena' if 33 <= number <= 35 else 'Common'
        if (world, number) == (1, 41):
            scope = 'Peach'
        for area, stats in areas.items():
            for zone in stats['backgrounds']:
                slot = songs[zone['music']] - 0x01000000
                if slot == 0 or (stage == '01-42' and slot == 0x62):
                    skipped += 1
                    continue
                row = table.get((scope, slot), table.get(('Common', slot)))
                require(row is not None, f'{stage}.{area} has no route for slot {slot:#x}')
                if zone.get('sourceMusic') in (11, 17, 19, 22, 24):
                    require(row.scope == scope and scope != 'Common',
                            f'{stage}.{area} missing dedicated track for {scope}')
                count += 1
    print(f'{count} course zones routed, {skipped} silent or native credit zones skipped')


def verify(decode=False, gold=None):
    manifest = json.loads((music.OUTPUT / 'music.json').read_text())
    rows = music.routes()
    require(manifest['routes'] == [r._asdict() for r in rows], 'stale music routes')
    require({r.alias for r in rows} == set(manifest['streams']), 'missing or unexpected stream')
    require({r.slot for r in rows if r.slot.startswith('SELECT_')} ==
            {f'SELECT_W{i}' for i in range(1, 10)}, 'missing world map')
    if gold is not None:
        archive = gold / 'Sound' / 'BigRedSound.bcsar'
        if archive.is_file():
            check_fanfare_bank(archive)
    signatures = {}
    samples = 0
    for r in rows:
        if r.alias not in signatures:
            entry = manifest['streams'][r.alias]
            path = music.STREAM / (r.alias + '.bcstm')
            source = music.SOURCE / (r.source + '.brstm')
            song = WiiStream(source.read_bytes())
            data = path.read_bytes()
            require(music.sha(song.data) == entry['source_sha256'] and music.sha(data) == entry['sha256'],
                    f'{path.name} stale output')
            mapping = song.mapping(r.channels)
            signatures[r.alias] = check_file(data, song, mapping)
            if decode:
                compare_pcm(path, source, song, mapping)
            samples += song.total * r.channels
        if gold is not None:
            original = gold / 'Sound' / 'stream' / ('STRM_BGM_' + r.slot + '.bcstm')
            with original.open('rb') as f:
                fields, ids, _ = layout(f.read(1024))
            built, tracks = signatures[r.alias]
            require(fields[:5] == built[:5] and fields[8:10] == built[8:10] and ids == tracks,
                    f'{r.slot} native slot contract mismatch')
    print(f'{len(rows)} routes and {len(signatures)} songs verified'
          + (f', {samples:,} decoded samples matched' if decode else ''))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--decode', action='store_true', help='decode both versions with ffmpeg')
    parser.add_argument('--gold', action='store_true', help='inspect stream layouts under NSMB2_ROMFS')
    parser.add_argument('--code', type=Path, help='verify hook instructions in decompressed Gold code.bin')
    parser.add_argument('--course-report', type=Path, help='audit the converted course report with --code')
    args = parser.parse_args()
    if args.course_report and not args.code:
        parser.error('--course-report needs --code')
    if args.code:
        check_code(args.code)
    if args.course_report:
        check_courses(args.course_report, args.code)
    verify(args.decode, Path(os.environ['NSMB2_ROMFS']) if args.gold else None)
