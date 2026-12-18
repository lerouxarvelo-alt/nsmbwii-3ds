"""Extend the game's own reserve icon group and reuse its native transforms."""
from hashlib import sha256
from struct import pack,unpack_from,pack_into
from hud import word,half,pad,section

SOURCE='70d0e3ab5c0ae233addca6c55dcbf31e16aeced5720b9bff24e70c4e6ca147b2'
BOXES=(b'BoxIce',b'BoxPeng',b'BoxProp')

def iceflower(src):
    # Retain the original 64x64 RGBA4 icon, including eyes, stem and alpha.
    assert len(src)==8232 and src[-40:-36]==b'CLIM' and half(src,len(src)-8)==8
    out=bytearray(src)
    for offset in range(0,8192,2):
        v=half(src,offset)
        r,g,b,a=(v>>12,(v>>8)&15,(v>>4)&15,v&15)
        if not a or r<g or r<b+3 or r<5:continue
        # Orange petals become blue and yellow petals become cyan.
        nr=max(b,round(.25*r))
        ng=min(15,round(.42*r+.72*g))
        nb=r
        pack_into('<H',out,offset,nr<<12|ng<<8|nb<<4|a)
    return bytes(out)

def table(data,base):
    offsets=[]
    pos=base+4*len(data)
    for item in data:
        offsets.append(pack('<I',pos))
        pos+=len(item)
    return b''.join(offsets+data)

def layout(c):
    assert c[:4]==b'CLYT'
    q=20
    parts=[]
    for _ in range(half(c,16)):
        n=word(c,q+4)
        parts.append(c[q:q+n])
        q+=n
    a=parts[1]
    assert a[:4]==b'txl1' and half(a,8)==7
    textures=[a[12+word(a,12+4*i):].split(b'\0')[0]+b'\0' for i in range(7)]
    textures.extend(n+b'.bclim\0' for n in BOXES)
    parts[1]=section(b'txl1',pack('<I',len(textures))+pad(table(textures,0)))
    a=parts[2]
    assert a[:4]==b'mat1' and half(a,8)==14
    offsets=[word(a,12+i*4) for i in range(14)]+[len(a)]
    mats=[a[i:j] for i,j in zip(offsets,offsets[1:])]
    assert parts[15][12:21]==b'P_Item_00' and parts[16][:4]==b'pae1'
    pictures=[]
    for idx,name in enumerate(BOXES):
        for ref in [14,15]:
            pic=bytearray(parts[ref])
            key=name+(b'S' if ref==14 else b'')
            mat=bytearray(mats[half(pic,92)])
            assert half(mat,52)==5
            mat[:20]=key.ljust(20,b'\0')
            pack_into('<H',mat,52,7+idx)
            pic[8]&=~1
            pic[12:28]=key.ljust(16,b'\0')
            pack_into('<H',pic,92,len(mats))
            mats.append(bytes(mat))
            pictures.append(bytes(pic))
    parts[2]=section(b'mat1',pack('<I',len(mats))+table(mats,12))
    parts[16:16]=pictures
    out=bytearray(c[:20]+b''.join(parts))
    pack_into('<IH',out,12,len(out),len(parts))
    return bytes(out)

def make(data,ui):
    if sha256(data).hexdigest()!=SOURCE:raise ValueError('Expected USA Gold StockIcon.arc')
    nodes=[list(unpack_from('<3I',data,28+12*i)) for i in range(33)]
    names=data[28+len(nodes)*12:28+word(data,20)]
    files={i:data[pos:pos+size] for i,(name,pos,size) in enumerate(nodes) if not (name>>24)}
    files[19]=layout(files[19])
    for n in BOXES:
        name=n.decode()+'.bclim'
        content=iceflower(files[27]) if n==b'BoxIce' else (ui/name).read_bytes()
        assert len(content)==8232
        files[len(nodes)]=content
        nodes.append([len(names),0,0])
        names+=(name+'\0').encode('utf-16-le')
    for d in (0,1,20):nodes[d][2]=len(nodes)
    length=len(nodes)*12+len(names)
    out=bytearray(pad(data[:28]+bytes(len(nodes)*12)+names,128))
    start=len(out)
    for i,blob in files.items():
        out=bytearray(pad(out,128))
        nodes[i][1:]=[len(out),len(blob)]
        out+=blob
    for i,node in enumerate(nodes):pack_into('<3I',out,28+12*i,*node)
    pack_into('<4I',out,12,len(out),28,length,start)
    return bytes(out)

MAP_SOURCE='051e741f9fdd20b8f01fce6b9ceeff1adf3ab43bf4f65c8091339a9b9834cb00'
def small(icon):
    """Half-size RGBA4 map tile, averaging only covered samples."""
    def offset(x,y,width):
        def morton(i):return (i&1)|((i&2)<<1)|((i&4)<<2)
        return 2*(((y>>3)*(width>>3)+(x>>3))*64+morton(x)+2*morton(y))
    pixels=bytearray(2048)
    for y in range(32):
        for x in range(32):
            samples=[half(icon,offset(x*2+i,y*2+j,64)) for i in (0,1) for j in (0,1)]
            a=sum(c&15 for c in samples)
            if a==0:continue
            v=(a+2)//4
            for k in (4,8,12):
                v|=round(sum(((c>>k)&15)*(c&15) for c in samples)/a)<<k
            pack_into('<H',pixels,offset(x,y,32),v)
    footer=bytearray(icon[-40:])
    pack_into('<I',footer,12,2088)
    pack_into('<HH',footer,28,32,32)
    pack_into('<I',footer,36,2048)
    return bytes(pixels+footer)

def map_icon(data,stock,ui):
    if sha256(data).hexdigest()!=MAP_SOURCE or sha256(stock).hexdigest()!=SOURCE:
        raise ValueError('Expected Gold MapSceneTop.arc and StockIcon.arc')
    nodes=[list(unpack_from('<3I',data,28+12*i)) for i in range(17)]
    names=data[28+len(nodes)*12:28+word(data,20)]
    files={i:data[pos:pos+size] for i,(name,pos,size) in enumerate(nodes) if not (name>>24)}
    c=files[8]
    assert c[:4]==b'CLYT'
    q=20
    parts=[]
    for _ in range(half(c,16)):
        n=word(c,q+4)
        parts.append(c[q:q+n])
        q+=n
    a=parts[1]
    assert a[:4]==b'txl1' and half(a,8)==6
    textures=[a[12+word(a,12+4*i):].split(b'\0')[0]+b'\0' for i in range(6)]
    a=parts[3]
    assert a[:4]==b'mat1' and half(a,8)==31
    offsets=[word(a,12+i*4) for i in range(31)]+[len(a)]
    mats=[a[i:j] for i,j in zip(offsets,offsets[1:])]
    assert parts[101][12:25]==b'P_ItemBase_00' and parts[107][:4]==b'pae1'
    pictures=[]
    for key in BOXES:
        pic=bytearray(parts[101])
        mat=bytearray(mats[20])
        name=b'Map'+key
        mat[:20]=name.ljust(20,b'\0')
        pack_into('<H',mat,52,len(textures))
        tex=name+b'.bclim'
        textures.append(tex+b'\0')
        pic[8]&=~1
        pic[12:28]=name.ljust(16,b'\0')
        pack_into('<ff',pic,36,0,1)
        pack_into('<ff',pic,68,26,26)
        pack_into('<H',pic,92,len(mats))
        mats.append(bytes(mat))
        pictures.append(bytes(pic))
        src=iceflower(stock[0x8180:0x8180+8232]) if key==b'BoxIce' else (ui/(key.decode()+'.bclim')).read_bytes()
        files[len(nodes)]=small(src)
        nodes.append([len(names),0,0])
        names+=(tex.decode()+'\0').encode('utf-16-le')
    parts[1]=section(b'txl1',pack('<I',len(textures))+pad(table(textures,0)))
    parts[3]=section(b'mat1',pack('<I',len(mats))+table(mats,12))
    parts[107:107]=pictures
    c=bytearray(c[:20]+b''.join(parts))
    pack_into('<IH',c,12,len(c),len(parts))
    files[8]=bytes(c)
    for d in (0,1,9):nodes[d][2]=len(nodes)
    length=len(nodes)*12+len(names)
    out=bytearray(pad(data[:28]+bytes(len(nodes)*12)+names,128))
    start=len(out)
    for i,blob in files.items():
        out=bytearray(pad(out,128))
        nodes[i][1:]=[len(out),len(blob)]
        out+=blob
    for i,node in enumerate(nodes):pack_into('<3I',out,28+12*i,*node)
    pack_into('<4I',out,12,len(out),28,length,start)
    return bytes(out)
