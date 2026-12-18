"""Audit the local, private build against the selected Wii and USA Gold assets."""
from pathlib import Path
import argparse, hashlib, json, struct, sys, math, tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import motion, sound, gear, items, wind, stock, hud, ice_fx
from sound import u, table, at, digest
from artwork import render
from verify import verify as verify_overlay

def audit_stream_swaps(forms,capacities):
    # Stale indices must remain safe even if different draw lists refer to
    # different costumes. Exercise body and eye streams in both directions.
    checked=0
    for src in forms:
        for dest in forms:
            for field,stride,fmt in ((0,40,'<H'),(2,36,'<B')):
                v=src[field];cap=capacities[field]
                assert 0<len(v)<=cap and len(v)%stride==cap%stride==0
                v+=v[:stride]*((cap-len(v))//stride)
                i=dest[field+1]
                assert len(i)<=capacities[field+1]
                i+=bytes(capacities[field+1]-len(i))
                ids=[x for x, in struct.iter_unpack(fmt,i)]
                assert max(ids)<len(v)//stride and not len(ids)%3
                for pos in range(0,len(v),stride):
                    vertex=struct.unpack_from('<8f',v,pos)
                    assert all(math.isfinite(x) and abs(x)<256 for x in vertex)
                    assert .1<sum(x*x for x in vertex[3:6])<1.5
                    if not field:assert v[pos+36]<15
                checked+=1
    assert checked==18

def bank_parts(b):
    assert b[:4]==b'CSAR' and u(b,12)==len(b)
    info=u(b,36)+8
    data=u(b,48)+8
    events=table(b,info+u(b,info+4))
    files=table(b,info+u(b,info+52))
    group=data+u(b,at(b,files[308])+4)
    assert b[group:group+4]==b'CGRP'
    records=table(b,group+u(b,group+24)+8)
    first=group+u(b,group+36)+8
    inner={}
    for q in records:
        key=u(b,q)
        pos=first+u(b,q+8)
        length=u(b,q+12)
        if key in (125,230,309):
            assert length==u(b,pos+12)
            inner[key]=b[pos:pos+length]
    seq=inner[125]
    assert seq[:4]==b'CSEQ' and inner[230][:4]==b'CBNK'
    assert seq==b[data+u(b,at(b,files[125])+4):][:len(seq)]
    waves=inner[309]
    assert waves[:4]==b'CWAR'
    samples=[]
    for i in range(u(waves,72)):
        start=u(waves,36)+8+u(waves,80+i*12)
        sample=waves[start:start+u(waves,84+i*12)]
        assert sample[:4]==b'CWAV' and u(sample,12)==len(sample)
        samples.append(sample)
    return b[events[0]:events[1198]+100],events[1199:],samples,seq,inner[230]

def audit_transitions(folder,out,ids,after):
    md=json.loads((folder/'Transitions/matched.json').read_text())
    info=u(out,36)+8
    files=table(out,info+u(out,info+52))
    start=u(out,48)+8+u(out,at(out,files[130])+4)
    assert out[start:start+4]==b'CSEQ'
    seq=out[start+u(out,start+24)+8:start+u(out,start+36)]
    events=table(out,info+u(out,info+4))
    idx={'SE_PLY_LAND_PNGN':events[357],'SE_PLY_DOKAN_IN_OUT':events[436]}
    for (name,offset,gain),event in zip(sound.RESIDENT,ids[len(sound.CUES):]):
        assert u(out,event+84)==offset and u(out,event+8)==gain
        idx[name]=event
    assert len(idx)==len(md['events'])==5
    for name,event in idx.items():
        m=md['events'][name]
        assert u(out,event)==m['gold_file']==130 and u(out,event+8)==m['volume'],name
        assert u(out,event+4)==0x4000006 and u(out,event+76)==1 and u(out,event+96)==0x3000003
        position=u(out,event+84)
        assert position==m['gold_position']
        original=bytes.fromhex(m['wii_commands'])
        code=bytearray(seq[position:position+len(original)])
        assert code.hex()==m['gold_commands']
        # Compare relative jumps through to the destination notes.
        for ref in m['targets']:
            k=ref['position']
            assert ref['gold']==int.from_bytes(code[k:k+3],'big')
            code[k:k+3]=ref['wii'].to_bytes(3,'big')
            notes=bytes.fromhex(ref['commands'])
            assert seq[ref['gold']:ref['gold']+len(notes)]==notes and notes[-1]==255
        if 'instrument' in m:
            change=m['instrument']
            assert code[change['position']]==change['gold']
            code[change['position']]=change['wii']
        assert code==original,name
    assert len(md['waves'])==19
    for w in md['waves']:
        a=after[w['gold_wave']]
        assert u(a,76)==w['rate']
        assert digest(a[224:224+w['dsp_bytes']])==w['dsp_sha256']
        assert digest(a[124:156])==w['coefficients_sha256']
    for prefix,first,vol in [('MA',151,120),('LU',226,127)]:
        for j in range(7):
            addr=events[first+j]
            assert u(out,addr+8)==(104 if j<3 else vol),prefix
    print('PASS  dry and underwater pipes, both Penguin steps, landing and 19 Wii sample comparisons')

def audit_effects(src,mod):
    """Check every original descriptor, emitter, texture and name."""
    word=ice_fx.word
    assert mod==ice_fx.make(src)
    n=word(src,8)
    assert n==302 and word(mod,8)==303
    assert word(mod,16)==0x73280 and word(mod,20)==0x51e80
    blob=word(src,28+28*n)
    count=0
    for i in range(n):
        row=28+28*i
        assert mod[row:row+20]==src[row:row+20] and mod[row+24:row+28]==src[row+24:row+28]
        a,b=word(src,row+20),word(mod,row+20)
        assert b==a+60
        for k in range(word(src,row+16)):
            sa,sb=a+k*8,b+k*8
            assert word(mod,sb)==word(src,sa)+60 and word(mod,sb+4)==word(src,sa+4)
            count+=1
    assert count==610
    assert src[blob:word(src,20)]==mod[blob+60:word(src,20)+60]
    tail=word(mod,20)
    assert mod[tail:tail+len(src)-word(src,20)]==src[word(src,20):]
    new=28+n*28
    assert word(mod,new+4)==ice_fx.TAG and word(mod,new+16)==4
    assert mod[word(mod,16)+word(mod,new+8):].startswith(ice_fx.NAME)
    for k in range(4):
        orig=word(src,word(src,28+28*88+20)+k*8)
        variant=word(mod,word(mod,new+20)+k*8)
        assert word(src,20)+60<=variant<=tail-500
        a,b=src[orig:orig+500],mod[variant:variant+500]
        changed={i for i in range(500) if a[i]!=b[i]}
        allowed={i+j for i in (0xa8,0xb8,0xc8,0xd8) for j in range(12)}
        if k==0:
            assert word(b,0x84)==12
            allowed.add(0x84)
        assert changed and changed<=allowed
    print('PASS  native 302 effects, 610 emitters and texture pool preserved, isolated 4-emitter iceball')

def verify(romfs,mod,wii_source,modified=False):
    if not __debug__: raise SystemExit('Run without -O to enable the assertions.')
    verify_overlay(mod,modified)
    audit_effects((romfs/'Effect/Common_Ctr.ptcl').read_bytes(),(mod/'romfs/Effect/Common_Ctr.ptcl').read_bytes())
    icons=(romfs/'Layout/StockIcon.arc').read_bytes()
    with tempfile.TemporaryDirectory() as tmp:
        ui=render(Path(tmp),wii_source/'Inventory')
        assert stock.make(icons,ui)==(mod/'romfs/Layout/StockIcon.arc').read_bytes()
        assert stock.map_icon((romfs/'Layout/MapSceneTop.arc').read_bytes(),icons,ui)==(mod/'romfs/Layout/MapSceneTop.arc').read_bytes()
        assert hud.make((romfs/'Layout/PlaySceneInfoMeter.arc').read_bytes(),ui)==(mod/'romfs/Layout/PlaySceneInfoMeter.arc').read_bytes()
    for filename,keys,nodes in [
        ('MapSceneTop',[b'Map'+x for x in stock.BOXES],20),
        ('StockIcon',stock.BOXES,36),
        ('PlaySceneInfoMeter',[b'FrostPad'],9)]:
        b=(mod/('romfs/Layout/'+filename+'.arc')).read_bytes()
        assert b[:4]==b'darc' and len(b)==u(b,12) and u(b,36)==nodes
        names=28+nodes*12
        ends=[]
        textures=set()
        for i in range(nodes):
            off,start,n=struct.unpack_from('<3I',b,28+12*i)
            if off>>24:continue
            name=b[names+off:28+u(b,20)].decode('utf-16-le').split(chr(0))[0]
            assert start+n<=len(b) and start%128==0
            assert not ends or start>=ends[-1]
            ends.append(start+n)
            if name.endswith('.bclim'):
                assert b[start+n-40:start+n-36]==b'CLIM'
                textures.add(name.split('.')[0].encode())
        assert set(keys)<=textures
    print('PASS  resident menu sheet, both stock icon layouts, DARC names, ranges and alignment')
    code=(mod/'code.bin').read_bytes()
    frames=0
    clips=list(motion.read(wii_source))+list(motion.suits(wii_source))
    assert len(clips)==65 and len({name for name,_ in clips})==65
    for name,c in clips:
        last=40 if name in ('carryP_start','P_carryP_start') else 318 if name in ('carryP_wait','P_carryP_wait') else c.end
        expected=[]
        for t in range(last+1):
            frame=motion.frame(c,t*c.end/last)
            if name in ('P_carryP_waitL','P_carryP_waitR'):frame[61]-=round(3.06*1024)
            for b in range(0,60,4):
                norm=sum((v/32767)**2 for v in frame[b:b+4])
                assert abs(norm-1)<.00007,(name,t,b,norm)
            expected.append(frame)
        columns,words,stride=motion.pack_rows(expected)
        descriptors=b''.join(struct.pack('<hH',*pair) for pair in columns)
        packed=struct.pack('<%dH'%len(words),*words)
        assert descriptors in code and packed in code,name
        assert len(words)==stride*len(expected)+1
        frames+=last+1
    print('PASS  65 Wii clips,',frames,'sampled poses and 15 unit quaternions per pose in the installed code')
    for li,who in enumerate(('Mario','Luigi')):
        gear.w.load((wii_source/'Suits'/(who+'.brres')).read_bytes())
        name='Model/Player/'+who+'.bcres'
        src=(romfs/name).read_bytes()
        patched=(mod/'romfs'/name).read_bytes()
        assert gear.make(src)==patched
        assert len(patched)==len(src)+7936
        original=[];capacity=[]
        for length,ref,addr,stride in gear.STREAMS:
            pos=ref+u(src,ref)
            dest=ref+u(patched,ref)
            assert patched[dest:dest+u(src,length)]==src[pos:pos+u(src,length)]
            assert dest+u(patched,length)<=len(patched)
            original.append(src[pos:pos+u(src,length)])
            capacity.append(u(patched,length))
        forms=[original]
        for prop in (0,1):
            streams,offsets,blade,pivot=gear.suit(li,prop)
            forms.append(streams)
            for stream in streams:assert stream in code,(who,prop,len(stream))
            assert max(i[0] for i in struct.iter_unpack('<H',streams[1]))<len(streams[0])//40
            assert max(streams[3])<len(streams[2])//36
            assert len(offsets)==45 and bool(blade)==bool(prop)
            if prop:assert 0<blade<len(streams[0])//40 and len(pivot)==3
        audit_stream_swaps(forms,capacity)
    print('PASS  36 cross-form body and eye stream combinations, normal lengths and bone ranges')
    print('PASS  four suit meshes, eye groups, propeller blades and native vertex prefixes')
    flower=(romfs/'Model/Item/I_fireflower.bcres').read_bytes()
    for i,name in enumerate(items.ITEMS):
        b=(mod/'romfs/Model/Item'/(name+'.bcres')).read_bytes()
        assert items.make(flower,wii_source,i)==b
        assert len(b)==u(b,12)==(44288 if i else 48384)
        if i:
            pos=0x9e4+u(b,0x9e4)
            assert pos==0x5980 and u(b,0x9e0)==477*36
            basis=b''.join(b[pos+36*q:pos+36*q+24] for q in range(335,477))
            assert len(basis)==142*24 and basis in code, 'Blade rest positions and normals'
            print('PASS  all 142 original blade positions and normals match the live rotation basis')
        k=0x9ac+u(b,0x9ac)
        assert max(v[0] for v in struct.iter_unpack('<H',b[k:k+u(b,0x9a8)]))<u(b,0x9e0)//36
        c=motion.Clip(gear.w.data[gear.w.idx['wait2' if i else 'wait']:],player=False)
        assert c.end==(60 if i else 84)
        for bone in c.bones:
            raw=bytearray()
            for t in range(c.end):
                v=c.at(bone,t)
                for j,row in enumerate(motion.matrix(motion.quaternion(v[3:6]))):
                    vals=[x*a for x,a in zip(row,v[:3])]+[v[6+j]]
                    raw+=struct.pack('<4f',*(float('%.7f'%val) for val in vals))
            assert raw in code,(name,bone)
    assert wind.bake(wii_source) in code
    print('PASS  both course pickups, Wii idle transforms and six Wii effect maps')
    src=(romfs/'Sound/BigRedSound.bcsar').read_bytes()
    out=(mod/'romfs/Sound/BigRedSound.bcsar').read_bytes()
    old,extra,before,oldseq,_=bank_parts(src)
    events,ids,after,seq,bank=bank_parts(out)
    assert old==events and not extra and len(ids)==len(sound.CUES)+len(sound.RESIDENT)+1==41
    ordinary=out[ids[1]:ids[1]+100]
    volley=bytearray(out[ids[-1]:ids[-1]+100])
    assert u(ordinary,8)==80 and u(volley,8)==48
    struct.pack_into('<I',volley,8,80)
    assert ordinary==volley
    assert len(before)==762 and len(after)==798 and before==after[:762]
    assert oldseq[u(oldseq,24)+8:u(oldseq,36)]==seq[u(seq,24)+8:u(oldseq,36)]
    print('PASS  preserved all 1,199 original events, 762 samples in the common archive and existing sequence data')
    d=wii_source/'Sound'
    for j in range(7):
        raw=next((d/'Wii originals').glob('*_'+str(638+j)+'.rwav')).read_bytes()
        rate,loop,start,n,coeff,payload=sound.audio(raw)
        a=after[143+j]
        assert a[224:].startswith(payload) and a[124:156]==coeff[:32] and u(a,76)==rate
    data=sound.sources(d)
    pcm=0
    wave_table=at(bank,40)
    appended=0
    native={11:(46,16000,9856,15425),86:(115,22050,896,41346)}
    for i,(program,m) in enumerate(data['programs'].items()):
        raw=m['path'].read_bytes()
        assert digest(raw)==m['sha256']
        rate,loop,start,n,coeff,payload=sound.audio(raw)
        addr=wave_table+4+8*(9+i)
        assert u(bank,addr)==0x05000000
        wave=u(bank,addr+4)
        if int(program) in native:
            idx,hz,loop_start,stop=native[int(program)]
            assert wave==idx and loop and rate==hz and after[wave][72:74]==bytes([2,1])
            assert struct.unpack_from('<III',after[wave],76)==(hz,loop_start,stop)
            assert loop_start%896==0 and abs((stop-loop_start)-(n-start))<=2
            continue
        assert wave==762+appended
        appended+=1
        a=after[wave]
        assert a[224:]==payload and a[73]==loop
        if coeff:assert a[72]==2 and a[124:168]==coeff
        else:
            assert a[72]==1 and not any(a[124:168])
            pcm+=1
        assert struct.unpack_from('<III',a,76)==(rate,start,n)
    assert pcm==1 and u(bank,40+u(bank,52))==47
    slots=list(map(int,data['programs']))
    for name,event in zip(sound.CUES,ids):
        meta=data['cues'][name]
        group=8 if name.startswith('SE_VOC_MA_') else 9 if name.startswith('SE_VOC_LU_') else 13 if name.startswith('SE_OBJ_') else 6
        assert u(out,event+4)==0x04000000+group,(name,group)
        assert u(out,event+96)==0x03000001
        assert u(out,event)==125 and u(out,event+8)==sound.mix_volume(name,meta['volume']) and u(out,event+76)==meta['tracks']
        offset=u(out,event+84)
        pc=u(seq,24)+8+offset
        commands=bytes.fromhex(meta['commands'])
        recovered=bytearray(seq[pc:pc+len(commands)])
        for k in meta['patches']:recovered[k+1]=slots[recovered[k+1]-9]
        for k in meta['relocs']:
            loc=int.from_bytes(recovered[k:k+3],'big')-offset+meta['position']
            recovered[k:k+3]=loc.to_bytes(3,'big')
        if name=='SE_PLY_PNGN_SLIP':
            assert recovered[35]==9 and recovered[47]==72
            assert commands[35]==commands[47]==107
            recovered[35]=recovered[47]=107
        assert commands==recovered,name
    audit_transitions(d,out,ids,after)
    print('PASS  14 lift/throw voices, 35 DSP streams, 1 PCM16 wave, 2 native slide loops, 37 adapted Wii sequences, 3 resident events and a quieter spin cast')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('romfs',type=Path)
    parser.add_argument('mod',type=Path)
    parser.add_argument('--wii-source',type=Path,default=motion.DEFAULT)
    parser.add_argument('--modified',action='store_true',help='Skip only the 11 release digest comparisons')
    verify(**vars(parser.parse_args()))
