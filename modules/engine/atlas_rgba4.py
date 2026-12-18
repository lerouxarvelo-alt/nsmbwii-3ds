"""Tiled 256 x 128 native sprite and HUD sheets."""
from struct import pack_into

class Atlas:
    def __init__(self,side=32):
        if side not in (16,32):raise ValueError("Grid size")
        self.side=side
        self.data=bytearray(256*128*2)
    def add(self,cell,image):
        # Area-average premultiplied texels, then store straight RGBA4 in
        # the PICA 8x8 arrangement expected by SimpleRenderer.
        h,w=len(image),len(image[0])
        n=self.side
        cols=256//n
        if not (0<=cell<cols*(128//n) and h%n==w%n==0):raise ValueError('Cell dimensions')
        for v in range(n):
            for u in range(n):
                area=[image[j][i] for j in range(v*h//n,(v+1)*h//n)
                                    for i in range(u*w//n,(u+1)*w//n)]
                total=sum(c[3] for c in area)
                val=0
                for channel in range(3):
                    val=val<<4|round(sum(c[channel]*c[3] for c in area)/(17*(total or 1)))
                val=val<<4|round(total/(17*len(area)))
                x=(cell%cols)*n+u;y=(cell//cols)*n+v
                a=(y//8*32+x//8)*64
                for j in range(3):a+=((x>>j&1)|(y>>j&1)<<1)<<(j*2)
                pack_into('<H',self.data,2*a,val)
    def header(self,lines):
        lines.append('alignas(128) static const unsigned char atlas[]={')
        for i in range(0,len(self.data),64):lines.append(','.join(map(str,self.data[i:i+64]))+',')
        lines.append('};')
