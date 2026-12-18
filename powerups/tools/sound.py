"""Build a private, additive CSAR overlay from the matching 3DS and Wii files.

All original sound IDs, programs, samples and cues remain in place. The new
numeric IDs use the existing common bank and the game's sequence player.
"""
import hashlib, json, struct
from pathlib import Path
BASE='bb69104329f552bb38b3605141445ff3d5d6b164690580d1b3981febd071ae70'
CUES=('SE_PLY_OTHER_ON','SE_PLY_THROW_ICEBALL','SE_OBJ_PNGN_ICE_FREEZE',
      'SE_OBJ_PNGN_ICE_LAND','SE_OBJ_PNGN_ICE_SLIDE','SE_OBJ_PNGN_ICE_THAW',
      'SE_OBJ_PNGN_ICE_BREAK','SE_OBJ_PNGN_ICEBALL_DISAPP')
SUIT_CUES=tuple('SE_PLY_'+k for k in 'SPIN_ATTACK SPIN_ONCE PRPL_JUMP PRPL_LETDOWN_SPIN PRPL_LETDOWN_FAST PRPL_LETDOWN_FAST_LAND PRPL_FLY PNGN_SLIP_SEA PNGN_JUMP PNGN_SWIM SWIM_KICK_PENGUIN PNGN_SLIP CHANGE_PNGN CHANGE_PRPL'.split())+tuple(
    f'SE_VOC_{who}_{action}_{v}' for action in ('PRPL_JUMP','PNGN_SLIDE')
    for who in ('MA','LU') for v in range(3))
TRANSITION_CUES=('SE_PLY_CHANGE_BIG','SE_PLY_ROLLING','SE_PLY_HIP_ATTACK')
CUES+=SUIT_CUES+TRANSITION_CUES
# Gold retains the two Wii footstep programs without public event IDs.
# Its alternate water pipe track also matches the Wii performance. Reuse
# the local CSEQ and bank and give only the new events the Wii gain.
RESIDENT=(('SE_PLY_FOOTNOTE_PNGN',0x627,40),
          ('SE_PLY_FOOTNOTE_PNGN_L',0x637,40),
          ('SE_PLY_WATER_DOKAN_IN_OUT',0x13b4,104))
# Short bursts overlap the launch voice, projectiles or block impacts.
# Leave headroom in the 3DS mixer. Keep the disc gain in the source index.
def mix_volume(name,gain):
    if name.startswith('SE_VOC_') and '_PRPL_JUMP_' in name:
        return (gain*72+50)//100
    return {'SE_PLY_SPIN_ATTACK':84, 'SE_PLY_PRPL_JUMP':73,
            'SE_PLY_PRPL_LETDOWN_FAST_LAND':66}.get(name,gain)

def check(ok,hint):
    if not ok: raise ValueError(hint)
def u(b,k): return struct.unpack_from('<I',b,k)[0]
def be(b,k): return struct.unpack_from('>I',b,k)[0]
def p(*v): return struct.pack('<'+'I'*len(v),*v)
def put(b,k,v): struct.pack_into('<I',b,k,v)
def grow(b,k,n): put(b,k,u(b,k)+n)
def align(b): return b+bytes(-len(b)%32)
def digest(blob): return hashlib.sha256(blob).hexdigest()
def at(b,k): return k+u(b,k+4)
def table(b,k):return [k+u(b,k+8+8*j) for j in range(u(b,k))]
def nibbles(x): return x//16*14+max(0,x%16-2)

def audio(b):
    info=be(b,16)+8
    check(b[:4]==b'RWAV' and b[info+2]==1 and b[info] in (1,2),'expected mono PCM16 or DSP wave')
    ch=info+be(b,info+be(b,info+16))
    dsp=info+be(b,ch+4)
    data=be(b,24)+8+be(b,ch)
    stop=be(b,info+12)
    # Convert Nintendo DSP coefficients and the initial and loop states
    # to little-endian. DSP sample bytes retain their native packing.
    if b[info]==1:
        payload=b[data:data+stop*2]
        check(len(payload)==2*stop,'short PCM16')
        pcm=bytearray(payload)
        pcm[::2],pcm[1::2]=payload[1::2],payload[::2]
        return struct.unpack_from('>H',b,info+4)[0],b[info+1],be(b,info+8),stop,b'',bytes(pcm)
    co=struct.pack('<16h',*struct.unpack_from('>16h',b,dsp))
    state=struct.pack('<6h',*struct.unpack_from('>6h',b,dsp+34))
    rate=struct.unpack_from('>H',b,info+4)[0]
    return rate,b[info+1],nibbles(be(b,info+8)),nibbles(stop),co+state,b[data:data+(stop+1)//2]

def cwav(tmpl,raw):
    rate,loop,start,n,params,payload=audio(raw)
    a=bytearray(tmpl[:0xe0])
    check(a[:4]==b'CWAV' and u(a,0x24)==0xc0 and u(a,0x6c)==24,'unexpected CWAV layout')
    a[73]=loop
    a[76:88]=p(rate,start,n)
    if params:a[124:168]=params
    else:
        a[72]=1
        a[112:120]=p(0,0xffffffff)
        a[124:168]=bytes(44)
    a+=payload
    put(a,12,len(a));put(a,40,len(a)-0xc0);put(a,0xc4,len(a)-0xc0)
    return a

def verify_voices(b,source):
    waves=[]
    for i in range(638,645):
        raw=next((source/'Wii originals').glob('*_'+str(i)+'.rwav')).read_bytes()
        rate,loop,start,n,params,bytes_=audio(raw)
        j=b.find(bytes_)-0xe0
        check(j>=0 and b[j:j+4]==b'CWAV' and b[j+124:j+162]==params[:38] and
              u(b,j+76)==rate and u(b,j+84) in (n,n+1) and not loop,
              '3DS voice does not match Wii '+str(i))
        waves.append(j)
    return waves

def extend_war(w,raws,voices):
    check(w[:4]==b'CWAR' and u(w,72)==762,'different wave archive')
    base=u(w,36);start=base+8
    index=lambda i:start+u(w,80+12*i)
    check([index(j) for j in range(143,150)]==voices,'unexpected voice mapping')
    extra=bytearray();content=bytearray(w[base:])
    for raw in raws:
        item=cwav(w[index(143):index(143)+0xe0],raw)
        content=align(content)
        extra+=p(0x1f00,len(content)-8,len(item))
        content+=item
    content=align(content)
    put(content,4,len(content))
    end=76+12*u(w,72)
    head=align(w[:end]+extra)
    put(head,72,762+len(raws))
    put(head,28,len(head)-64);put(head,68,len(head)-64)
    put(head,36,len(head));put(head,40,len(content));put(head,12,len(head)+len(content))
    return head+content

# Gold's existing versions of these two loops start on DSP block
# boundaries. Keep the Wii envelopes and scores, using the local waves.
SLIDE_WAVES={11:46,86:115}
def extend_bank(bank,programs,wave_ids):
    base=40;notes=base+u(bank,base+12);waves=at(bank,base)
    check(bank[:4]==b'CBNK' and u(bank,notes)==u(bank,waves)==9,'different common bank')
    ids=table(bank,notes)
    check(all(ids[k]==ids[0]+80*k for k in range(9)) and waves==ids[0]+720,'nonstandard bank')
    instruments=bytearray(bank[ids[0]:waves]);sample=bytearray(bank[waves+4:waves+4+9*8])
    n=9+len(programs)
    for i,meta in enumerate(programs):
        params=bytes.fromhex(meta['parameters'])
        ent=bytearray(instruments[:80])
        put(ent,32,9+i)
        ent[40:56]=p(params[8],params[9],params[10])+params[12:16][::-1]
        ent[72:77]=params[:3]+b'\0'+params[3:4]
        instruments+=ent
        sample+=p(0x05000000,wave_ids[i])
    head=bank[:notes]+p(n)+b''.join(p(0x5900,4+n*8+80*j) for j in range(n))
    put(head,base+4,len(head)+len(instruments)-base)
    result=head+instruments+p(n)+sample
    put(result,12,len(result));put(result,28,len(result)-32);put(result,36,len(result)-32)
    return result

def extend_sequence(seq,cues,indices):
    check(seq[:4]==b'CSEQ' and u(seq,36)==u(seq,24)+u(seq,28),'different sequence')
    index=u(seq,36)
    a=seq[:index]
    offsets=[]
    for name,meta in zip(CUES,cues):
        off=len(a)-u(seq,24)-8
        code=bytearray.fromhex(meta['commands'])
        if name=='SE_PLY_PNGN_SLIP':
            # The slide can run indefinitely on a flat dash. Preserve the
            # attack, then hold the last +8 semitone bend. At the loop
            # boundary retain the original base key instead of jumping to
            # 107 while the transpose offset is still applied.
            check(code[31:36]==bytes.fromhex('f09400006b') and code[47:50]==b'\x6b\x50\x03','unexpected slide score')
            code[35]=9
            code[47]=72
        for k in meta['patches']:
            check(code[k]==0x81,'program reference')
            code[k+1]=indices[code[k+1]]
        for k in meta['relocs']:
            x=int.from_bytes(code[k:k+3],'big')-meta['position']
            check(0<=x<len(code),'external sequence target')
            code[k:k+3]=(off+x).to_bytes(3,'big')
        offsets.append(off);a+=code
    a=align(a);extra=len(a)-index
    for k in [12,28,36,u(seq,24)+4]:grow(a,k,extra)
    return a+seq[index:],offsets


def sources(source):
    md=dict(programs={},cues={})
    for name in ('Ice actions','Suit actions','Transitions'):
        folder=source/name
        new=json.loads((folder/'actions.json').read_text())
        for k,v in new['programs'].items():
            check(k not in md['programs'],'conflicting program')
            md['programs'][k]=dict(v,path=folder/v['file'])
        md['cues'].update(new['cues'])
    return md

def make(original,source):
    check(digest(original)==BASE,'wrong BigRedSound.bcsar for USA Gold')
    md=sources(source)
    cues=[md['cues'][name] for name in CUES]
    programs=md['programs'];slots={int(k):9+i for i,k in enumerate(programs)}
    raws=[];wave_ids=[]
    for program,meta in programs.items():
        file=meta['path']
        raw=file.read_bytes()
        check(digest(raw)==meta['sha256'],'different Wii wave '+file.name)
        wave_ids.append(SLIDE_WAVES.get(int(program),762+len(raws)))
        if int(program) not in SLIDE_WAVES:raws.append(raw)
    b=bytearray(original)
    info=u(b,36)+8;file=u(b,48)+8
    tabs=[info+u(b,info+4+8*i) for i in range(8)]
    sounds=table(b,tabs[0]);files=table(b,tabs[6])
    loc=lambda i:at(b,files[i])
    group=file+u(b,loc(308)+4)
    members=table(b,group+u(b,group+24)+8)
    ff=group+u(b,group+36)+8
    records={u(b,q):q for q in members}
    start=lambda i:ff+u(b,records[i]+8)
    def item(i):return b[start(i):start(i)+u(b,records[i]+12)]
    war=extend_war(item(309),raws,[k-start(309) for k in verify_voices(b,source)])
    bank=extend_bank(item(230),list(programs.values()),wave_ids)
    seq,offsets=extend_sequence(item(125),cues,slots)
    growth=0
    # Keep both the external file index and the group's internal index
    # in agreement. Preserve all padding on untouched members.
    new=bytearray()
    cursor=ff
    changes={230:bank,309:war,125:seq}
    for rec in members:
        i=u(b,rec)
        pos=start(i);size=u(b,rec+12)
        check(cursor<=pos,'unsorted group entries')
        new+=b[cursor:pos]
        delta=ff+len(new)-pos
        check(delta%32==0,'unexpected alignment')
        grow(b,rec+8,delta)
        external=u(b,files[i])==0x220c
        if external:
            check(file+u(b,loc(i)+4)==pos,'different nested offset')
            grow(b,loc(i)+4,delta)
        if i in changes:
            packed=changes[i]
            put(b,rec+12,len(packed))
            if external:put(b,loc(i)+8,len(packed))
            new+=align(packed)
            cursor=pos+len(align(b[pos:pos+size]))
        else:
            new+=b[pos:pos+size]
            cursor=pos+size
    growth=len(new)-(cursor-ff)
    check(growth>0 and growth%32==0,'bad group size')
    for field in [group+12,group+40,group+48,ff-4,loc(308)+8,loc(310)+4,52,file-4]:
        grow(b,field,growth)
    b[ff:cursor]=new
    # Append numeric events after the last game's sound. There is no need
    # to edit the string lookup tree. Use the silent slot's label for
    # positional events, while retaining distinct numeric sound IDs.
    block=bytearray()
    for i,(params,off) in enumerate(zip(cues,offsets)):
        sound=b[sounds[0x176]:sounds[0x176]+100]
        put(sound,0,125)
        # Suit voice variations belong to their own character's voice
        # player so a slide loop cannot evict the player's voice.
        group=(8+(i-22)//3%2) if 22<=i<34 else (6 if i<2 or i>=8 else 13)
        put(sound,4,0x04000000+group)
        put(sound,8,mix_volume(CUES[i],params['volume']))
        put(sound,24,0x3f7)
        put(sound,76,params['tracks']);put(sound,84,off)
        put(sound,96,0x03000001)
        block+=sound
    for name,off,vol in RESIDENT:
        entry=b[sounds[296]:sounds[296]+100]
        check(u(entry,0)==130 and u(entry,76)==1,'unexpected resident program')
        put(entry,8,vol)
        put(entry,24,0x3f7)
        put(entry,84,off)
        block+=entry
    # A spin plays two casts and the spinning cue together. Reuse the
    # same program at a lower gain without affecting ordinary throws.
    volley=block[100:200]
    check(CUES[1]=='SE_PLY_THROW_ICEBALL' and u(volley,8)==80,'missing iceball event')
    put(volley,8,48)
    block+=volley
    t=tabs[0];count=len(sounds);n=len(cues)+len(RESIDENT)+1
    check(count==1199 and sounds[-1]+100==tabs[1],'unexpected sound list')
    block+=bytes(-(8*n+len(block))%32)
    extra=8*n+len(block)
    for x in [12,40,48,info-4]:grow(b,x,extra)
    for j in range(1,8):grow(b,info+8*j+4,extra)
    put(b,t,count+n)
    for j in range(count):grow(b,t+8+8*j,n*8)
    newrefs=b''.join(p(0x2200,tabs[1]+8*n+100*j-t) for j in range(n))
    b[tabs[1]:tabs[1]]=block
    b[sounds[0]:sounds[0]]=newrefs
    put(b,12,len(b))
    check(len(b)==u(b,48)+u(b,52) and u(b,48)%32==0,'bad CSAR size')
    check(b[u(b,48):u(b,48)+4]==b'FILE','invalid FILE block')
    return b
if __name__=='__main__':
    import sys
    if len(sys.argv)!=4:raise SystemExit('sound.py BigRedSound.bcsar prepared-wii new.bcsar')
    result=make(Path(sys.argv[1]).read_bytes(),Path(sys.argv[2])/'Sound')
    with Path(sys.argv[3]).open('xb') as f:f.write(result)
    print('Added',len(CUES)+len(RESIDENT)+1,'events with both cast levels and verified Mario voice samples.',digest(result))
