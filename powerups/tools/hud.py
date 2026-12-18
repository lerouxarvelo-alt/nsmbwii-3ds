"""Add two native picture panes to a locally extracted Gold HUD layout."""
from pathlib import Path
from struct import pack,unpack_from,pack_into
import hashlib,sys
def word(b,n):return unpack_from('<I',b,n)[0]
def half(b,n):return unpack_from('<H',b,n)[0]
def pad(b,n=4):return b+bytes((-len(b))%n)
def section(tag,b):return tag+pack('<I',len(b)+8)+b
def hud(b,hidden=False):
    assert b[:4]==b'CLYT'
    parts=[]
    q=20
    for _ in range(half(b,16)):
        k=word(b,q+4)
        parts.append(b[q:q+k])
        q+=k
    names=[b'FrostKey',b'FrostPick']
    a=parts[1]
    assert a[:4]==b'txl1' and half(a,8)==3
    tt=[a[12+word(a,12+i*4):].split(b'\0')[0] for i in range(3)]+[b'FrostPad.bclim']
    def tab(items,offset):return b''.join(pack('<I',offset+4*len(items)+sum(map(len,items[:i]))) for i in range(len(items)))+b''.join(items)
    parts[1]=section(b'txl1',pack('<I',len(tt))+pad(tab([n+b'\0' for n in tt],0)))
    a=parts[3]
    assert a[:4]==b'mat1' and half(a,8)==14
    ix=[word(a,12+4*i) for i in range(14)]+[len(a)]
    mats=[a[u:v] for u,v in zip(ix,ix[1:])]
    for i,n in enumerate(names):
        m=bytearray(mats[6])
        assert half(m,52)==2
        m[:20]=n.ljust(20,b'\0')
        pack_into('<H',m,52,3)
        mats.append(bytes(m))
    parts[3]=section(b'mat1',pack('<I',len(mats))+tab(mats,12))
    base=next(a for a in parts if a[:4]==b'pic1' and half(a,92)==8)
    assert parts[-2][:4]==b'pae1'
    for i,n in enumerate(names):
        pic=bytearray(base)
        pic[8]=1
        pic[12:28]=n.ljust(16,b'\0')
        x,y,w,h=[(98,152,128,29),(-320,175,180,126)][i]
        # During a Star House introduction the scene layout is drawn before
        # the player exists. Keep the button hidden until the session starts.
        if hidden:x=-320
        pack_into('<ff',pic,36,x-160,120-y)
        pack_into('<ff',pic,68,w,h)
        pack_into('<H',pic,92,14+i)
        coords=((224,0,224,128,195,0,195,128),(0,0,180,0,0,126,180,126))[i]
        pack_into('<8f',pic,96,*(v/(128 if j&1 else 256) for j,v in enumerate(coords)))
        parts.insert(-2,bytes(pic))
    r=bytearray(b[:20]+b''.join(parts))
    pack_into('<IH',r,12,len(r),len(parts))
    return r
def make(data,ui,hidden=False):
    if hashlib.sha256(data).hexdigest()!='33d52076ff2110051dccc8386f702d78dfea14b1c97fadd19d9107d58c6a6b7e':raise ValueError('Expected PlaySceneInfoMeter.arc from Gold USA')
    files=[hud(data[0x160:0x120c],hidden),data[0x1280:0x112a8],data[0x11300:0x12328],data[0x12380:0x143a8]]
    nodes=[list(unpack_from('<III',data,28+i*12)) for i in range(8)]
    names=data[124:28+word(data,20)]
    for n in ['FrostPad']:
        name=n+'.bclim'
        nodes.append([len(names),0,0])
        names+=(name+'\0').encode('utf-16-le')
        files.append((ui/name).read_bytes())
    for i in (0,1,4):nodes[i][2]=len(nodes)
    offset=len(nodes)*12+len(names)
    start=(28+offset+127)&~127
    out=bytearray(pad(data[:28]+bytes(len(nodes)*12)+names,128))
    for i,f in zip([3,5,6,7,8],files):
        out=bytearray(pad(out,128))
        nodes[i][1:]=[len(out),len(f)]
        out+=f
    for i,node in enumerate(nodes):pack_into('<III',out,28+12*i,*node)
    pack_into('<IIII',out,12,len(out),28,offset,start)
    return out
if __name__=='__main__':
    src,ui,dst=map(Path,sys.argv[1:])
    res=make(src.read_bytes(),ui)
    dst.parent.mkdir(exist_ok=True,parents=True)
    with dst.open('xb') as out:out.write(res)
