"""Fit the original World 1 tower walls, trim and lamps to Gold's Toride scene.

The source places lamps 360 units apart. It repeats three rows
as a unit, with only the middle row staggered. Match those periods on
Gold's four live meshes while retaining its depth, scale and light effects.
"""
import math
from struct import pack, pack_into, unpack_from

from backdrops import Band, ModelSource, generate, pages

NEEDED = ('bgA_0202.arc','bgB_0202.arc')


def streams(data):
    def word(at):
        return unpack_from('<I',data,at)[0]
    def rel(at):
        return at+unpack_from('<i',data,at)[0]
    end=min(slot.offset for slot in pages(data).values())
    meshes=[k for k in range(0,end-64,4) if data[k+4:k+8]==b'SOBJ' and word(k)==0x10000001]
    if len(meshes)!=4:
        raise ValueError('Unexpected Toride mesh count')
    out=[]
    for shape,(count,stride) in zip(meshes,((240,20),(1080,32),(154,20),(936,24))):
        buf=rel(rel(shape+60))
        start=rel(buf+24)
        if word(buf+20)!=stride*count or word(buf+36)!=stride or not 0<start<=end-count*stride:
            raise ValueError('Unexpected Toride vertex span')
        out.append(range(start,start+count*stride,stride))
    return out


def fit(data):
    # Wii repeats three rows of sconces. From the plinth up, one
    # straddles the shaft and two sit behind the center of the climb.
    # The Gold model stores pairs of mirrored rows with six lamps each.
    # In the Wii footage 342 foreground units put the next lamp at the
    # same height. That is a 249.5-unit pitch at 73 percent parallax.
    for group, span in enumerate(streams(data)):
        for j, k in enumerate(span):
            x, y = unpack_from('<2f', data, k)
            x = 398 + (x - 287.173)*(360/256.24)
            y = 134 + (y - 119.845)*(499/357.1)
            if group < 2:
                lamp = j // (4 if group == 0 else 18)
                row = (lamp // 12)*2 + lamp % 2
                x += 177*((row % 2) - int(row % 3 != 0))
            pack_into('<2f', data, k, x, y)
            if group == 3:
                # The donor duplicates vertical seams for vertex shading.
                # Transfer the dark stripe to the matching row's pillar
                # without pulling adjacent wall vertices apart.
                dark = not data[k+20]
                side = abs(x % 360 - 38) < 2
                if side or abs(x % 360 - 218) < 2:
                    row = round((y+15)/246.5)
                    if row % 2 != int(dark != side):
                        row -= 1
                    dark = side == (row % 3 == 0)
                rgb = (26, 30, 29) if dark else (174, 180, 207)
                pack_into('<4B', data, k+20, *rgb, 255)


def _halo(data, source):
    """Convert the 64x64 Wii glow into Gold's additive 32x32 RGB565 card."""
    if unpack_from('<4I', source) != (64, 64, 3, 8192) or len(source) != 8216:
        raise ValueError('Unexpected tower glow texture')
    page = pages(data)['dv_Toride_Light01']
    if (page.width, page.height, page.fmt, page.size) != (32, 32, 3, 2048):
        raise ValueError('Unexpected native tower glow page')
    def intensity(x, y):
        # GX IA8 is stored in row-major 4x4 groups.
        sample = ((y//4)*16+x//4)*16 + (y%4)*4 + x%4
        a, v = source[24+sample*2:26+sample*2]
        return a*v/(255*255)
    def spread(x):
        return (x & 1) | ((x & 2) << 1) | ((x & 4) << 2)
    for y in range(32):
        for x in range(32):
            value = .25*sum(intensity(x*2+j, (31-y)*2+k)
                            for k in range(2) for j in range(2))
            pixel = (round(6*value) << 11) | (round(4*value) << 5) | round(value)
            sample = ((y//8)*4+x//8)*64 + spread(x) + 2*spread(y)
            pack_into('<H', data, page.offset+sample*2, pixel)


def _light(atlas,image,palette):
    # The flame and flare ramp are IA8. Keep their original opacity and
    # add the amber emission carried by Gold's animated lamp material.
    raw=atlas[image]
    w,h,fmt,size,kind,plen=unpack_from('<6I',raw)
    if (fmt,size,plen)!=(3,w*h*2,0) or len(raw)!=size+24:
        raise ValueError('Expected a GX IA8 glow')
    rgb=bytearray()
    for start in range(24,24+size,32):
        block=bytearray(64)
        for j in range(16):
            a,v=raw[start+2*j:start+2*j+2]
            r,g,b,t=palette(v/255)
            block[2*j:2*j+2]=bytes((round(a*t),round(r)))
            block[32+2*j:34+2*j]=bytes((round(g),round(b)))
        rgb+=block
    atlas[image]=pack('<6I',w,h,6,len(rgb),0,0)+rgb


def _project(band,source,index,screen,clip,mode=92):
    """Light the relief on its own vertices before baking the surface."""
    _,image,s,t,verts,triangles=source.draw[index]
    def vertex(v):
        p,n,rgba,uv=v[:4]
        x,y,z=p
        if mode==92:
            r,g,b,a=rgba
            # Toride is a dark green room. The portion beside the wick
            # catches its amber light, most prominently on the stone rim.
            slant=.36 + .19*max(n[1],0.)
            lamp=math.exp(-((x+180)**2+(y-20)**2)/1100) if index in (0,10) else 0.
            rgba=(min(255,round(r*(slant+1.09*lamp))),min(255,round(g*(slant+.56*lamp))),round(b*slant),a)
        return screen(x,y,z),n,uv,rgba
    band.add(image,s,t,mode,[vertex(v)for v in verts],triangles,clip)


def _near(atlas,source):
    _light(atlas,source.images['B_toride_candlefire'],lambda v:(194,42+86*v,28+43*v*v,.69))
    _light(atlas,source.images['B_toride_candlelight'],lambda v:(182*v,95*v,40*v,.24))
    pillars=Band(256,256)
    # Center column and two cross-sections, laid out within the same
    # three UV islands the native model samples from its 3D material.
    screen=lambda x,y,z:(59+(x+180)*1.65,126-y*1.13,z)
    box=(0,0,118,256)
    _project(pillars,source,0,screen,box)
    _project(pillars,source,10,lambda x,y,z:(*screen(x,y,z)[:2],z+32),box)
    _project(pillars,source,14,lambda x,y,z:(*screen(x,y,z)[:2],z+40),box,0)
    _project(pillars,source,18,lambda x,y,z:(*screen(x,y,z)[:2],z+52),box,0)
    _project(pillars,source,0,lambda x,y,z:(118+(y-69)*1.95,128+(x+180)*1.98,z),(118,0,194,256))
    _project(pillars,source,0,lambda x,y,z:(201+(y+121)*1.59,128+(x+180)*2.25,z),(195,0,256,256))
    # The top and bottom of the repeating crossbeam use separate
    # halves of a 256 x 128 texture in the native shader.
    seam=Band(256,128)
    for line in (0,64):
        for yoff in (0,256):
            _project(seam,source,4,lambda x,y,z:((x+180)*256/360,line+45+(99-y-yoff)*.75,z),(0,line,256,line+64))
    return pillars,seam


def build():
    atlas=[]
    far=ModelSource('bgB_0202',atlas,NEEDED)
    band=Band(256,256)
    band.quad(far.images['B_toride_back_wall'],(0,0,256,256))
    # Blend the same fog over both eyes before compressing the masonry.
    haze=pack('<6I',4,4,6,64,0,0)+bytes((130,47))*16+bytes((57,45))*16
    band.quad(len(atlas),(0,0,256,256),depth=1)
    atlas.append(haze)
    source=ModelSource('bgA_0202',atlas,NEEDED)
    glow = atlas[source.images["B_toride_candlelight"]]
    pillar,seam=_near(atlas,source)
    path=generate('Toride', 'WStone', atlas, {
        'Backwall': (band, 1.0),
        'Piller2': (pillar, 1.1),
        'Piller1': (seam, 1.0),
    })
    model=bytearray(path.read_bytes())
    fit(model)
    _halo(model, glow)
    path.write_bytes(model)
    return path


if __name__ == '__main__':
    build()
