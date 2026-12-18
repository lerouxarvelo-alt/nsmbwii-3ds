"""Build the map's top screen from the player's own Gold picture font."""
import math
import subprocess
from struct import pack_into,unpack_from

def morton(v):
    return (v&1)+((v&2)<<1)+((v&4)<<2)

def pixel_offset(x,y):
    return (y//8*4+x//8)*64+morton(x)+2*morton(y)

def create(layout,out,darc,grass=False):
    source=(layout.parent/'Font/RP_PictureFont.bcfnt').read_bytes()
    if not (source[:4]==b'CFNT' and source[52:56]==b'TGLP' and
            unpack_from('<I6HI',source,64)==(2048,95,4,1,1,32,32,128) and
            len(source)>=128+95*2048):
        raise ValueError('Expected the Gold 32-pixel RGBA4 picture font')
    top=darc(layout/'MapSceneTop.arc')
    star=top.get('ft_StarCoinGet_00.bclim')
    if unpack_from('<HHII',star,-12)!=(32,32,11,1024):
        raise ValueError('Expected a 32-pixel ETC1A4 coin')
    data=bytearray(256*128*4)
    def write(i,x,y,r,g,b,a):
        at=4*(32*(i%8)+x+256*(32*(i//8)+y))
        data[at:at+4]=bytes(((r*a+127)//255,(g*a+127)//255,(b*a+127)//255,a))
    # Zero to nine, W, dash, multiplier, coin, start, crown, tower,
    # castle, ghost house, fortress, three huts, cannon, A and question.
    sheet=[*range(16,26),55,13,32,27,44,26,43,40,41,39,38,8,9,42,1,31]
    for i,n in enumerate(sheet):
        for y in range(32):
            for x in range(32):
                w,=unpack_from('<H',source,128+2048*n+pixel_offset(x,y)*2)
                write(i,x,y,*[((w>>k)&15)*17 for k in (12,8,4,0)])
    # The gold lip remains visible behind the player. Red marks a new
    # stop, blue a clear and green a found alternate exit.
    palettes=[(12,10,26),(255,35,28),(18,108,254),(31,210,64)]
    for y in range(32):
        for x in range(32):
            u=x-15.5
            v=y-15.5
            d=math.hypot(u,v)
            if 8.4<=d<14.2 and abs(math.cos(4*math.atan2(v,u)))<.949:
                c=255 if 10<=d<12.2 else 12
                write(27,x,y,c,c,c,255)
            for i,(r,g,b) in enumerate(palettes,28):
                edge=math.hypot(u,v+1.5)
                a=255
                if edge>15.1:
                    if math.hypot(u,v-1.2)>15.2:continue
                    c=(48,30,14);a=207
                elif edge>14.25:c=(151,76,12)
                elif edge>11.35:c=(255,251,150) if v<2 else (255,185,22)
                elif edge>10.6:c=(255,255,217)
                else:
                    light=max(0,1-math.hypot(u+2,v+5)*.085)**2
                    shade=.55+min(.45,(10.6-edge)*.14)
                    c=tuple(min(255,round(k*shade+light*(88 if i!=28 else 34))) for k in (r,g,b))
                write(i,x,y,*c,a)
    _sheet(out,'GoldMarks',data,star)
    if grass:
        from world_plate import create_plate
        _sheet(out,'LeafMarks',create_plate(data),star)


def _sheet(out,name,data,star):
    pixels=bytearray(subprocess.run([str(out/'encode'),'256','128','1'],
        input=data,stdout=subprocess.PIPE,check=True).stdout)
    assert len(pixels)==32768
    # Preserve the exact compressed native coin tiles.
    for row in range(4):
        offset=((3*4+row)*32+2*4)*64
        pixels[offset:offset+256]=star[256*row:256*(row+1)]
    tail=bytearray(star[-40:])
    pack_into('<I',tail,12,len(pixels)+40)
    pack_into('<HHII',tail,28,256,128,11,len(pixels))
    (out/(name+'.bclim')).write_bytes(pixels+tail)
