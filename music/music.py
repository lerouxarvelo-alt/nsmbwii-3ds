"""Build the optional private Wii music package from extracted BRSTM files."""

import hashlib
import json
import os
import re
from pathlib import Path
from typing import NamedTuple

if __package__:
    from .bcstm import WiiStream, require
else:
    from bcstm import WiiStream, require

ROOT = Path(__file__).resolve().parent
SOURCE = Path(os.environ.get('NSMBW_SOUND_DIR', ROOT.parent / 'private' / 'Sound')) / 'stream'
OUTPUT = Path(os.environ.get('NSMB_DUAL_OUT', ROOT.parent)) / 'music'
STREAM = OUTPUT / 'romfs' / 'Sound' / 'Twin'


class Route(NamedTuple):
    scope: str
    sound: int
    slot: str
    channels: int
    alias: str
    source: str


def routes():
    rows = []
    seen = set()
    answers = {}
    pattern = re.compile(r'MUSIC_ROUTE\((\w+)\s*,\s*(0x[\da-fA-F]+),\s*(\w+)\s*,'
                         r'\s*([245]),\s*"([A-Z\d]{3})",\s*"([.\w]+)"\)')
    for line in (ROOT / 'MusicRoutes.inc').read_text(encoding='utf8').splitlines():
        if not line or line.startswith('//'):
            continue
        match = pattern.fullmatch(line)
        require(match, f'malformed route: {line}')
        scope, sound, slot, channels, alias, source = match.groups()
        key = scope, slot
        require(scope in ('Common', 'Ship', 'Arena', 'Peach') and key not in seen, f'duplicate route: {key}')
        seen.add(key)
        require(answers.setdefault(alias, (source, channels)) == (source, channels),
                f'conflicting music alias: {alias}')
        rows.append(Route(scope, int(sound, 16), slot, int(channels), alias, source))
    require(len(set(answers.values())) == len(answers), 'multiple output aliases for one song')
    return rows


def sha(data):
    return hashlib.sha256(data).hexdigest()


def save(path, data):
    if path.is_file() and path.stat().st_size == len(data) and path.read_bytes() == data:
        return
    temporary = path.with_suffix(path.suffix + '.tmp')
    temporary.write_bytes(data)
    temporary.replace(path)


def build():
    rows = routes()
    missing = sorted({r.source for r in rows if not (SOURCE / (r.source + '.brstm')).is_file()})
    require(not missing, f'need extracted Wii streams under {SOURCE}: {", ".join(missing)}')
    STREAM.mkdir(parents=True, exist_ok=True)
    result = {}
    for route in rows:
        if route.alias in result:
            continue
        source = SOURCE / (route.source + '.brstm')
        song = WiiStream(source.read_bytes())
        output = song.pack(route.channels)
        target = STREAM / (route.alias + '.bcstm')
        save(target, output)
        result[route.alias] = dict(source=source.name, output=target.name, bytes=len(output),
                                   source_sha256=sha(song.data), sha256=sha(output),
                                   rate=song.rate, samples=song.total,
                                   loop=song.start if song.loop else None,
                                   source_channels=song.channels, channels=song.mapping(route.channels))
    manifest = dict(streams=result, routes=[r._asdict() for r in rows])
    save(OUTPUT / 'music.json', (json.dumps(manifest, indent=2, sort_keys=True) + '\n').encode())
    size = sum(s['bytes'] for s in result.values())
    print(f'{len(rows)} routes, {len(result)} streams, {size / 1048576:.2f} MiB in {STREAM}')
    return manifest


if __name__ == '__main__':
    build()
