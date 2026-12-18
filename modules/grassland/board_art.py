"""Read the native player cursors and Star Coin for the World 1 touch map."""
from base64 import b64encode
from struct import unpack_from
import json
from game_faces import _rgba4, _pixel, _png

_STEPS = ((2,8), (5,17), (9,29), (13,42), (18,60), (24,80), (33,106), (47,183))


def _etc(data, width, alpha, x, y):
    tile = (y//8 * (width//8) + x//8)*4 + (y//4 & 1)*2 + (x//4 & 1)
    at = tile*(16 if alpha else 8)
    bit = 4*(x%4)+y%4
    opacity = (data[at+bit//2] >> (bit%2*4) & 15)*17 if alpha else 255
    mask, control = unpack_from('<II', data, at+(8 if alpha else 0))
    half = ((y if control & 1 else x) >> 1) & 1
    shift = _STEPS[(control >> (2 if half else 5)) & 7][mask >> bit & 1]
    if mask >> (16+bit) & 1:
        shift = -shift
    out = bytearray()
    for n in (24,16,8):
        c = control >> n & 255
        if control & 2:
            base = (c >> 3)+(((c+4)&7)-4 if half else 0)
            value = base*8 + (base>>2)
        else:
            value = (c >> (0 if half else 4) & 15)*17
        out.append(max(0,min(255,value+shift)))
    out.append(opacity)
    return out


def prepare(layout, out, darc):
    parts = darc(layout/'CourseSelectParts.arc')
    top = darc(layout/'MapSceneTop.arc')
    items = {}
    def source(arc, name, key, shape):
        data = arc.get(name+'_00.bclim')
        if unpack_from('<HHI', data, -12) != shape:
            raise ValueError('Unexpected course-select artwork in '+name)
        w,h,fmt = shape
        stride = 1 << (w-1).bit_length()
        def pixel(x,y):
            if fmt == 8:
                return _rgba4(data,2*_pixel(x,y,stride))
            return _etc(data,stride,fmt==11,x,y)
        rgba = b''.join(pixel(x,y) for y in range(h) for x in range(w))
        items[key] = b64encode(_png(w,h,rgba)).decode('ascii')
    source(parts,'ft_CourseIconMario','mario',(16,16,8))
    source(parts,'ft_CourseIconLuigi','luigi',(16,16,8))
    source(top,'ft_StarCoinGet','coin',(32,32,11))
    (out/'BoardParts.json').write_text(json.dumps(items), encoding='ascii')
