"""Add an isolated cool variant of the native USA Gold fireball particle set."""
from struct import pack_into, unpack_from
from hashlib import sha256
BASE='992e85ffac599c5355346fe39fc9ed26f60ca543649a7cdb4567ad544828bb2d'
ID=302
TAG=0x5ab0c1ce
NAME=b'BR_Player_FrostOrb\0'
def word(b,n):return unpack_from('<I',b,n)[0]
def put(b,n,v):pack_into('<I',b,n,v)

def make(src):
    if sha256(src).hexdigest()!=BASE:raise ValueError('Expected USA Gold Common_Ctr.ptcl')
    assert src[:4]==b'SPBD' and word(src,4)==11 and word(src,8)==ID
    tables=28+28*ID
    blobs=word(src,tables)
    text,names=word(src,20),word(src,16)
    assert (tables,blobs,text,names)==(0x2124,0x3434,0x51600,0x72a00)
    # Keep the existing native group indices and pointers relative to the
    # texture and name pools. Every original particle stays byte-identical.
    old=28+88*28
    assert src[names+word(src,old+8):].startswith(b'BR_Cm_Fireball\0')
    extra=28+32
    new=bytearray(src[:tables]+bytes(extra)+src[tables:text])
    for i in range(ID):
        row=28+28*i
        tbl=word(src,row+20)
        assert tables<=tbl<blobs
        put(new,row+20,tbl+extra)
        for k in range(word(src,row+16)):
            entry=tbl+8*k
            assert word(src,entry+4)==0
            put(new,entry+extra,word(src,entry)+extra)
    # The base effect has two pieces of the wake, a glow and a rotating
    # core. Each keeps the native sampler, physics, draw order and size.
    colors=(
      ((.06,.48,1),(.11,.64,1),(.28,.8,1)),
      ((.15,.76,1),(.30,.86,1),(.50,.90,1)),
      ((.32,1,1),(1,1,1),(1,1,1)),
      ((.01,.29,1),(1,1,1),(1,1,1)),
    )
    pack_into('<7I',new,tables,0,TAG,len(src)-names,0,4,tables+28,0)
    for k,palette in enumerate(colors):
        addr=word(src,word(src,old+20)+8*k)
        assert addr==0x1b1ec+k*500
        data=bytearray(src[addr:addr+500])
        for j,c in enumerate(palette):
            pack_into('<3f',data,0xa8+16*j,*c)
        # Secondary texture channel uses 0..255 intensities. Recolor it
        # separately to keep the bright center and the rim distinct.
        highlight=((25,165,255),(60,218,255),(0,93,255),(192,255,255))[k]
        pack_into('<3f',data,0xd8,*highlight)
        if k==0:put(data,0x84,12)
        put(new,tables+28+8*k,len(new))
        new+=data
    new+=bytes(-len(new)%128)
    put(new,8,ID+1)
    put(new,20,len(new))
    put(new,16,len(new)+names-text)
    new+=src[text:]+NAME
    new+=bytes(-len(new)%4)
    return bytes(new)
