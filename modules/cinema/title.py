"""Read GX RGB5A3 mip level 0 from the user's US layout archive."""
from pathlib import Path
from struct import unpack_from
import os,sys
base=Path(__file__).resolve().parents[2]
sys.path[:0]=[str(base/'course'),str(base/'scenery/routes')]
import wii
from patches import rgba_png

def generate():
    root=Path(os.environ['NSMBW_TITLE_DIR'])
    archive=wii.load_wii(root/'openingTitle/openingTitle.arc')
    b=archive['arc/timg/wiiMario_Title_logo_local_00.tpl']
    magic,n,table=unpack_from('>III',b)
    assert magic==0x0020af30 and n==1
    offset,=unpack_from('>I',b,table)
    h,w,fmt,tex=unpack_from('>HHII',b,offset)
    assert (w,h,fmt)==(630,260,5)
    raw=bytearray(w*h*4)
    for by in range(0,h,4):
        for bx in range(0,w,4):
            for k in range(16):
                v,=unpack_from('>H',b,tex)
                tex+=2
                x=bx+k%4;y=by+k//4
                if x>=w or y>=h:continue
                if v&32768:
                    col=[((v>>n)&31)*255//31 for n in (10,5,0)]+[255]
                else:
                    col=[((v>>n)&15)*17 for n in (8,4,0)]+[(v>>12)*255//7]
                dest=(y*w+x)*4
                raw[dest:dest+4]=bytes(col)
    out=Path(os.environ['NSMB_DUAL_OUT'])/'opening'
    out.mkdir(parents=True,exist_ok=True)
    (out/'Logo.png').write_bytes(rgba_png(w,h,raw))

if __name__=='__main__':generate()
