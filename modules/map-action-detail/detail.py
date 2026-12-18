"""Render a 256-square map actor page for each region with patrols."""
from pathlib import Path
from struct import pack
import sys
import subprocess
import zlib

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'scenery/action'))
import action
from host import compile_cpp, CACHE
from patches import rgba_png

DEST=CACHE/'actor'
MAGIC=0x31434154  # TAC1


def blit(dst,rect,src,flag=False,door=False):
    u,v,x,y,w,h=rect
    if flag:
        u-=128
        v+=96-416
    u*=2
    v*=2
    w*=2
    h*=2
    if door:
        stride=w
        x0=y0=0
    else:
        stride=2*action.SIZE
        x0=2*(x+action.FOOT[0])
        y0=2*(y+action.FOOT[1])
    if not (0<=x0<=stride-w and 0<=y0<=len(src)//(4*stride)-h and
            0<u<256-w and 0<v<256-h):
        raise ValueError('Projected actor outside its reserved coordinates')
    for j in range(h):
        row=((v+j)*256+u)*4
        start=((y0+j)*stride+x0)*4
        dst[row:row+4*w]=src[start:start+4*w]


def page(world,tables,cloth):
    dst=bytearray(256*256*4)
    actors=action.enemies(world,high=True)
    if world==1:
        actors[13]=actors[12]
        for rect,img in zip(tables['pennants'],action.peach(high=True)[0]):
            blit(dst,rect,img)
    if world==8:
        for rect,img in zip(tables['bars'],action.gate(high=True)):
            blit(dst,rect,img.data,door=True)
    for rect,img in zip(tables['poses'][14*(world-1):],actors):
        blit(dst,rect,img)
    # The ambience panes continue to use the base image. Use the last
    # quarter of this page for the existing cloth UVs with the row rebased.
    for rect,img in zip(tables['flags'],cloth):
        blit(dst,rect,img,flag=True)
    return dst


def encode(pixels,encoder):
    # select/encode.cpp accepts premultiplied RGBA and converts from that
    # representation when fitting individual ETC1 blocks.
    rgba=bytearray(pixels)
    for off in range(0,len(rgba),4):
        a=rgba[off+3]
        if a==255:continue
        for k in range(off,off+3):
            rgba[k]=(rgba[k]*a+127)//255
    encoded=subprocess.check_output([str(encoder),'256','256','1'],input=rgba)
    if len(encoded)!=65536:
        raise ValueError('Incorrect ETC1A4 page size')
    return encoded


def build():
    DEST.mkdir(parents=True,exist_ok=True)
    encoder=compile_cpp(ROOT/'select/encode.cpp',ROOT/'tiles/bake.cpp')
    tables,_=action.atlas()
    cloth=action.banners(high=True)
    for world in range(1,9):
        pixels=page(world,tables,cloth)
        (DEST/f'W{world}.png').write_bytes(rgba_png(256,256,pixels))
        encoded=encode(pixels,encoder)
        binary=pack('<4I',MAGIC,world,len(encoded),zlib.crc32(encoded))+encoded
        (DEST/f'W{world}.bin').write_bytes(binary)
        print(f'W{world}: {len(encoded)} bytes of actor textures')


if __name__=='__main__':
    build()
