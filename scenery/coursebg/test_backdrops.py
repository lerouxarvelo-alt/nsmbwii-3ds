"""Verify a private scenery build against the original Gold CGFX files."""
from pathlib import Path
import subprocess
from backdrops import ARCHIVES, HERE, OBJECT, OUTPUT, ROMFS, compile_cpp, pages

# Gold template, number of changed image pages (including the stereo variants).
EXPECTED = {
    'WGrass': ('Nohara', 6),
    'WCave': ('Chika', 10),
    'WCoral': ('Suichu', 8),
    'WBeach': ('Kaigan', 8),
    'WRok': ('Gake', 5),
    'WSnowTop': ('Setsugen', 6),
    'WFirePeaks': ('Kazan_soto', 5),
    'WDunes': ('Sabaku', 6),
    'WGrove': ('Jungle', 10),
}


def check_file(alias, native, count):
    source = ROMFS / 'Model' / 'Distant_View'
    destination = OUTPUT / ('dv_' + alias + '.bcres')
    assert not (source / destination.name).exists(), alias
    donor = (source / ('dv_' + native + '.bcres')).read_bytes()
    output = destination.read_bytes()
    assert len(donor) == len(output), alias
    original = pages(donor)
    assert original == pages(output), alias
    old = ('dv_' + native + '\0').encode()
    new = ('dv_' + alias + '\0').encode()
    assert len(old) == len(new) and len(alias) <= 15
    assert donor.count(old) == output.count(new) == 1
    normalized = bytearray(output.replace(new, old))
    edits = []
    end = 0
    for name, page in sorted(original.items(), key=lambda pair: pair[1].offset):
        start = page.offset
        assert end <= start, (alias, name)
        end = start + page.size
        if normalized[start:end] == donor[start:end]:
            continue
        assert len(set(normalized[start:end])) > 4, name
        normalized[start:end] = donor[start:end]
        edits.append(name)
    assert len(edits) == count, (alias, edits)
    assert normalized == donor, 'Changed bytes outside texture pages in ' + alias
    return len(output)


def main():
    assert len(ARCHIVES) == len(set(ARCHIVES)) == 18
    assert all(Path(file).name == file and (OBJECT/file).is_file() for file in ARCHIVES)
    exe = compile_cpp(HERE / 'weather_test.cpp', HERE / 'Weather.hpp')
    rows = [row.split() for row in subprocess.check_output([str(exe)], text=True).splitlines()]
    assert len(rows) == len(EXPECTED)
    assert dict(rows) == {alias: entry[0] for alias, entry in EXPECTED.items()}
    size = sum(check_file(name, *spec) for name,spec in EXPECTED.items())
    print(f'Checked {len(EXPECTED)} aliases, {sum(x[1] for x in EXPECTED.values())} texture pages, '
          f'{size:,} bytes and all environment mappings.')


if __name__ == '__main__':
    main()
