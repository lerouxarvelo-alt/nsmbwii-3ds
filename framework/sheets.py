"""Move locally generated RGBA4 sheets out of the executable at link time.

The existing prepared caches and source-atlas checks keep their unmodified
inputs. Only a path constant and scene metadata go to the ARM compiler.
"""
from pathlib import Path
import re
from struct import pack

MAGIC = 0x31544853  # SHT1, little endian
SHEETS = {
    'Staff': ('atlas', 16, 128),
    'Houses': ('atlas', 32, 128),
    'Cast': ('partyAtlas', 32, 512),
}


def split_sheet(text, name):
    symbol, cell, height = SHEETS[name]
    declaration = f'alignas(128) static const unsigned char {symbol}[]={{'
    before, marker, tail = text.partition(declaration)
    numbers, close, after = tail.partition('};')
    if (not marker or not close or declaration in after or
            not re.fullmatch(r'[0-9,\s]+', numbers)):
        raise ValueError(f'Invalid prepared {name} atlas declaration')
    try:
        pixels = bytes(int(v) for v in numbers.strip().rstrip(',').split(','))
    except ValueError as error:
        raise ValueError(f'Invalid byte in {name} atlas') from error
    if len(pixels) != 256*height*2:
        raise ValueError(f'Unexpected {name} atlas size')
    header = before + f'static constexpr wchar_t {symbol}[]=L"rom:/Demo/Sheets/{name}.bin";' + after
    return header, pack('<4I', MAGIC, 256, height, cell) + pixels


def stage_sheet(source, name, work, rom):
    """Return a small replacement header without changing source or cache."""
    source = Path(source)
    header, payload = split_sheet(source.read_text(), name)
    output = Path(work)/'sheets'/source.name
    asset = Path(rom)/'Demo'/'Sheets'/(name+'.bin')
    output.parent.mkdir(parents=True, exist_ok=True)
    asset.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(header)
    asset.write_bytes(payload)
    return output
