"""Convert the two linked Castle A/B rigs and the magic emitter for World 1."""
from struct import unpack_from, pack_into
import os
from pathlib import Path
from build import model, save, csv
from rigid_assets import rigid_blob
from icicle_assets import archive_table

PARTS = {
    "Mage": ("kameck", "kameck", (128, 128),
             [("kameck", 0, 0, (0, 1, 2))], ("demo_castleA", "demo_castleB")),
    "Broom": ("kameck", "kameck_broom", (64, 64),
              [("kameck_broom", 0, 0, (0,))], ("demo_castleA_broom", "demo_castleB_broom")),
}


def matrices(m):
    # The fly-in reaches +639 world units. Preserve the translations
    # separately from the Q12 rotation coefficients to avoid wrapping.
    data = [round(v*(32 if c==3 else 4096)) for row in m for c,v in enumerate(row)]
    if any(abs(value)>32767 for value in data):
        raise ValueError("Castle A flight exceeds fixed point range")
    return data


def page():
    fx = archive_table('breff')
    images = archive_table('breft')
    keys = ('wmy_smoke02','wmy_kira02','wmy_splash01','wmy_sandpattern')
    for suffix, names in [('a',keys[2:]), ('f',(keys[0], 'wmy_color_rw')), ('e',(keys[1],))]:
        source=fx['Wm_bs_kameckmagic_'+suffix]
        assert all(name.encode()+b'\0' in source for name in names)
        assert unpack_from('>H',source,18)[0]==100
    ramp = images['wmy_color_rw']
    assert unpack_from('>HHIB',ramp,4)==(32,32,2048,4)
    palette=[]
    for y in range(32):
        val,=unpack_from('>H',ramp,64+32*8*(y//4)+8*(y%4))
        palette.append(((val>>11)*255//31,((val>>5)&63)*255//63,(val&31)*255//31))
    out=bytearray(64*64*2)
    for idx,key in enumerate(keys):
        raw=images[key]
        assert unpack_from('>HH',raw,4)==(64,64)
        assert raw[12]==(3 if idx<2 else 1)
        for py in range(32):
            for px in range(32):
                u=px*2
                v=py*2
                if idx<2:
                    a=64+32*((v//4)*16+u//4)+2*((v%4)*4+u%4)
                    points=[(raw[a+n],raw[a+n+1])for n in (0,2,8,10)]
                else:
                    a=64+32*((v//4)*8+u//8)+(v%4)*8+u%8
                    points=[(raw[a+n],255) for n in (0,1,8,9)]
                total=sum(a for a,c in points)
                alpha=round(total/68)
                rgb=round(sum(a*c for a,c in points)/(17*(total or 1)))
                x,y=px+32*(idx&1),py+32*(idx>>1)
                off=(y//8*8+x//8)*64
                for k in range(3):
                    off += ((x>>k&1)|((y>>k&1)<<1)) << (2*k)
                pack_into('<H',out,off*2,rgb*0x1110+alpha)
    assert len(set(palette))>=16 and any(out)
    return ['static constexpr unsigned char colors[][3]={'+','.join('{'+csv(v)+'}' for v in palette)+'};',
            'alignas(128) static constexpr unsigned char magicTex[]={',
            *(csv(out[j:j+64])+','for j in range(0,len(out),64)), '};']


def generate(out):
    out.mkdir(parents=True,exist_ok=True)
    header = ['#pragma once', 'namespace castle_art {',
              'struct Vertex {short p[3]; signed char n[3]; unsigned char bone;};',
              'struct Clip {unsigned short start,steps,ticks;};']
    for k,spec in PARTS.items():
        blob, count, start, extra = model(spec,encode_pose=matrices,frame_gap=3,bind_tick=80,
                                         make_model=lambda *a:rigid_blob(*a,prelit=False))
        save(out/('WiiCastle'+k+'.bcres'),blob)
        header.extend(['namespace '+k+' {',
              f'static constexpr unsigned bytes={len(blob)}, count={count}, start={start};',
              *extra, 'static_assert(motions[0].ticks==283 && motions[1].ticks==20,"Castle animation");','}'])
        print(k,len(blob),count,start)
    header.extend(page())
    save(out/'CastleArt.hpp','\n'.join([*header, '}','']))


if __name__=='__main__':
    generate(Path(os.environ['NSMB_DUAL_OUT'])/'castle')
