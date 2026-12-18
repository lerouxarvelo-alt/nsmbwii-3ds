"""Read the cue tracks directly from local sequence and instrument data.

This is a bounded offline interpreter for the subset of RSEQ used by the
movie. It sends sampled notes and controller automation to the host mixer.
No sequence interpreter or sample bank is needed at gameplay time.
"""
from collections import Counter
from dataclasses import dataclass, field
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
from struct import pack, unpack_from
from film import DEST, SOUND, SRC, SCENES, ROOT, HERE, compile_cpp, wii
from music.bcstm import WiiStream, round32, byte_count
import sound
import wii_audio as wa

def cues(group):
    source=wii.load_wii(SRC/'moviesound.arc')['moviesound/demosound_'+group+'.bin']
    result=[]
    for tick,op,index,*_ in struct.iter_unpack('>9i',source):
        if not op or index==999:break
        if op!=3 or tick<0 or tick>4000:raise ValueError('Invalid movie cue')
        result.append((tick,index))
    return result

def archive():
    return wa.Archive(Path(os.environ.get('NSMBW_SOUND',SOUND/'wii_mj2d_sound.brsar')).read_bytes())

def signed(n):return (n+128)%256-128

def program(arc,bank,patch,key,velocity):
    b=arc.raw;pos=arc.bank(bank)[0]
    base=pos+wa.u(b,pos+16)+8
    q=base+4+patch*8
    for value in (key,velocity,0):
        typ=b[q+1]
        p=base+wa.u(b,q+4)
        if typ==1:
            w=wa.u(b,p)
            adsr=b[p+4:p+8]
            root,gain,pan,_=b[p+12:p+16]
            return w,adsr,root,gain,pan,unpack_from('>f',b,p+16)[0]
        if typ==2:
            n=b[p]
            i=next((i for i in range(n) if value<=b[p+1+i]),n-1)
            q=p+(n+4)//4*4+i*8
        elif typ==3:
            lo,hi=b[p:p+2]
            q=p+4+8*(max(lo,min(hi,value))-lo)
        else:raise ValueError(('instrument',bank,patch,key,typ))
    raise ValueError('Cycle in bank')

@dataclass
class Note:
    bank:int
    patch:int
    key:int
    velocity:int
    start:float
    duration:float
    adsr:list
    controls:list=field(default_factory=list)

class Sequence:
    def __init__(self,arc):
        self.arc=arc
        self.names={i:name for name,(i,q) in arc.events.items()}
        self.samples={}
        self.ops=Counter()
        self.notes=[]
        self.by_id=Counter()

    def event(self,idx,frame):
        name=self.names[idx]
        meta,b=self.arc.event(name)
        self.meta=meta
        self.tempo=120
        self.master=meta['volume']
        self.prng=random.Random(idx*10000+frame)
        self.todo=[(0,meta['entry'],0.)]
        self.at=frame/60
        self.extra={}
        n=len(self.notes)
        seen=set()
        while self.todo:
            track,pos,when=self.todo.pop(0)
            if track in seen:raise ValueError(('repeated track',track))
            seen.add(track)
            try:self.track(b,pos,when)
            except Exception as exc:raise ValueError((name,idx,track,pos,exc)) from exc
        self.by_id[idx]+=len(self.notes)-n

    def track(self,b,p,time):
        def take(n=1,sign=False):
            nonlocal p
            if not 0<=p<=len(b)-n:raise ValueError('Truncated cue data')
            p+=n
            return int.from_bytes(b[p-n:p],'big',signed=sign)
        def variable():
            value=0
            for _ in range(5):
                y=take();value=(value<<7)+(y&127)
                if y<128:return value
            raise ValueError('Invalid sequence operand')
        def seconds(ticks):
            return ticks*60.0/(self.tempo*48)
        states={0xc0:64,0xc1:127,0xc3:0,0xc4:0,0xc5:2,0xc7:1,0xc8:0,0xd5:127,0xdc:64,0xce:0}
        def value(op):
            return states.get(op,0)
        def gain():
            return (self.master/127.0)*(value(0xc1)/127.0)*(value(0xd5)/127.0)
        def point(n,duration=0):
            pan=(value(0xc0)+value(0xdc)-128)/64
            detune=signed(value(0xc4))/128*value(0xc5)
            n.controls.append((self.at+time+duration,gain(),max(-1,min(1,pan)),detune))
        patch=0
        stack=[];loops=[]
        sounding=[];note=None
        compare=True
        for step in range(12000):
            if time>15:return
            start=p
            code=take();forced=None;transition=0
            execute=True
            if code==0xa2:
                execute=compare;code=take()
            prefix=code
            if code in (0xa0,0xa1,0xa3,0xa4,0xa5):code=take()
            if prefix==0xa0:
                lo=take(2,True);hi=take(2,True)
                forced=self.prng.randint(min(lo,hi),max(lo,hi))
            if prefix==0xa1:forced=self.extra.get(take(),0)
            self.ops[code]+=1
            if code<128:
                vel=take()
                ticks=variable() if forced is None else forced
                if not execute:continue
                hold=seconds(ticks)
                k=max(0,min(127,code+signed(value(0xc3))))
                if note and value(0xc8):
                    note.duration=self.at+time+hold-note.start
                    note.controls.append((self.at+time,gain(),note.controls[-1][2],float(k-note.key)))
                else:
                    note=Note(self.meta['bank'],patch,k,vel,self.at+time,hold,
                              [states.get(0xd0+i,255) for i in range(4)])
                    self.notes.append(note)
                    sounding.append(note)
                    point(note)
                if value(0xc7):time+=hold
            elif code in (0x80,0x81):
                arg=variable() if forced is None else forced
                if not execute:continue
                if code==0x80:time+=seconds(arg)
                else:patch=arg
            elif code==0x88:
                track=take();dst=take(3)
                if execute:self.todo.append((track,dst,time))
            elif code in (0x89,0x8a):
                dst=take(3)
                if execute:
                    if code==0x8a:stack.append(p)
                    p=dst
            elif code==0xfd:
                if not stack:break
                p=stack.pop()
            elif code==0xfc:
                if not loops:raise ValueError('No loop')
                dst,n=loops.pop()
                if n!=1:p=dst;loops.append((dst,max(0,n-1)))
            elif code==0xff:break
            elif code==0xf0:
                sub=take();var=take();x=take(2,True)
                if execute:
                    old=self.extra.get(var,0)
                    if sub==0x80:self.extra[var]=x
                    elif sub==0x81:self.extra[var]=old+x
                    elif sub==0x82:self.extra[var]=old-x
                    elif sub==0x90:compare=old==x
                    elif sub==0x91:compare=old>=x
                    elif sub==0x92:compare=old>x
                    elif sub==0x93:compare=old<=x
                    elif sub==0x94:compare=old<x
                    elif sub==0x95:compare=old!=x
                    else:raise ValueError(('condition',sub))
            elif 0xb0<=code<0xe0 or code in (0xe0,0xe1,0xe3,0xfe):
                arg=take(2 if code>=0xe0 else 1) if forced is None else forced
                if prefix==0xa3:transition=seconds(take(2))
                if prefix==0xa4:transition=seconds(self.prng.randint(take(2),take(2)))
                if prefix==0xa5:transition=seconds(self.extra.get(take(),0))
                if not execute:continue
                if code==0xe1:self.tempo=arg
                if code==0xc2:self.master=arg
                if code==0xd4:loops.append((p,arg))
                if code==0xc8 and value(0xc8) and not arg:note=None
                states[code]=arg
                if code in (0xc0,0xc1,0xc2,0xc4,0xc5,0xd5,0xdc):
                    sounding=[n for n in sounding if n.duration==0 or n.start+n.duration>time+self.at+.0001]
                    for n in sounding:point(n,transition)
            else:raise ValueError(('cue command',hex(code),start,b[start:start+10].hex()))
        else:raise ValueError('Cue did not terminate')

    def resolve(self,n):
        w,params,root,gain,pan,ratio=program(self.arc,n.bank,n.patch,n.key,n.velocity)
        i=(n.bank,w)
        if i not in self.samples:
            _,wave=self.arc.wave(*i)
            self.samples[i]=sound.audio(wave)
        return i,params,root,gain,pan,ratio


class Stereo(WiiStream):
    """Repack the offline mix with the same 14,336-sample seek cadence as Gold."""
    def __init__(self,blob,total):
        self.total=total
        self.volumes=[127]
        self.loop=self.start=0
        self.channels=2
        self.rate=32000
        self.block_samples=14336
        self.block_size=8192
        self.blocks=(self.total+self.block_samples-1)//self.block_samples
        self.last_samples=self.total-(self.blocks-1)*self.block_samples
        self.last_size=byte_count(self.last_samples)
        self.last_padded=round32(self.last_size)
        self.params=[unpack_from('<23h',blob,i*46) for i in range(2)]
        self.audio=92+self.blocks*8
        self.data=blob
        if len(blob)!=self.audio+2*((self.blocks-1)*self.block_size+self.last_padded):
            raise ValueError('Incorrect block geometry in movie score')
    def history(self,block,channel):
        return unpack_from('<hh',self.data,92+block*8+4*channel)

def mix(name,out=None):
    _,_,ticks,_,music,group=SCENES[name]
    total=round(ticks*32000/60)
    a=archive()
    x=Sequence(a)
    events=cues(group)
    for f,i in events:x.event(i,f)
    def sample(rate,loop,start,n,parameters,wave):
        if not 0<=start<n or not 1<=rate<=65536:raise ValueError(('bad sample',rate,start,n))
        return pack('<6I',rate,loop,start,n,len(parameters),len(wave))+parameters+wave
    score=bytearray()
    for n in x.notes:
        key,params,root,gain,pan,ratio=x.resolve(n)
        adsr=[a if a<128 else b for a,b in zip(n.adsr,params)]
        controls=sorted(n.controls,key=lambda pair:pair[0])
        score+=pack('<i6f4Bi',list(x.samples).index(key),n.start,n.duration,
                    2**((n.key-root)/12.0)*ratio,(n.velocity/127.0)**1.7,gain/127.0,
                    (pan-64)/64.0,*adsr,len(controls))
        score+=b''.join(pack('<4f',*k) for k in controls)
    data=bytearray(pack('<4I',total,len(x.samples),len(x.notes),bool(music)))
    if music:
        soundfile=WiiStream((SOUND/'stream'/music).read_bytes())
        if soundfile.loop or soundfile.channels!=2 or abs(soundfile.total-total)>1600:
            raise ValueError('Unexpected timing or layout in cutscene music')
        for ch in range(2):
            raw=b''.join(soundfile.block(i,ch) for i in range(soundfile.blocks))
            data+=sample(32000,False,0,soundfile.total,pack('<22h',*soundfile.params[ch][:22]),raw)
    for row in x.samples.values():data+=sample(*row)
    data+=score
    folder=out or DEST
    folder.mkdir(parents=True,exist_ok=True)
    inp=folder/(name+'.score')
    enc=folder/(name+'.stereo')
    inp.write_bytes(data)
    print(name,len(events),'cues,',len(x.notes),'notes,',len(x.samples),'samples',flush=True)
    subprocess.run([str(compile_cpp(HERE/'mix.cpp')),str(inp),str(enc),name],check=True)
    song=Stereo(enc.read_bytes(),total)
    (folder/(name+'.bcstm')).write_bytes(song.pack(2))
    inp.unlink()
    enc.unlink()
if __name__=='__main__':
    for arg in sys.argv[1:] or SCENES:mix(arg)
