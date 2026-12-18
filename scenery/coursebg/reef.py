"""Reproject the Wii shallows and the 1-4 underwater alcove onto Gold's seven parallax groups."""
import struct
import backdrops as b

ARCHIVES=('bgA_4D02.arc','bgB_4D02.arc')

def meshes(data):
    def u(p): return struct.unpack_from('<I',data,p)[0]
    def rel(p): return p+struct.unpack_from('<i',data,p)[0]
    stop=min(page.offset for page in b.pages(data).values())
    for k in range(0,stop-64,4):
        if data[k+4:k+8]!=b'SOBJ' or u(k)!=0x10000001: continue
        buf=rel(rel(k+60))
        first=rel(buf+24)
        stride=u(buf+36)
        size=u(buf+20)
        subset=rel(rel(k+48))
        face=rel(rel(subset+16))
        desc=rel(rel(face+4))
        yield range(first,first+size,stride),rel(desc+12),u(desc),u(desc+8)


def rays(data, shape, source):
    """Keep the native animated light sampler and import the ten GX shafts."""
    name,image,s,t,verts,faces=source.draw[0]
    points,indices,itype,n=shape
    if (name,s,t,len(verts),len(faces),itype,points.step)!=(
            'mt_Hikari',1,0,60,40,0x1403,24):
        raise ValueError('Unexpected 1-4 light geometry')
    # The two games use the same B_light_8ia mask. The native ETC1A4
    # alpha is within one level of its Wii IA8 counterpart. Preserve the
    # native stereo animation in place of the second haze sampler.
    if source.images['B_light_8ia']!=image:
        raise ValueError('Unexpected shaft texture')
    # Gold's single 2560-unit stage strip has space for five full copies
    # of the 720-unit patch. Each copy uses the original corner opacity.
    # Unused face records form zero-area triangles on the first vertex.
    index=[]
    if len(points)<5*len(verts) or n<30*len(faces):
        raise ValueError('Insufficient room for the sea shafts')
    for j in range(5):
        base=j*len(verts)
        for i,((x,y,z),_,rgba,(u,v),*_) in enumerate(verts):
            # The Dolphin reference places the point of entry just below
            # the surface and the soft end near the deep coral shelf.
            struct.pack_into('<5f4B',data,points[base+i],
                             x+720*j-456,169+(y-33)*1.29,(z+24)*.7,
                             u,(1-v)*.2,255,255,145,min(255,round(1.7*rgba[3])))
        for a,c,d in faces:
            index.extend((base+a,base+d,base+c))
    raw=struct.pack('<%dH'%len(index),*index)
    data[indices:indices+n]=raw+bytes(n-len(raw))


def reproject(path,shore,far):
    data=bytearray(path.read_bytes())
    shapes=list(meshes(data))
    if [(len(v),v.step,n)for v,_,_,n in shapes]!=[
        (4,20,6),(4,20,6),(86,32,222),(16,20,24),(65,36,150),
        (52,36,78),(76,20,114),(432,24,1944),(4,20,6),(4,20,6)]:
        raise ValueError("Unexpected Suichu geometry")
    def planes(i,regions):
        v,index,itype,n=shapes[i]
        if itype!=0x1401: raise ValueError('Expected byte indices')
        tris=bytearray(n)
        for j,(x,y,z,w,h,u0,u1) in enumerate(regions):
            o=4*j
            for q,(s,t) in enumerate(((0,0),(1,0),(0,1),(1,1))):
                dst=v[o+q]
                struct.pack_into('<3f',data,dst,x+w*s,y+h*t,z)
                if v.step>=32: struct.pack_into('<3f',data,dst+12,0,0,1)
                if v.step==36: struct.pack_into('<4B',data,dst+32,255,255,255,255)
                struct.pack_into('<2f',data,dst+(24 if v.step>=32 else 12),u1 if s else u0,t)
            tris[6*j:6*j+6]=bytes(o+q for q in (1,2,0,1,3,2))
        if len(tris)!=n: raise ValueError('Reached Suichu triangle limit')
        data[index:index+n]=tris
    # The original native material tint compensates for Gold's sand-bank
    # artwork. The two Wii layers already contain their own lighting.
    for off,expected in ((0x11c8,0x00deed8c),(0x1c00,0x00ffbf8a),
                         (0x211c,0x00d4ffff),(0x2638,0x00d4ffff)):
        if data[off+4:off+8]!=b'MTOB' or struct.unpack_from('<I',data,off+0xe8)[0]!=expected:
            raise ValueError('Unexpected Gold coral material')
        struct.pack_into('<4f',data,off+0x74,1.,1.,1.,0.)
        struct.pack_into('<I',data,off+0xe8,0x00ffffff)
    for i in (1,3,5,6): planes(i,())
    planes(0,[(-512,-105,0,3584,197,.33,.67)])
    if shore:
        # The taller formation is on the right of the school at the
        # entrance. The opposite shelf sits behind the start of the gap.
        planes(2,[(x-99,-29,0,198,164,0,1) for x in range(-250,2650,378)])
        planes(4,[(x-95,-29,0,190,164,0,1) for x in range(-61,2660,378)])
        rays(data,shapes[7],far)
    else:
        planes(2,[(x-87,-29,0,174,164,0,1) for x in range(-65,2690,378)])
        planes(4,[(x-87,-29,0,174,164,0,1) for x in range(-254,2690,378)])
        for dst in shapes[7][0]:
            x,y=struct.unpack_from('<ff',data,dst)
            struct.pack_into('<ff',data,dst,x-180,267+(y-218.1)*337/197)
    planes(8,[(-512,-70,0,3584,350 if shore else 376,-1,3.66666)])
    planes(9,[])
    pages=b.pages(data)
    stereo=pages['dv_Suichu_Sango1Volume3D']
    target=pages['dv_Suichu_Sango1Volume3Dctex']
    if stereo.size!=target.size: raise ValueError('Unexpected stereo page')
    data[target.offset:target.offset+target.size]=data[stereo.offset:stereo.offset+stereo.size]
    path.write_bytes(data)
    return path

def make(alias,code):
    shore=code=='4D02'
    atlas=[]
    near=b.ModelSource('bgA_'+code,atlas,ARCHIVES)
    far=b.ModelSource('bgB_'+code,atlas,ARCHIVES)
    def island(first,cx,scale,style):
        band=b.Band(256,256)
        def project(x,y,z):
            return 128+(x-cx)*scale,68-y*1.31+(z-410)*.24+max(0,-y-75)*.85,z+y*.1
        band.project(near,range(first,first+6),style,project)
        return band

    base=b.Band(256,256)
    ceiling=b.Band(256,128)
    def floor(x,y,z): return 128+x*256/720,128-y,z
    base.project(far,[4,6,7] if shore else [3],0,floor)
    base.project(far,[1],33,floor)
    if shore:
        ceiling.project(far,[4,6,7],0,lambda x,y,z: (128+x*256/720,(128-y)*128/97,z))
    else:
        ceiling.project(far,[4],0,lambda x,y,z: (128+x*256/720,(383-y)*.5,z))
    # Reuse the nearest sheet for the depth veil. Its vertex alpha
    # swallows the bottom edges of both coral formations before the waterline.
    veil=b.Band(128,256)
    veil.project(near,[12,13],0,lambda x,y,z: (64+x*128/720,(-30-y)*1.57,z))
    a=island(0,-176,1.39,31)
    output=b.generate('Suichu',alias,atlas,{
        'Back0':(base,.74), 'suimen0':(ceiling,.65),
        'CoralRock0':(a,.81), 'Sango0':(a,.81), 'Sango1':(veil,.44),
        'Sango2':(island(6,176,1.27,30),.81),
    })
    return reproject(output,shore,far)

def build():
    return [make('WReefs','4D02'),make('WAtoll','0502')]
