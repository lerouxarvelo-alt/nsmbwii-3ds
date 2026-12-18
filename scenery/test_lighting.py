"""Check both render sizes and each motion/depth channel against the camera."""
from argparse import ArgumentParser
from host import CACHE
from verify import read_png
from projection import CAMERAS


def check(stem,world):
    def path(suffix):
        return stem.with_name(stem.name+suffix)
    cam=CAMERAS[world]
    w,h=cam.width,cam.height
    base=read_png(path('.png'), w,h)
    detail=read_png(path('@2x.png'), w*2,h*2)
    fx=path('Motion@2x.rgba').read_bytes()
    far=path('Far@2x.r8').read_bytes()
    assert len(fx)==16*w*h and len(far)==4*w*h
    assert min(far)==0 and max(far)>=128
    # Four samples per pixel, rounded to the nearest byte per channel.
    assert set(fx)<=set((0,64,128,191,255))
    for c,expected in enumerate(((1,4,5,6), (1,2,3,4,5,6), (1,4,6,7,8,9), (8,))):
        if world in expected:
            assert any(fx[c::4]), (stem,c)
    close=total=0
    for i in range(0,w*h,47):
        x,y=i%w,i//w
        j=2*x+4*w*y
        assert sum(fx[4*j:4*j+4])<=256
        for c in range(3):
            # Clipping happens after resolving samples. Strong highlights can
            # therefore differ slightly between the two antialiased plates.
            v=sum(detail[3*(j+k)+c] for k in (0,1,w*2,w*2+1))
            close+=abs(4*base[3*i+c]-v)<=6
            total+=1
    assert close>total*.95, (stem,close,total)
    print(stem.name,w*2,h*2,'checked')


if __name__=='__main__':
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('--routes',action='store_true')
    parser.add_argument('--growth',action='store_true')
    args=parser.parse_args()
    for w in range(1,10):
        check(CACHE/'out'/f'W{w}',w)
    if args.routes or args.growth:
        for w in (1,2,3,6,7,8):
            check(CACHE/'routes'/f'Base{w}',w)
    if args.growth:
        check(CACHE/'growth'/'Base6',6)
