"""Reproject the user's Wii particle textures into the CTR translucent pass."""
import math, struct, hashlib

CHECKS={
 'stripe01':'3c4077934e78604ea963561e8cfd7d5031ef4e589f9dd105df455575fb9eea90',
 'stripe02':'cca0a9a4b74c888cf7e5180c0005ec92085e1a67f5ef174a294e3163c9d71272',
 'spinring01':'3cdff9c5c359a570e652838e77a14b54e1fc04bfced3e1af528beb8cca990d46',
 'spinring03':'81b92f8a634a84aa409657cdbe0e8ffc2c538ffb1ca7d3357576e570b9688d59',
 'brake03':'a65cb4c7f2fe5dec9fc78c3967839197a0bff140d57cb9f54127f73930e3e36e',
 'sand02':'9c6c89f1ae2ef0f7c81bc0780b2df8c730e17f75be7175897e74b6269d933f71',
}

def mask(source,name):
    # Single NW4R REFT record, 0x40-byte header and IA8 in 4x4 GX tiles.
    b=(source/'Effects'/('wmy_'+name+'.reft')).read_bytes()
    if hashlib.sha256(b).hexdigest()!=CHECKS[name]:raise ValueError('Wrong effect texture '+name)
    w,h,n,fmt=struct.unpack_from('>HHIB',b,4)
    assert fmt==3 and len(b)==n+64 and n==2*w*h
    def opacity(u,v):
        x,y=int(u*w),int(v*h)
        if u<0 or v<0 or x>=w or y>=h:return 0
        k=64+2*((y//4*(w//4)+x//4)*16+(y%4)*4+x%4)
        return b[k]/255
    return opacity

def bake(source):
    buf=bytearray(128*128*2)
    morton=lambda a:(a&1)|((a&2)<<1)|((a&4)<<2)
    def cell(x0,y0,w,h,sample,tint):
        for j in range(h):
            for i in range(w):
                x,y=x0+i,y0+j
                # Four subpixel taps keep the narrow side of an ellipse visible.
                a=sum(sample((i+u)/w,(j+v)/h) for u in (.25,.75) for v in (.25,.75))*.25
                k=((y//8*16+x//8)*64+morton(x)+2*morton(y))*2
                struct.pack_into('<H',buf,k,tint|round(max(0,min(1,a))*15))
    # Bake the rotation *before* foreshortening. A full horizontal turn
    # has two identical halves. Adapt the normal-spin ribbon to the same
    # plane, tapering the back half to leave the character visible.
    ribbon=mask(source,'stripe02')
    for name,phases,start in [('spinring01',8,0),('spinring03',4,64)]:
        ring=mask(source,name)
        for n in range(phases):
            c,s=math.cos(n*math.pi/phases),math.sin(n*math.pi/phases)
            def sweep(u,v):
                x,y=u-.5,v-.5
                alpha=ring(.5+x*c-y*s,.5+x*s+y*c)
                if name=='spinring01':
                    f=math.hypot(x,y)
                    alpha=max(alpha,.38*ribbon(.5,.5+(f-.395)*6))
                return alpha*(.65 if y<0 else 1.15)
            cell(64*(n%2),start+16*(n//2),64,16,sweep,0xeff0 if phases==8 else 0xfff0)
    streak=mask(source,'brake03')
    cell(0,96,32,32,streak,0xdff0)
    cell(32,96,32,32,lambda x,y:streak(1-x,y),0xdff0)
    cell(64,96,32,32,mask(source,'sand02'),0xfff0)
    cell(96,96,32,32,mask(source,'stripe01'),0xcff0)
    return bytes(buf)

def write(path,source):
    buf=bake(source)
    with path.open('w') as stream:
        stream.write('#pragma once\nnamespace art {\nalignas(4) static const unsigned char wind[32768]={\n')
        for k in range(0,len(buf),32):
            stream.write(','.join(map(str,buf[k:k+32]))+',\n')
        stream.write('};\n}\n')
