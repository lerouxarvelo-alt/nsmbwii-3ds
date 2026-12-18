"""Rebuild the single-player CGFX with the user's native and Wii meshes.
Static UVs, per-vertex colors, rigid joints and GX winding are retained.
The game's own runtime still owns model allocation and PICA submission.
"""
import struct, hashlib, math, sys
from pathlib import Path
import wii_mesh as w
GOLD='af5c1e34531f6ebc75778c6f10b91f5da61c12f81cd4665d10896c106a995d03'
WII='504f1cf0e0aae62ec73c9ddc2ab7fe48245282d3d5bb520bb5547835d9a66ee2'
START=309376
# PICA streams. Size, reference word, live VRAM word, draw alignment.
STREAMS=[(0x4784,0x4788,0x478c,40),(0x474c,0x4750,0x4764,6),
         (0x49d4,0x49d8,0x49dc,36),(0x499c,0x49a0,0x49b4,3),
         (0x4bb4,0x4bb8,0x4bcc,3),(0x4dcc,0x4dd0,0x4de4,3),
         (0xd97c,0xd980,0xd98c,128)]
def word(b,k):return struct.unpack_from('<I',b,k)[0]
def pair(b,k,v):struct.pack_into('<I',b,k,v)
LGOLD='66dc65189f5643a00c912786bea93b50a46c27a6d44a9bc1fdc17ea4067c074b'
LWII='a61ff2e8cec7ffc23be208d5b203c69355658590113014cf7a85f2df68fad9d7'
GEOMETRY=[40*1776,6*2160,36*48,3*56]
def make(b):
 """Increase the normal mesh's index capacity and reserve vertex space.

 CTR loads separate buffers for each vertex attribute and draw group.
 An unchanged prefix holds all native vertices. The larger DMA span is
 always inside IMAG and its tail is unreachable by the native indices.
 Suit mode fills that tail only in its own GPU allocation. This avoids
 growing the intro scene's fixed asset arena by two full player models.
 """
 digest=hashlib.sha256(b).hexdigest()
 assert digest in (GOLD,LGOLD), 'Expected the Gold Mario or Luigi model'
 out=bytearray(b)
 imag=20+word(b,24)
 assert b[imag:imag+4]==b'IMAG'
 refs=[]
 for k in range(24,imag-4,4):
  if (word(b,k-12) in (0x1401,0x1403) or word(b,k-24)==0x40000002
      or b[k-68:k-64]==b'TXOB') and imag+8<=k+word(b,k)<len(b):refs.append(k)
 assert len(refs)==49
 changed=0
 for (size,ref,_,_),n in zip(STREAMS,GEOMETRY):
  assert word(out,size)<=n
  at=ref+word(out,ref)
  if ref in (0x4750,0x49a0):
   extra=n-word(out,size)
   stop=at+word(out,size)
   out[stop:stop]=bytes(extra)
   for k in refs:
    if k+word(out,k)>=stop:pair(out,k,word(out,k)+extra)
   changed+=extra
  pair(out,size,n)
 for size,ref,_,_ in STREAMS:
  assert imag+8<=ref+word(out,ref)<=len(out)-word(out,size)
 assert changed<=7936
 # Preserve the 128-byte alignment required by all texture mip chains.
 tx=0xd8dc+72
 shift=(-word(out,tx)-tx)%128
 at=word(out,tx)+tx
 out[at:at]=bytes(shift)
 for k in refs:
  if k+word(out,k)>=at:pair(out,k,word(out,k)+shift)
 pair(out,12,len(out))
 pair(out,imag+4,len(out)-imag)
 assert len(out)%128==0 and len(out)-len(b)<=7936
 for k in refs:
  assert b[k+word(b,k):k+word(b,k)+word(b,k-4)]==out[k+word(out,k):k+word(out,k)+word(b,k-4)]
 return bytes(out)


def atlas(prop):
 from etc import reduce,texture
 if prop:
  a=reduce(w.cmpr('player_plbody'),False,True)
  b=reduce(w.cmpr('player_plface'));c=reduce(w.cmpr('player_plhead'))
  pix=a+[x+y for x,y in zip(b,c)]
 else:
  a=reduce(w.cmpr('player_pbody'),True,False)
  b=reduce(w.cmpr('player_phead'),True,False)
  pix=[x+y for x,y in zip(a,b)]
 return texture(pix)


def mult(m,xyz,point):
 return tuple(sum(m[4*i+j]*v for j,v in enumerate((*xyz,int(point))))for i in range(3))
def suit(luigi,prop):
 from motion import ORDER
 palette=((13,14,12,15,11,16,17,18,4,8,9,10,5,6,7),
          (15,11,4,12,13,14,16,17,18,8,9,10,5,6,7))[luigi]
 m=('PL' if prop else 'P')+('L' if luigi else 'M')
 body=m+'B_model';head=m+'H_model'
 joints=w.groups(body,1)
 names={w.get(k+16,'I')[0]:n for n,k in joints.items()}
 offsets=[v for n in ORDER for v in w.get(joints[n]+56,'3f')]
 inv=w.get(joints['spin']+160,'12f')
 rotor=w.get(w.groups(head,1)['player_plp']+112,'12f') if prop else (0,)*12
 pivot=rotor[3::4]
 vertices=bytearray();indices=bytearray();eye=bytearray();eyedraw=bytearray()
 rotor_start=0
 for model,j in [(body,0),(head,0),(head,1)]+([(head,2),(head,3)]if prop else []):
  v,t=w.vertices(model,j)
  first=0 if j==1 else len(vertices)//40
  if j==3:rotor_start=first
  for joint,pos,normal,rgba,(u,v0) in v:
   if model==head:
    bone='face_1'
    if j==3:
     pos=mult(rotor,pos,True);normal=mult(rotor,normal,False)
   elif joint in names:bone=names[joint]
   else:
    # The midriff seam on the Wii uses one 70% chest envelope.
    # Express its bind positions in the chest's rigid space on CTR.
    assert joint==14 and prop
    pos=mult(inv,pos,True);normal=mult(inv,normal,False)
    bone='spin'
   index=palette.index(4+ORDER.index(bone))
   if j==1:
    # Animated native eye material uses the same mirrored 2x1 transform.
    eye.extend(struct.pack('<8f4B',*pos,*normal,u*2,1-v0,*rgba))
    continue
   u=min(.992,max(.008,1-abs(1-u)))
   v0=min(.992,max(.008,v0))
   if prop:
    if model==head:u=(u+(j!=2))*.5
    v0=(v0+(model==head))*.5
   else:u=(u+(model==head))*.5
   vertices.extend(struct.pack('<8f4BB3x',*pos,*normal,u,v0,*rgba,index))
  # GX and PICA front winding differ.
  for x,y,z in t:
   if j==1:eyedraw.extend(bytes((x,z,y)))
   else:indices.extend(struct.pack('<3H',first+x,first+z,first+y))
 streams=[vertices,indices,eye,eyedraw,atlas(prop)]
 for v,cap in zip(streams,GEOMETRY+[10880]):assert 0<len(v)<=cap,(len(v),cap)
 return streams,offsets,rotor_start,pivot


def write(dst,source):
 """Compile only the converted suit streams into the ARM patch."""
 with Path(dst).open('w') as out:
  def emit(s):print(s,file=out)
  emit('// Built locally from original Wii meshes. See tools/gear.py')
  emit('namespace outfit {')
  emit('struct Stream { const unsigned* bytes; unsigned length; };')
  emit('struct Mesh { Stream stream[5]; float offset[15][3]; unsigned blade; float pivot[3]; };')
  entries=[]
  for li,n in enumerate(('Mario','Luigi')):
   data=(source/'Suits'/(n+'.brres')).read_bytes()
   assert hashlib.sha256(data).hexdigest()==(LWII if li else WII), 'Unexpected Wii player BRRES'
   w.load(data)
   for prop in (0,1):
    streams,offsets,start,pivot=suit(li,prop)
    fields=[]
    for j,v in enumerate(streams):
     name=f'{n}{prop}data{j}'
     emit('alignas(8) static constexpr unsigned '+name+'[]={')
     words=struct.iter_unpack('<I',v+bytes(-len(v)%4))
     for k,(value,) in enumerate(words):
      out.write('0x%08xu,'%value)
      if k%12==11:out.write('\n')
     emit('};')
     fields.append('{%s,%d}'%(name,len(v)))
    def f(x):return ('%.7f'%x)+'f'
    entries.append('{{'+','.join(fields)+'},{'+','.join(map(f,offsets))+'},'+str(start)+',{'+','.join(map(f,pivot))+'}}')
  emit('static constexpr Mesh meshes[]={'+',\n'.join(entries)+'};')
  emit('}')
