"""Convert the supplied staff-roll data to an interactive block course."""
from pathlib import Path
from struct import unpack_from,pack,unpack
import os,sys
ROOT=Path(__file__).resolve().parents[2]
sys.path[:0]=[str(ROOT/p) for p in ('course','powerups/tools','modules/engine','sprites','tiles','.')]
import wii_mesh as w
import gold,extras,wii
from atlas_rgba4 import Atlas
from music.bcstm import WiiStream
CACHE=Path(os.environ['NSMB_DUAL_OUT'])
OUT=CACHE/'credits'
OBJECT=Path(os.environ['NSMBW_OBJECT'])
LANG=Path(os.environ['NSMBW_TITLE_DIR'])
SOUND=Path(os.environ['NSMBW_SOUND_DIR'])

def lines(data):
    words=unpack('>%dI'%(len(data)//4),data)
    i=1
    for row in range(words[0]):
        left=words[i];i+=1
        if left==0xffffffff:continue
        width=words[i];i+=1
        if not width or left+width>32 or i+width>len(words):
            raise ValueError('Invalid block row')
        for column in range(width):
            raw=words[i];i+=1
            symbol=(raw>>4)&0xffffff
            role=raw>>28
            coins=raw&15
            if role==2:continue
            if role>1 or symbol>90 or coins>2:raise ValueError('Unexpected block in credit table')
            if symbol:
                yield row,left+column,symbol,role,coins
    if i!=len(words):raise ValueError('Trailing staff-roll data')

def texture(i):
    name=f'staffRollFont{i:03}'
    p=w.idx[name]
    width,h,fmt=w.get(p+28,'HHI')
    start=p+w.u(w.data,p+16)
    if fmt not in (3,5) or width!=512 or h!=32:raise ValueError('Unrecognized staff font')
    out=[]
    for y in range(h):
        row=[]
        for x in range(width):
            pos=start+2*((y//4*128+x//4)*16+y%4*4+x%4)
            c=w.H(w.data,pos)
            if fmt==3:r,g,b,a=(c&255,)*3+(c>>8,)
            elif c&0x8000:r,g,b,a=tuple((c>>k&31)*255//31 for k in (10,5,0))+(255,)
            else:r,g,b,a=tuple((c>>k&15)*17 for k in (8,4,0))+((c>>12)*255//7,)
            row.append((r,g,b,a))
        out.append(row)
    return out

def atlas(target):
    w.load(wii.load_wii(OBJECT/'staffRollBlock.arc')['g3d/staffRollBlock.brres'])
    tile=w.cmpr('block_anime.0')
    fonts=[texture(i) for i in range(6)]
    sheet=Atlas(16)
    for code in range(91):
        image=[]
        for y in range(32):
            line=[]
            for x in range(32):
                bg=tile[y][x]
                r,g,b,alpha=fonts[code//16][y][(code%16)*32+x]
                if x==0 or y==0 or x==31 or y==31:bg=(25,22,43)
                line.append(tuple((v*alpha+t*(255-alpha))//255 for t,v in zip(bg,(r,g,b)))+(255,))
            image.append(line)
        sheet.add(code,image)
    # The pickup glint is a small spinning disc in the letter sheet.
    coin=[]
    for y in range(32):
        line=[]
        for x in range(32):
            dx=(x-15.5)/12;dy=(y-15.5)/15
            f=dx*dx+dy*dy
            v=(0,0,0,0) if f>1 else (106,55,0,255) if f>.79 else (255,250,146,255) if f>.59 else (
                    (199,99,0,255) if abs(dx)<.14 and abs(dy)<.48 else (255,193,12,255))
            line.append(v)
        coin.append(line)
    sheet.add(91,coin)
    sheet.header(target)

def room():
    base=gold.load_gold(CACHE/'course/01-42.sarc')
    b=gold.blocks(base['course/course1.bin'])
    intro=gold.blocks(gold.load_gold(CACHE/'course/01-01.sarc')['course/course1.bin'])
    # Keep the original grass bank and replace the 512-unit Wii viewport by
    # one 400-unit native camera. The Endroll background has unrelated text.
    b[0]=intro[0]
    b[1]=intro[1][:10]+pack('<H',999)+intro[1][12:]
    b[2]=pack('<4iHH8x',0,0,0,0,0,15)
    b[4]=intro[4]
    b[6]=extras.entry(448,448,0,flags=128)
    b[9]=pack('<4H13xBB5x',256,288,400,256,1,1)
    extras.actors(b,[])
    b[15]=b[16]=b''
    files={'course/course1.bin':gold.rebuild(b),
           'course/course1_bgdatL1.bin':extras.tile(4096,15,32,28,1)+extras.tile(4097,15,33,28,2)+b'\xff\xff'}
    (OUT/'W01-42.sarc').write_bytes(gold.sarc(files))

def portraits():
    sys.path.insert(0,str(ROOT/'scenery/routes'))
    from patches import rgba_png
    items=wii.load_wii(LANG/'staffCredit/staffCredit.arc')
    for name in ('coin','marioIcon','luijiIcon','kinopioIcon_Yellow','kinopioIcon_Blue'):
        tpl=items['arc/timg/im_'+name+'_01.tpl']
        base=unpack_from('>I',tpl,12)[0]
        h,width,fmt,addr=unpack_from('>HHII',tpl,base)
        if fmt!=5 or max(h,width)>64:raise ValueError('Unrecognized portrait')
        out=bytearray(width*h*4)
        cols=(width+3)//4
        for y in range(h):
            for x in range(width):
                pos=addr+2*((y//4*cols+x//4)*16+y%4*4+x%4)
                c=unpack_from('>H',tpl,pos)[0]
                if c&0x8000:rgba=tuple((c>>k&31)*255//31 for k in (10,5,0))+(255,)
                else:rgba=tuple((c>>k&15)*17 for k in (8,4,0))+((c>>12)*255//7,)
                p=4*(y*width+x)
                out[p:p+4]=bytes(rgba)
        (OUT/(name+'.png')).write_bytes(rgba_png(width,h,out))

def generate():
    OUT.mkdir(exist_ok=True,parents=True)
    room()
    portraits()
    data=(LANG/'staffroll/staffroll.bin').read_bytes()
    rows=list(lines(data))
    music=WiiStream((SOUND/'stream/staffcredit_lr.ry.32.brstm').read_bytes())
    if len(rows)>2300 or not rows or not music.loop:raise ValueError('Unexpected staff roll')
    duration=round(music.start*60/music.rate)
    count=unpack_from('>I',data)[0]
    text=['#pragma once',f'static constexpr int totalRows={count},duration={duration};',
          'static constexpr Letter letters[]={']
    text.extend('    {%d,%d,%d,%d,%d},'%r for r in rows)
    text.append('};')
    atlas(text)
    (OUT/'CreditData.hpp').write_text('\n'.join(text)+'\n')
    (OUT/'Credits.bcstm').write_bytes(music.pack(5))
    print(len(rows),'letter blocks,',count,'rows,',duration,'ticks')
if __name__=='__main__':generate()
