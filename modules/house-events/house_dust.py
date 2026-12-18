"""Project Wm_cs_kinokohouse into the unused part of the existing Toad sheet."""
from math import cos, radians, sin, tau
import os
from pathlib import Path
from struct import unpack_from

from patches import Patch, resize


NAME = 'Wm_cs_kinokohouse'
IMAGES = ['wmy_cs_anm_smoke%02d' % i for i in range(1,10)] + ['wmy_cs_glow03']


def read(data, pos, fmt='f'):
    return unpack_from('>'+fmt, data, pos)[0]


def entries(path, texture=False):
    raw = path.read_bytes()
    if raw[:4] != (b'REFT' if texture else b'REFF'):
        raise ValueError('Expected a Wii map effect archive')
    base = 24+read(raw,24,'I')
    row = base+8
    for _ in range(read(raw,base+4,'H')):
        length = read(raw,row,'H')
        key = raw[row+2:row+1+length].decode('ascii')
        row += length+2
        start = base+read(raw,row,'I')
        end = start+read(raw,row+4,'I')+(64 if texture else 0)
        if end>len(raw):
            raise ValueError('Truncated map effect '+key)
        row += 8
        yield key, raw[start:end]


def source(folder):
    fx = dict(entries(folder/'effect_wnmario_map.breff'))
    textures = dict(entries(folder/'effect_wnmario_map.breft',True))
    root, glow, smoke = (fx[NAME+n] for n in ('','01','02'))
    if (len(root),len(glow),len(smoke))!=(652,748,1480) or any(
            (NAME+n).encode()+b'\0' not in root for n in ('01','02')):
        raise ValueError('Unexpected Wm_cs_kinokohouse children')
    for index,key in enumerate(IMAGES):
        if key.encode()+b'\0' not in (smoke if index<9 else glow):
            raise ValueError('Missing house effect texture '+key)
    if any(unpack_from('>HH',b,16)!=(1,30) for b in (glow,smoke)) or (
            read(glow,24),read(smoke,60,'H'),read(smoke,764,'H'))!=(5,6,9):
        raise ValueError('Unexpected house emitter schedule')
    return glow,smoke,textures


def tile(raw, emitter):
    # GX IA8, white highlights over the particle's secondary colour.
    w,h,n,fmt = unpack_from('>HHIB',raw,4)
    if w!=h or w not in (32,64) or fmt!=3 or n!=2*w*h or len(raw)!=64+n:
        raise ValueError('Expected a map IA8 texture')
    high,low = emitter[344:347],emitter[348:351]
    ramp = [bytes((lo*(255-i)+hi*i+127)//255 for lo,hi in zip(low,high)) for i in range(256)]
    rgba = bytearray()
    for y in range(h):
        for x in range(w):
            p = 64+32*(y//4*(w//4)+x//4)+2*((y%4)*4+x%4)
            rgba.extend(ramp[raw[p+1]])
            rgba.append(raw[p])
    return resize(Patch(0,0,w,h,bytes(rgba)),20,14)


def poses(glow, smoke):
    # Relative map pixels. Use the same 0.30, 28.5-degree camera as W1.
    # A fixed sample of the life and size ranges keeps the effect independent
    # of the gameplay RNG. The texture, alpha and scale keys are Wii ticks.
    c,s = cos(radians(28.5)),sin(radians(28.5))
    frames = [read(smoke,768+16*j,'H') for j in range(9)]
    if frames!=[0,6,11,15,18,21,24,27,29]:
        raise ValueError('Unexpected smoke animation')
    life = read(smoke,18,'H')
    size, spread = read(smoke,360),read(smoke,624)-read(smoke,360)
    spark, delta = read(glow,360),read(glow,596)-read(glow,360)
    hold,end = read(glow,708,'H'),read(glow,728,'H')
    drift, lift = read(smoke,728),read(smoke,676)
    def particle(x,y,z,diameter,frame,opacity):
        return (round(.3*x),round(.3*(s*z-c*y)),round(.3*diameter),frame,opacity)
    for tick in range(life):
        row = []
        # Pair the projected near/far sides with a half-step offset so the
        # six points surround the plot. Integrate radial drag and updraft.
        run = (1-drift**tick)/(1-drift)
        r = read(smoke,36)+read(smoke,64)*run
        height = read(smoke,132)+lift*(tick-run)/(1-drift)
        for i in range(6):
            angle = tau*(i+.5)/6
            phase = (i*5+2)%6/6
            length = life-round(phase*life*smoke[20]/100)
            t = min(life-1,tick*life//length)
            diameter = (size+spread*cos(angle))*read(smoke,1240+8*t)
            frame = sum(at<=t for at in frames)-1
            row.append(particle(r*cos(angle),height,r*sin(angle),diameter,frame,smoke[1176+t]))
        # The five rising glints retain their size until key 23, then close
        # to zero at key 29. 30 degrees is the emitter's Y rotation.
        drag = read(glow,648)
        run = (1-drag**tick)/(1-drag)
        radius, rise = read(glow,64)*run, read(glow,84)*run
        for i in range(5):
            angle = read(glow,120)+tau*i/5
            diameter = (spark+delta*sin(angle))*min(1,(end-tick)/(end-hold))
            row.append(particle(radius*cos(angle),rise,radius*sin(angle),diameter,9,255))
        yield row


def dust_atlas(pixels):
    """Return Friends.png RGBA and declarations to append to FriendsData.inc."""
    folder = Path(os.environ.get('NSMBW_EFFECT',Path(os.environ.get('NSMBW_OBJECT','.')).parent/'Effect'))
    glow,smoke,textures = source(folder)
    out = bytearray(pixels)
    if len(out)!=128*64*4:
        raise ValueError('Expected the 128x64 Toad sheet')
    # This rectangle starts on a 4x4 block boundary. Leave a transparent
    # border around every frame for bilinear sampling.
    for index,key in enumerate(IMAGES):
        image = tile(textures[key],smoke if index<9 else glow)
        for y in range(14):
            p = 4*((36+index//5*14+y)*128+28+index%5*20)
            if any(out[p+3:p+80:4]):
                raise ValueError('House dust conflicts with other Toad artwork')
            if 0<y<13:
                out[p+4:p+76] = image[80*y+4:80*y+76]
    lines = ['struct DustPoint { signed char x,y; unsigned char size,cell,alpha; };',
             'static constexpr DustPoint houseDustFrames[][11] = {']
    for row in poses(glow,smoke):
        lines.append('    {'+','.join('{%d,%d,%d,%d,%d}' % item for item in row)+'},')
    return out, lines+['};']
