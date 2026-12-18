"""Add native 3DS picture panes without changing the retail animation bindings."""
from struct import unpack_from,pack_into,pack
from pathlib import Path
import subprocess,sys,json,os,shlex,shutil
S=Path(__file__).resolve().parent
BASE=S.parent
GOLD=Path(os.environ.get('NSMB2_ROMFS',BASE/'native'))/'Layout'
CACHE=Path(os.environ.get('NSMB_DUAL_OUT',BASE))
OUT=Path(os.environ.get('TWIN_UI_CACHE',S/'generated'))
OUT.mkdir(parents=True,exist_ok=True)
os.environ['TWIN_UI_CACHE']=str(OUT)
def h(b,j):return unpack_from('<H',b,j)[0]
def w(b,j):return unpack_from('<I',b,j)[0]
def pad(b,n=4):return b+bytes((-len(b))%n)
def section(kind,data):return kind+pack('<I',len(data)+8)+data
def arr(values,start):
    pos=len(values)*4+start;index=b''
    for val in values:
        index+=pack('<I',pos);pos+=len(val)
    return pack('<I',len(values))+pad(index+b''.join(values))

class Darc:
    def __init__(self,path):
        data=path.read_bytes()
        assert data[:4]==b'darc' and w(data,16)==28
        self.header=data[:28]
        n=w(data,36)
        self.nodes=[]
        for i in range(n):
            id,a,b=unpack_from('<III',data,28+12*i)
            j=28+12*n+(id&0xffffff)
            name=''
            while h(data,j):name+=chr(h(data,j));j+=2
            body=data[a:a+b] if id>>24==0 else (a,b)
            self.nodes.append([name,body])
    def get(self,name):
        return next(d for k,d in self.nodes if k==name)
    def add_image(self,name,body):
        n=len(self.nodes)
        for node in self.nodes:
            item=node[1]
            if isinstance(item,tuple) and item[1]==n:node[1]=(item[0],n+1)
        assert self.get('timg')[1]==n+1
        self.nodes.append([name,body])
    def binary(self):
        indexes=[];names=b''
        for name,d in self.nodes:
            indexes.append(len(names))
            names+=(name+'\0').encode('utf-16-le')
        table=12*len(indexes)+len(names)
        out=bytearray(pad(self.header+bytes(12*len(indexes))+names,128))
        start=len(out)
        for i,(index,(_,data)) in enumerate(zip(indexes,self.nodes)):
            if isinstance(data,tuple):
                index|=1<<24
                a,b=data
            else:
                out+=bytes((-len(out))%128)
                a,b=len(out),len(data)
                out+=data
            pack_into('<III',out,28+12*i,index,a,b)
        pack_into('<IIII',out,12,len(out),28,table,start)
        return out
def parts(c):
    assert c[:4]==b'CLYT'
    q=20
    p=[]
    for _ in range(h(c,16)):
        k=w(c,q+4)
        p.append(c[q:q+k]);q+=k
    assert q==len(c)
    return p
def entries(d):
    ix=[w(d,12+4*i) for i in range(h(d,8))]+[len(d)]
    return [d[a:b] for a,b in zip(ix,ix[1:])]
def image_data(tex):
    b=(OUT/(tex+'.bclim')).read_bytes()
    assert b[-40:-36]==b'CLIM'
    W,H=unpack_from('<HH',b,len(b)-12)
    return b,1<<(W-1).bit_length(),1<<(H-1).bit_length()
def append(src,dst,panes,lyt=None):
    arc=Darc(src)
    if dst.stem.startswith("Wii"):
        # The Wii-only overlays cover every stock picture. Keep the native
        # material indices and animation targets but retire duplicate pixels.
        empty=bytearray(arc.get(next(n for n,b in arc.nodes if n.endswith('.bclim')))[-40:])
        pack_into('<I',empty,12,168)
        pack_into('<HHII',empty,28,8,8,8,128)
        for row in arc.nodes:
            if row[0].endswith('.bclim') and len(row[1])>168:row[1]=bytes(128)+empty
    ref=parts(Darc(GOLD/'PlaySceneInfoMeter.arc').get('PlaySceneInfoMeter_00.bclyt'))
    base=next(t for t in ref if t[:4]==b'pic1' and h(t,92)==8)
    mat=entries(ref[3])[6]
    assert h(mat,52)==2
    name=lyt or src.stem+'_00.bclyt'
    c=arc.get(name)
    p=parts(c)
    assert p[1][:4]==b'txl1' and p[3][:4]==b'mat1'
    width,height=unpack_from('<ff',p[0],12)
    a=p[1]
    tx=[a[12+w(a,12+4*i):].split(b'\0')[0]+b'\0' for i in range(h(a,8))]
    mats=entries(p[3])
    last=max(i for i,t in enumerate(p) if t[:4]==b'pae1')
    textures={};materials={};seen=set()
    for key,tex,x,y,u,v,sw,sh,*extra in panes:
        if tex not in textures:
            b,W,H=image_data(tex)
            nt=tex+'.bclim'
            arc.add_image(nt,b)
            textures[tex]=len(tx),W,H
            tx.append(nt.encode()+b'\0')
        index,W,H=textures[tex]
        if tex not in materials:
            m=bytearray(mat)
            m[:20]=tex.encode().ljust(20,b'\0')
            pack_into('<H',m,52,index)
            materials[tex]=len(mats)
            mats.append(m)
        assert len(key)<16 and key not in seen and len(tex)<20
        seen.add(key)
        dw,dh=(extra[:2] if len(extra)>1 else (sw,sh))
        visible=extra[2] if len(extra)>2 else False
        pic=bytearray(base)
        pic[8]=int(bool(visible))
        pic[12:28]=key.encode().ljust(16,b'\0')
        pack_into('<ff',pic,36,x+dw/2-width/2,height/2-y-dh/2)
        pack_into('<ff',pic,68,dw,dh)
        pack_into('<H',pic,92,materials[tex])
        assert u+sw<=W and v+sh<=H
        pack_into('<8f',pic,96,u/W,v/H,(u+sw)/W,v/H,u/W,(v+sh)/H,(u+sw)/W,(v+sh)/H)
        p.insert(last,bytes(pic));last+=1
    p[1]=section(b'txl1',arr(tx,0))
    p[3]=section(b'mat1',arr(mats,12))
    c1=bytearray(c[:20]+b''.join(p))
    pack_into('<IH',c1,12,len(c1),len(p))
    next(row for row in arc.nodes if row[0]==name)[1]=c1
    dst.parent.mkdir(exist_ok=True,parents=True)
    dst.write_bytes(arc.binary())
    assert Darc(dst).get(name)==c1
    print(dst.name,int(width),int(height),len(panes),'pictures',dst.stat().st_size)
def draw(script):
    subprocess.run(['node',str(S/(script+'.cjs'))],cwd=OUT,check=True)
def title(rom):
    from game_faces import prepare
    prepare(GOLD,OUT,Darc,rom)
    draw('opening')
    add=[['TwinMenu','TwinStart',0,0,0,0,320,240,320,240,True]]
    for i,y in enumerate([43,116]):
        for enabled,u in [('On',322),('Off',410)]:
            add.append(['T'+enabled+str(i),'TwinStart',210,y+19,u,0,86,36,86,36,enabled=='On'])
        add.append(['TCur'+str(i),'TwinStart',6,y-7,322,42,24,73,24,73,i==0])
        add.append(['TCurR'+str(i),'TwinStart',290,y-7,348,42,24,73,24,73,i==0])
    add.append(['TErr','TwinStart',69,193,322,119,182,34])
    append(GOLD/'NumberSelect.arc',rom/'NumberSelect.arc',add)
    plates=[['TFile3DS','TwinFiles',14,4,0,0,50,22,50,22,True],
            ['TFileWii','TwinFiles',14,4,0,24,50,22]]
    append(GOLD/'FileSelect.arc',rom/'FileSelect.arc',plates)
if __name__=='__main__':
    layout=BASE/sys.argv[1]/'azahar/load/mods/0004000000137E00/romfs/Layout'
    title(layout)
