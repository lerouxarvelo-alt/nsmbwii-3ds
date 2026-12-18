"""Read the original English opening caption and type from the private Wii files."""
from pathlib import Path
from struct import pack, unpack_from
import os
import wii

BIRTHDAY_ID = 0x13000
FACE = 'mj2d00_MessageFont_32_I4.brfnt'
NO_CAPTION = pack('<ii', 0, 0)


def message(data, ident):
    if data[:8] != b'MESGbmg1' or data[16] != 2:
        raise ValueError('Expected a UTF-16 Wii message bank')
    sections = {}
    pos = 32
    for _ in range(unpack_from('>I', data, 12)[0]):
        tag, size = unpack_from('>4sI', data, pos)
        if size < 8 or pos + size > len(data):
            raise ValueError('Truncated Wii bank section')
        sections[tag] = data[pos:pos+size]
        pos += size
    info, ids, strings = (sections[k] for k in (b'INF1', b'MID1', b'DAT1'))
    count, step = unpack_from('>HH', info, 8)
    if count != unpack_from('>H', ids, 8)[0] or step < 4:
        raise ValueError('Inconsistent message table')
    for index in range(count):
        if unpack_from('>I', ids, 16 + index*4)[0] != ident:
            continue
        start = 8 + unpack_from('>I', info, 16 + index*step)[0]
        for end in range(start, len(strings)-1, 2):
            if strings[end:end+2] == b'\0\0':
                return strings[start:end].decode('utf-16-be')
        raise ValueError('Unterminated message')
    raise ValueError('Opening message ID missing')


def raster(font, phrase):
    """Encode native IA4 coverage. The low nibble is the coloured face."""
    if font[:4] != b'RFNT' or font[16:20] != b'FINF':
        raise ValueError('Expected a Wii BRFNT')
    tex, widths, table = unpack_from('>3I', font, 32)
    cw, ch, _, _, sheet_size, sheets, fmt, columns, rows, width, height, pixels = \
        unpack_from('>4BI6HI', font, tex)
    low, high, kind, _, _, first = unpack_from('>HHHHIH', font, table)
    if fmt != 2 or kind != 0 or width*height != sheet_size or not columns or not rows:
        raise ValueError('The US message font must use direct IA4 glyphs')
    start, stop = unpack_from('>HH', font, widths)
    glyphs, pen = [], 0
    if not phrase or len(phrase) > 64:
        raise ValueError('Unexpected opening caption length')
    for char in phrase:
        index = ord(char) - low + first
        if not low <= ord(char) <= high or not start <= index <= stop:
            raise ValueError('Missing caption glyph')
        xoff, visible, advance = unpack_from('>bBB', font, widths + 8 + (index-start)*3)
        page, cell = divmod(index, columns*rows)
        if visible > cw or page >= sheets:
            raise ValueError('Caption glyph outside the atlas')
        glyphs.append((pen+xoff+2, visible, page, cell % columns, cell // columns))
        pen += advance + 3
    w = pen + 4
    image = bytearray(w*ch)
    for left, visible, page, col, row in glyphs:
        for y in range(ch):
            for x in range(visible):
                sx, sy = col*(cw+1)+x, row*(ch+1)+y
                at = (sy//4)*(width//8)*32+(sx//8)*32+(sy%4)*8+sx%8
                image[y*w+left+x] = font[pixels+page*sheet_size+at]
    return pack('<ii', w, ch) + image


def opening(src):
    if os.getenv('TWIN_CAPTIONS') == '0':
        return NO_CAPTION
    for loc in (Path(src)/'language', Path(src).parent/'US/EngUS'):
        bank, face = loc/'Message.arc', loc/FACE
        if not bank.is_file():
            bank, face = loc/'Message/Message.arc', loc/'Font'/FACE
        if bank.is_file() and face.is_file():
            words = message(wii.load_wii(bank)['wii_mj2d.bmg'], BIRTHDAY_ID)
            return raster(face.read_bytes(), words)
    if os.getenv('TWIN_CAPTIONS') == '1':
        raise FileNotFoundError('Supply US/EngUS/Message/Message.arc and US/EngUS/Font/'+FACE+
                                ' or disable captions')
    return NO_CAPTION
