"""Rasterize the game's own lettering and icons into temporary UI sources."""
from base64 import b64encode
from struct import pack, unpack_from
import json
import zlib


def _png(w, h, rgba):
    def segment(tag, data):
        return pack('>I',len(data))+tag+data+pack('>I',zlib.crc32(tag+data))
    rows = b''.join(b'\x00'+rgba[i*4*w:(i+1)*4*w] for i in range(h))
    return b''.join((b'\x89PNG\r\n\x1a\n',
                     segment(b'IHDR',pack('>IIBBBBB',w,h,8,6,0,0,0)),
                     segment(b'IDAT',zlib.compress(rows)),segment(b'IEND',b'')))


def _morton(n):
    return (n & 1) | ((n & 2)<<1) | ((n & 4)<<2)


def _pixel(x, y, width):
    return 64*((y//8)*(width//8)+x//8) + _morton(x) + 2*_morton(y)


def _rgba4(data, offset):
    n, = unpack_from('<H',data,offset)
    return bytes(((n >> shift) & 15)*17 for shift in (12,8,4,0))


def _font(path, dimensions):
    data=path.read_bytes()
    if data[:4]!=b'CFNT' or data[52:56]!=b'TGLP':
        raise ValueError(f'Missing CFNT header in {path.name}')
    texture, widths, cmap = unpack_from('<III',data,36)
    sheet = unpack_from('<4BI6HI',data,texture)
    if (sheet!=dimensions or unpack_from('<HHH',data,cmap)!=(32,126,0) or
            unpack_from('<H',data,cmap+12)[0]!=0 or
            unpack_from('<H',data,widths)[0]!=0 or unpack_from('<H',data,widths+2)[0]<94):
        raise ValueError(f'Unexpected English glyphs in {path.name}')
    return data, widths+8


def prepare(layout, out, darc, generated):
    """Keep the art in the private build directory. Never embed any input in the source."""
    assets={}
    def insert(key, w, h, rgba, **meta):
        if len(rgba)!=4*w*h:
            raise ValueError(f'Bad image for {key}')
        assets[key]=dict(w=w,h=h,png=b64encode(_png(w,h,rgba)).decode('ascii'),**meta)

    fonts = layout.parent/'Font'
    data,_ = _font(fonts/'RP_PictureFont.bcfnt',(28,29,21,28,2048,95,4,1,1,32,32,128))
    for k in (1,2,3,4,8,9,*range(16,28),38,39,40,41,42,43,44,50,51,55,76,77,80,81,82,83,84,85):
        insert('p'+str(k),32,32,b''.join(
            _rgba4(data,128+k*2048+2*_pixel(x,y,32)) for y in range(32) for x in range(32)))

    font, widths = _font(fonts/'MarioFont32.bcfnt',(33,38,31,34,131072,6,9,7,13,256,512,128))
    for char in '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz -!?':
        k=ord(char)-32
        left, width, advance = unpack_from('<bBB',font,widths+3*k)
        page, cell = divmod(k,7*13)
        if width>33:
            raise ValueError(f'Invalid character width for {char}')
        u,v=34*(cell%7),39*(cell//7)
        texels=[font[128+page*131072+_pixel(u+x,v+y,256)] for y in range(38) for x in range(max(width,1))]
        for key,face in (('gold',(255,216,0)),('white',(255,255,255))):
            rgba=bytearray()
            for b in texels:
                value=b>>4
                rgba.extend((c*value+7)//15 for c in face)
                rgba.append((b&15)*17)
            insert(key+char,max(1,width),38,rgba,left=left,advance=advance)

    mario=darc(layout/'NumberSelect.arc').get('ht_MarioSideL_00.bclim')
    if unpack_from('<HHI',mario,-12)!=(64,80,8):
        raise ValueError('Unexpected Gold file-select Mario')
    insert('hero',64,80,b''.join(_rgba4(mario,2*_pixel(x,y,64))
                                  for y in range(80) for x in range(64)))
    # Prefer the newly built reserve. Only the complete powerup preset
    # contains the three additional item icons.
    reserve = generated/'StockIcon.arc'
    icons = {key:value for key,value in darc(reserve if reserve.is_file() else layout/'StockIcon.arc').nodes}
    for i,name in enumerate(('tt_Kinoko_00', 'tt_FireFlower_00', 'BoxIce', 'BoxPeng',
                             'BoxProp', 'tt_MameKinoko_00', 'ft_Star_00')):
        data = icons.get(name+'.bclim')
        if data is None and 2<=i<=4:
            continue
        if not data or unpack_from('<HHI',data,-12)!=(64,64,8):
            raise ValueError(f'Unexpected item frame for {name}')
        insert('item'+str(i),64,64,b''.join(_rgba4(data,2*_pixel(x,y,64))
                                             for y in range(64) for x in range(64)))
    (out/'GameFaces.json').write_text(json.dumps(assets,separators=(',',':')),encoding='ascii')
