"""World 1's 400-pixel course badge, using the original guide and font.

This is an alternate packing of the 256x128 top-screen marks, not an
additional resident texture. Only W1 uses the independent route sockets.
"""
import os
from pathlib import Path
from struct import unpack_from


def _ia(data, width, x, y):
    return data[((y//4)*(width//8)+x//8)*32+(y%4)*8+x%8]


def _font(data):
    if data[:4] != b'RFNT':
        raise ValueError('Expected the Wii Mario font')
    tex, widths, cmap = unpack_from('>3I', data, 32)
    cw, ch, _, _, size, pages, fmt, cols, rows, width, height, base = unpack_from('>4BI6HI',data,tex)
    if ((cw,ch,fmt,cols,rows,width,height) != (60,63,2,1,16,64,1024)
            or unpack_from('>3H',data,cmap) != (32,126,0) or size != width*height):
        raise ValueError('Expected the Wii 64-pixel IA4 Mario font')

    def raster(text):
        pen = 6
        strips = []
        for c in text:
            i = ord(c)-32
            dx, span, advance = unpack_from('>b2B',data,widths+8+3*i)
            strips.append((pen+dx,span,i))
            pen += advance
        image = bytearray((pen+6)*ch)
        for x0, span, i in strips:
            page, row = divmod(i,rows)
            sheet = memoryview(data)[base+page*size:base+(page+1)*size]
            for y in range(ch):
                for x in range(span):
                    p = y*(pen+6)+x+x0
                    image[p] = max(image[p],_ia(sheet,width,x,row*64+y))
        return image, pen+6
    return raster


def _tpl(arc, name, size):
    data = arc['arc/timg/'+name+'.tpl']
    if data[:4] != b'\x00\x20\xaf\x30' or unpack_from('>HHII',data,20) != (size,size,2,64):
        raise ValueError('Expected Wii IA4 image '+name)
    return data[64:]


def _arrow(guide, axis, width, height):
    """Read the two mirrored guide images in tiled Wii RGB5A3 format."""
    pic = guide['arc/timg/msk_arrow'+axis+'.tpl']
    if pic[:4] != b'\x00\x20\xaf\x30' or unpack_from('>HHII',pic,20) != (height,width,5,64):
        raise ValueError('Expected Wii map arrow '+axis)
    def pixel(x,y):
        tile = y//4*(width//4)+x//4
        n, = unpack_from('>H',pic,64+2*(tile*16+(y%4)*4+x%4))
        if n & 32768:
            return tuple((n>>k & 31)*255//31 for k in (10,5,0))+(255,)
        a = (n>>12)*255//7
        return tuple((n>>k & 15)*a//15 for k in (8,4,0))+(a,)
    return pixel


def create_plate(gold):
    import sys
    course = str(Path(__file__).resolve().parents[2]/'course')
    sys.path.insert(0,course)
    try:
        from wii import load_wii
    finally:
        sys.path.pop(0)
    root = Path(os.environ['NSMBW_TITLE_DIR'])
    guide = load_wii(root/'corseSelectUIGuide/corseSelectUIGuide.arc')
    rim = _tpl(guide,'im_normal_24x24_00',24)
    slot = _tpl(guide,'im_collectionOff_00',64)
    raster = _font((root/'Font/mj2d01_marioFont_64_IA4.brfnt').read_bytes())
    marks = bytearray(len(gold))
    def at(x,y): return 4*(y*256+x)
    # Preserve the launch prompt, start and castle pictures. Pack the
    # three houses and Warp Cannon over W1's unused cells.
    for src,dst in [(i,i) for i in (14,16,17,24)]+[(20,10),(21,11),(22,13),(23,18)]:
        for y in range(32):
            a = at(32*(src%8),32*(src//8)+y)
            b = at(32*(dst%8),32*(dst//8)+y)
            marks[b:b+128] = gold[a:a+128]

    # Keep the small life-count marks beside the plate. Their old cells
    # (12, 15) now hold both axes of the map arrows, with no extra sheet.
    def reduce2(pixel,u,v,w,h,sw,sh):
        for y in range(h):
            sy = (y*2+1)*sh//(2*h)
            for x in range(w):
                sx = (x*2+1)*sw//(2*w)
                samples = [pixel(sx+i,sy+j) for i in (-1,0) for j in (-1,0)]
                b = at(u+x,v+y)
                marks[b:b+4] = bytes((sum(c)+2)//4 for c in zip(*samples))

    def original(x,y):
        j = at(x+128,y+32)
        return gold[j:j+4]
    reduce2(original,240,64,16,16,32,32)
    reduce2(lambda x,y:original(x+96,y),240,84,16,16,32,32)
    reduce2(_arrow(guide,'X',48,68),128,32,24,32,48,68)
    reduce2(_arrow(guide,'Y',68,48),224,32,32,24,68,48)

    # Write premultiplied pixels for the same ETC1A4 encoder as the Gold HUD.
    def over(x,y,r,g,b,a):
        j = at(x,y)
        for i,n in enumerate((r,g,b,255)):
            marks[j+i] = round((n*a+marks[j+i]*(255-a))/255)

    def window(x0,y0,w,h,lives=False):
        # P_bCenter_00 and W_world_00 in corseSelectUIGuide_37.brlyt.
        # Each corner mirrors the original 24px IA4 bevel. Stretch only
        # the flat portion so the white lip stays a pixel wide on the 3DS.
        top,bottom = ((70,70,20),)*2 if lives else ((255,200,100),(100,65,10))
        for y in range(h):
            t = y/(h-1)
            base = [a+(b-a)*t for a,b in zip(top,bottom)]
            for x in range(w):
                totals = [0.,0.,0.,0.]
                for yy in range(2):
                    v = min(23,int((min(y,h-1-y)+.25+.5*yy)*1.76))
                    for xx in range(2):
                        u = min(23,int((min(x,w-1-x)+.25+.5*xx)*1.76))
                        value = _ia(rim,24,u,v)
                        a,k = (value>>4)/15,(value&15)/15
                        body = (0.68 if lives else 0.78) if min(u,v)>=4 else 0
                        shade = top if lives else (217,217,97)
                        alpha = .60 if lives else 1
                        lip = a*(1-k)
                        light = a*k*alpha
                        for j in range(3):
                            totals[j] += lip*255 + light*shade[j] + (1-lip-light)*body*base[j]
                        totals[3] += 255*(lip+light+(1-lip-light)*body)
                j = at(x+x0,y+y0)
                marks[j:j+4] = bytes(round(q/4) for q in totals)

    def lettering(text,cx,cy,height,green=False,limit=60):
        ink,stride = raster(text)
        hits = [(i%stride,i//stride) for i,n in enumerate(ink) if n>=16]
        xs,ys = zip(*hits)
        l,t = min(xs),min(ys)
        w,h = max(xs)+1-l,max(ys)+1-t
        width = min(limit,round(height*w/h))
        for y in range(height):
            for x in range(width):
                # Integrate ink coverage and the white face independently.
                # This keeps the font's built-in black keyline when reduced.
                weight, light = 0,0
                for dy in range(4):
                    v = t+int((y+(dy+.5)/4)*h/height)
                    for dx in range(4):
                        u = l+int((x+(dx+.5)/4)*w/width)
                        z = ink[v*stride+u]
                        weight += z>>4
                        light += (z>>4)*(z&15)
                if weight:
                    k = light/(15*weight)
                    f = (y+.5)/height
                    rgb = (255-235*f,255-35*f,0) if green else (255,255,255)
                    over(cx-width//2+x,cy-height//2+y,*(k*n for n in rgb),255*weight/240)

    # The top, bottom and all glyphs keep a transparent guard texel.
    window(160,64,80,36)
    window(96,64,60,28,True)
    lettering('World',128,112,15)
    lettering('1',182,84,15,True,14)
    lettering('-',199,85,7,True,13)
    for i in range(6):
        lettering(str(i+1),168+16*i,116,15,True,14)
    for i in range(10):
        lettering(str(i),16+32*(i%8),16+32*(i//8),23)
    for y in range(32):
        for x in range(32):
            pixels = [_ia(slot,64,2*x+i,2*y+j) for j in range(2) for i in range(2)]
            a = sum(k>>4 for k in pixels)
            if a:
                c = 17*sum((k>>4)*(k&15) for k in pixels)/a
                over(32+x,96+y,c,c,c,17*a/4)
    return marks
