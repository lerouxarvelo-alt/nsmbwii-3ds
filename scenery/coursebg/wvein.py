"""Project the source's scrolling 0302 crystal caverns.

The long cave and the higher switch vault need parallax beyond the first
screen. Both native wall slots support UV repeat and have their own scroll
ratios. Retain complete 720-unit source sections across the repeated seam.
"""
from struct import pack_into

from backdrops import Band, ModelSource, generate
from wdeep import streams


def loop_geometry(data):
    # Keep the same layer coordinates as the one-screen view. The scrolling
    # material samples the entire stage width from unwrapped coordinates.
    for i,(material, start, stride, index, length) in enumerate(streams(data)):
        px, py = ((.61, .77), (.68, .81))[i]
        origin_x, origin_y = -1 - 88*px, -52.8*py
        period, phase = ((850., .22), (732., .18))[i]
        data[index:index+length] = bytes(length)
        pack_into('<6H' if i==0 else '<6B',data,index,0,1,2,2,1,3)
        for j,(x,y) in enumerate(((-128,454),(-128,-172),(3272,454),(3272,-172))):
            pos=start+j*stride
            pack_into('<3f',data,pos,x,y,0)
            if stride==36:
                pack_into('<3f',data,pos+12,0,0,1)
            u=phase+(x-origin_x)/period
            v=.5+(y-origin_y-148.8)/444
            pack_into('<2f4B',data,pos+stride-12,u,v,255,255,255,255)
        pack_into('<3f',data,material+0x74,.5,.5,.5)
        pack_into('<3B',data,material+0xe8,128,128,128)


def build():
    atlas=[]
    near=ModelSource('bgA_0302',atlas)
    far=ModelSource('bgB_0302',atlas)
    surface=Band(512,256)
    walls=Band(256,128)
    def rock(x,y,z):
        # Both ends share x, independent of depth, so they meet at wrap.
        scale=.91/(1-z*.00044)
        return (x+360)*512/720, 129-y*.62*scale, z
    def deep(x,y,z):
        return (x+360)*256/720, 65-y*.29/(1-z*.00055), z
    def shaft(x,y,z):
        return (x+360)*256/720, 64-.29*y, z

    surface.project(near,[1,2],121,rock)
    surface.project(near,[0],120,rock)
    walls.project(far,[2,3],124,deep)
    walls.project(far,[1],122,deep)
    walls.project(far,[0],123,shaft)
    columns=Band(32,128)
    columns.quad(far.images['B_chika_hashira1'],(0,0,32,128))
    lower=Band(256,256)
    lower.quad(far.images['B_chika_iwa2'],(0,0,256,256))
    back=Band(128,128)
    back.quad(far.images['B_chika_iwa2'],(0,0,128,128))
    target=generate('Chika','WVein',atlas,{
        'Wall00':(surface,.72), 'Wall01':(walls,.68),
        'Wall02':(lower,.64), 'Hasira':(columns,.82), 'BackGround':(back,.8)})
    data=bytearray(target.read_bytes())
    loop_geometry(data)
    target.write_bytes(data)
    return target


if __name__=='__main__':
    build()
