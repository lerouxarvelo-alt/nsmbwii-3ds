"""The two skies in 1-5. Leaves the original Gold Sora assets untouched."""
from math import floor
import struct

import backdrops as b
from reef import meshes


ARCHIVES = ('bgA_4502.arc', 'bgB_4502.arc', 'bgA_5202.arc', 'bgB_5202.arc')
# DistantViewMgr applies each pair to a displacement from its lower left
# camera position. An offset of 1 locks the sky to the screen.
NEAR = 59/56
FAR = 31/28
# ScrollA through F are spaced evenly according to the number of active
# groups. Group C is absent in 4502. 5202 includes C and places B offscreen.
def tracks(bonus):
    f = 1 - FAR/8
    if bonus:
        return (1-NEAR/6, f, 1-NEAR*3/16, 1-NEAR/4, f, 1-NEAR*5/24, 1-NEAR*7/48)
    return (1-NEAR*7/40, f, 1-NEAR/5, 1-NEAR/4, f, 1-NEAR*9/40, 1-NEAR*3/20)
SORA_SHAPES = ((66,20,192), (100,32,372), (24,32,36), (62,20,180),
               (4,20,6), (69,20,123), (4,20,6), (12,20,18))


def cloud_rows(code):
    """Read each of the original horizontal cuts, including shared UV indices.

    These assets feed the same position to two or three GX texture stages.
    The ordinary CourseModel shape reader handles one stage, so decode just
    these strips here. The outermost vertices fade where two tiles meet.
    """
    key = 'bgA_' + code
    data = b.wii.load_wii(b.OBJECT / (key+'.arc'))['g3d/'+key+'.brres']
    b.mesh.load(data)
    items = list(b.brres(data))
    helper = b.Scene(0)
    helper.textures(items, key)
    masks = {name: raw for (_,name),raw in helper.tex.items()}
    base = next(a for g,n,a in items if g.startswith('3D'))
    model = b.CourseModel(base)
    rows = []
    for mat, idx, _, _ in model.calls():
        _, tex = model.material(mat)
        p = model.group[10][idx][1]
        lo,hi = b.get(p+12,'2I')
        if lo != 0x5400 or hi not in (10,42):
            raise ValueError('Unexpected cloud vertex layout')
        indices = b.get(p+72,'8h')
        positions = model.data(2, indices[0])
        uv = model.data(5, indices[4])
        color = model.data(4, indices[2])
        at = p+36+b.get(p+44,'I')[0]
        end = at + b.get(p+40,'I')[0]
        cuts = {}
        while at < end and data[at] == 0x98:
            count = b.get(at+1,'H')[0]
            at += 3
            for _ in range(count):
                pi,_,_,ui = b.get(at,'4B')
                at += 6 if hi == 42 else 5
                x,y,z = positions[pi]
                if abs(x) == 360:
                    cuts.setdefault(y,{})[x] = uv[ui]
        sides = sorted(cuts)
        if len(sides)%2:
            raise ValueError('Truncated cloud strip')
        for y0,y1 in zip(sides[::2],sides[1::2]):
            left,right = cuts[y0][-360][0], cuts[y0][360][0]
            repeat = round(right-left)
            if repeat not in (2,3) or abs(right-left-repeat) > .001:
                raise ValueError('Unexpected cloud repeat')
            rows.append((tex[0][0], idx, y0, y1, left, repeat, max(c[3] for c in color)))
    return masks, rows


def white_mask(atlas, source, weight):
    """Combine the IA8 opacity and luminance passes for a Gold cloud."""
    data = bytearray(source)
    w,h,fmt,n,pal,_ = struct.unpack_from('<6I',data)
    if fmt != 3 or n != w*h*2:
        raise ValueError('Expected an IA8 cloud mask')
    for p in range(24,24+n,2):
        a, light = data[p:p+2]
        data[p] = round(a*weight)
        data[p+1] = min(255,226+light//4)
    atlas.append(bytes(data))
    return len(atlas)-1


def sky_ramp(atlas, source, bonus):
    """Translate the course's checkerboard haze into a vertical colour ramp.

    Bake colours before the Gold lighting pass. The horizon behind the
    4502 mountains and the more distant upper clouds use different palettes.
    """
    w,h,fmt,n,_,_ = struct.unpack_from('<6I',source)
    if (w,h,fmt) != (8,512,1):
        raise ValueError('Expected the 8x512 I8 sky mask')
    palette = (((0,6,115),(0,31,172),(24,139,213),(134,187,236),(190,209,244))
               if bonus else
               ((30,72,131),(38,98,171),(52,129,211),(113,196,246),(176,222,248),
                (198,230,249),(164,216,229),(121,183,212)))
    raw = bytearray()
    for y0 in range(0,128,4):
        for x0 in (0,4):
            pixels = []
            for y in range(y0,y0+4):
                f = y*(len(palette)-1)/127
                if not bonus:
                    # The first and last bands have a lower texel density.
                    # Keep the source ramp continuous at both joins.
                    f = (y/20*1.22+.95 if y<20 else
                         2.17+(y-20)*.0368 if y<120 else 5.85+(y-120)*.1)
                i = min(len(palette)-2,floor(f))
                for x in range(x0,x0+4):
                    sample = source[24+32*y+8*(y%4)+x]
                    rgb = [max(0,min(255,round(a+(c-a)*(f-i)+(sample-128)/100)))
                           for a,c in zip(palette[i],palette[i+1])]
                    pixels.append((255,*rgb))
            raw.extend(c for pix in pixels for c in pix[:2])
            raw.extend(c for pix in pixels for c in pix[2:])
    atlas.append(struct.pack('<6I',8,128,6,len(raw),0,0)+raw)
    return len(atlas)-1



def mist(atlas,image):
    """The Wii lower veil mixes a cool base with white, not black."""
    w,h,fmt,n,_,_ = struct.unpack_from('<6I',image)
    if fmt != 3:
        raise ValueError('Expected a Wii IA8 bank')
    pixels = bytearray()
    for tile in range(24,24+n,32):
        voxels = []
        for at in range(tile,tile+32,2):
            a,luma = image[at:at+2]
            voxels.append((round(.86*a),177+round(.25*luma),
                           218+round(.11*luma),235+round(.06*luma)))
        for start in (0,2):
            pixels.extend(c for v in voxels for c in v[start:start+2])
    atlas.append(struct.pack('<6I',w,h,6,len(pixels),0,0)+pixels)
    return len(atlas)-1


def paint(code,atlas):
    bonus = code == '5202'
    masks,rows = cloud_rows(code)
    far = b.ModelSource('bgB_'+code,atlas,ARCHIVES)
    upper = b.Band(256,128)
    middle = b.Band(128,32)
    wisps = b.Band(512,128)
    for band in (upper,middle):
        for mask,a in [('kumoA5',.79),('kumoA5_b',.61)]:
            band.quad(white_mask(atlas,masks[mask],a),(0,0,band.width,band.height))
    height = 32 if bonus else 92
    wisps.quad(white_mask(atlas,masks['kumoA6'],.9),(0,0,512,height))
    horizon = b.Band(256,256)
    ramp = b.Band(256,128)
    image = sky_ramp(atlas,atlas[far.images['Mi_soraAmi']],bonus)
    ramp.quad(image,(0,0,256,128))
    if bonus:
        # One period of the 5202 cloud bank. Retain the nonlinear V
        # interpolation authored into its four horizontal cuts, cropping
        # well below the bottom of the room. The sky behind it is static.
        horizon.quad(image,(0,0,256,256))
        wisps.project(far,[1],0,
            lambda x,y,z: ((x+360)*1024/721,36+(88-y)*92/248,z),
            (0,36,512,128))
    else:
        # Store the complete 512-column landscape in two rows. Reserve a
        # thin band on each side of the hills for the distant sky. These
        # bands extend well beyond the camera at either zoom.
        for j in (0,1):
            horizon.quad(image,(0,128*j,256,128),depth=-1500)
            horizon.project(far,[2],0,
                lambda x,y,z: ((x+360)*512/720-256*j,
                               128*j+20+(58.41-y)*100/186.41,z),
                (0,128*j+20,256,128*j+120))
        # Both mist strips share one source texture and move on distinct
        # Sora material tracks. The foreground one moves twice as fast.
        texture = mist(atlas,atlas[far.images['Mi_sora_kumoNohara']])
        name,_,s,t,v,f = far.draw[1]
        far.draw[1] = name,texture,s,t,v,f
        wisps.project(far,[1],0,
            lambda x,y,z: ((x+360)*512/720,96+(-80.09-y)*32/86.16,z),
            (0,96,512,128))
    return rows, {'Cloud02':(horizon,.44), 'Cloud03':(wisps,.41),
                  'Cloud04':(middle,.4), 'TSmoke01':(upper,.54),
                  'mountain1':(ramp,.49)}


def draw_lists(rows,bonus):
    """Convert the authored layers into Sora's lower-left camera space.

    The two Wii backgrounds store offsets in Y,X order. Their 496-unit
    projection uses a 136-unit half-height. Gold's scrolling reference
    remains 160,96 even after the wider 3DS camera engages.
    """
    planes = [[] for _ in SORA_SHAPES]
    rates = tracks(bonus)
    def origin(joint,x,y,scale):
        return x*scale+160*rates[joint], y*scale+96+40*(1-rates[joint])
    for mask,idx,y0,y1,u,repeat,alpha in rows:
        # A, B, (C), D, E and F move on their own scroll bones.
        group = idx if bonus or idx<2 else idx+1
        layer,joint = ((4,3),(6,5),(6,5),(3,2),(0,0),(7,6))[group]
        # Only B, the duplicate lower A and one copy of C lie entirely
        # outside the single-screen bonus. Retain overscan at both edges.
        if bonus and (y1-350 < -205 or y0-350 > 205):
            continue
        ox,oy = origin(joint,0,-350 if bonus else -20,NEAR)
        x = ox-360*NEAR
        span = 720*NEAR/repeat
        u0 = u+(-640-x)/span
        u1 = u+(2688-x)/span
        v0,v1 = (1/256,255/256) if mask=='kumoA5' else (1-(31.5 if bonus else 91.5)/128,1-.5/128)
        planes[layer].append((-640,2688,oy+y0*NEAR,oy+y1*NEAR,u0,u1,v0,v1))

    x,y = origin(1,0 if bonus else 230,-50 if bonus else 40,FAR)
    if bonus:
        planes[1].append((-640,2688,y-270,y+270,0,1,.005,.995))
        period = 360.5*FAR
        u = (-640-x)/period
        planes[5].append((-640,2688,y-160*FAR,y+88*FAR,u,u+3328/period,
                          .5/128,1-36.5/128))
    else:
        width = 720*FAR
        start = x-width*.5
        # Exact shared seam, with a half-texel inset at the inner atlas cut.
        intervals = ((-244,-128,127,120),(-128,58.41,120,20),(58.41,220,20,1))
        for j in range(-1,3):
            for side in (0,1):
                left = start+(j+side*.5)*width
                for bottom,top,v0,v1 in intervals:
                    planes[1].append((left,left+width*.5,y+bottom*FAR,y+top*FAR,
                                      .5/256,255.5/256,1-side*.5-v0/256,1-side*.5-v1/256))
        for i,phase,top in ((2,0,-80.09),(5,.5,-97.53)):
            u = (-640-start)/width+phase
            planes[i].append((-640,2688,y+(top-86.16)*FAR,y+top*FAR,
                              u,u+3328/width,.5/128,1-96.5/128))
    return planes

def guard_alias(data, alias):
    """A one-key Patricia node compares the high bit of the last letter.

    Changing a final lower-case letter to a digit would select the
    sentinel node, leaving the scene model or its animation unbound.
    """
    label = ('dv_'+alias+'\0').encode('ascii')
    for base in (0x9c,0x1a4,0x1d0):
        if data[base:base+4] != b'DICT':
            raise ValueError('Unexpected Sora dictionary')
        bit,low,high,offset = struct.unpack_from('<IHHI',data,base+28)
        at = base+36+offset
        if (data[at:at+len(label)]!=label or low!=0 or high!=1 or
                bit//8 >= len(label)-1 or not (label[bit//8] & (1<<(bit%8)))):
            raise ValueError('Unsafe Sora dictionary alias '+alias)


def motion(data,bonus):
    """Select the source 6000-frame U periods for both stereo samplers."""
    # The smaller Gold cloud originally repeats twice per UV interval.
    # Use the Wii interval for both stereo samplers and their cached matrices.
    for offset in (0x17c,0x194,0x1d4,0x1ec):
        p = 0x229c+offset
        if struct.unpack_from('<f',data,p)[0] != 2:
            raise ValueError('Unexpected Sora Cloud04 texture scale')
        struct.pack_into('<f',data,p,1)
    for p in (0x5260,0x52c4):
        if struct.unpack_from('<3fI',data,p) != (-2.,6000.,6000.,1):
            raise ValueError('Unexpected Sora Cloud04 animation')
        turns = -5 if bonus else -4
        for q in (p,p+16):
            if struct.unpack_from('<f',data,q)[0] != -2:
                raise ValueError('Unexpected Sora Cloud04 U key')
            struct.pack_into('<f',data,q,turns)

def project(path,rows,bonus):
    data = bytearray(path.read_bytes())
    guard_alias(data, 'WAir' if bonus else 'WSky')
    motion(data,bonus)
    shapes = list(meshes(data))
    if tuple((len(v),v.step,n)for v,_,_,n in shapes)!=SORA_SHAPES:
        raise ValueError('Unexpected Sora shape layout')
    # The two Cloud03 samplers advance the same texture at different
    # rates. TSmoke01 uses alpha and luminance. Route an existing Sora
    # quad group to each of these without enlarging any vertex buffers.
    original = (5,0,1,5,2,6,3,4)
    materials = (2,0,3,2,5,2,4,3)
    priority = (160,45,70,180,230,83,210,140)
    depth = (-160,-720,-550,-120,100,-500,0,-245)
    joint_z = (100,0,0,-200,-264,-580,-622,-757)
    for i,quads in enumerate(draw_lists(rows,bonus)):
        s = 0x9f0+0x88*i
        if (data[s+4:s+8],data[s+24],data[s+28]) != (b'SOBJ',i,original[i]):
            raise ValueError('Unexpected Sora material assignment')
        data[s+28] = materials[i]
        data[s+37] = priority[i]
        v,index,kind,n = shapes[i]
        if kind!=0x1401 or len(quads)*6>n or len(quads)*4>len(v):
            raise ValueError('Sora strip limit exceeded')
        triangles = bytearray(n)
        for j,(left,right,bottom,top,u0,u1,v0,v1) in enumerate(quads):
            for q in range(4):
                dst = v[4*j+q]
                x,u = (right,u1) if q&1 else (left,u0)
                y,t = (top,v1) if q&2 else (bottom,v0)
                struct.pack_into('<3f',data,dst,x,y,depth[i]-joint_z[i])
                if v.step==32:
                    struct.pack_into('<3f',data,dst+12,0,0,1)
                struct.pack_into('<2f',data,dst+v.step-8,u,t)
            triangles[j*6:j*6+6] = bytes(4*j+x for x in (1,2,0,1,3,2))
        data[index:index+n] = triangles
    pages = b.pages(data)
    for source,target in (('Cloud03Volume3D','Cloud03bVolume3D'),
                          ('mountain1Volume3D','mountain1Vjolume3D')):
        a,c = [pages['dv_Sora_'+key] for key in (source,target)]
        if (a.size,a.width,a.height,a.fmt)!=(c.size,c.width,c.height,c.fmt):
            raise ValueError('Unexpected Sora stereo texture')
        data[c.offset:c.offset+c.size] = data[a.offset:a.offset+a.size]
    path.write_bytes(data)
    return path


def make(code,alias):
    atlas = []
    rows,sheets = paint(code,atlas)
    return project(b.generate('Sora',alias,atlas,sheets),rows,code=='5202')


def build():
    return make('4502','WSky'),make('5202','WAir')


if __name__ == '__main__':
    build()
