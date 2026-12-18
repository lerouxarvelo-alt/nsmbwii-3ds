"""Read original course object light maps (LTEX) and scene lights (LOBJ).

The I8 samplers embedded in Wii object archives are authoring previews.
Wii regenerates the active maps from the zone's environment at runtime.
This reader exports their directional inputs, preserving the per-scene tint.
"""
from hashlib import sha256
from math import sqrt
from pathlib import Path
from struct import unpack_from
import os

if __package__:
    from .rider_assets import OBJECT,load_wii
else:
    from rider_assets import OBJECT,load_wii

SOURCE="e02879b7fdb8764050a9a1b810d9892f2a0963a37976f2fe896356f83c99c5bb"
SCENES=("MainScene","ChikaScene","SabakuChikaScene")


def scene_files():
    parent=Path(os.getenv("NSMBW_ENV",OBJECT.parent/"Env")).expanduser()
    raw=(parent/"Env_course.arc").read_bytes()
    if sha256(raw).hexdigest()!=SOURCE:
        raise ValueError("Expected the original Wii Env_course.arc")
    return load_wii(raw)


def lightmap(files,scene,name):
    """Return the ambient RGB plus all enabled per-light response curves."""
    base="light/"+scene
    lamps,table=files[base+".blight"],files[base+".blmap"]
    if lamps[:4]!=b"LGHT" or table[:4]!=b"LMAP":
        raise ValueError("Missing Wii light data")
    lights,ambient=unpack_from(">HH",lamps,16)
    maps,=unpack_from(">H",table,16)
    if len(lamps)!=40+80*lights+8*ambient or len(table)!=32+1096*maps:
        raise ValueError("Unexpected scene header")
    for n in range(maps):
        p=32+n*1096
        if table[p:p+4]!=b"LTEX" or table[p+8]!=2:
            raise ValueError("Unsupported LTEX")
        if table[p+20:p+52].split(b"\0")[0].decode()!=name:
            continue
        enabled,index=table[p+18:p+20]
        rgb=(0,0,0)
        if enabled:
            if index>=ambient:
                raise ValueError("Invalid ambient swatch")
            gain,=unpack_from(">f",table,p+60)
            swatch=40+80*lights+8*index
            rgb=tuple(int(gain*c) for c in lamps[swatch:swatch+3])
        active=[]
        for i in range(lights):
            gain,curve,flags=unpack_from(">fBB",table,p+72+8*i)
            if not flags&1:
                continue
            q=40+i*80
            if lamps[q:q+4]!=b"LOBJ" or lamps[q+8]!=2:
                raise ValueError("Unsupported LOBJ")
            mask,=unpack_from(">H",lamps,q+22)
            if mask&0x21!=0x21:
                continue
            x,y,z,a,b,c,power=unpack_from(">7f",lamps,q+24)
            mag=sqrt((x-a)**2+(y-b)**2+(z-c)**2)
            color=tuple(int(power*int(gain*v)) for v in lamps[q+52:q+55])
            active.append((((x-a)/mag,(y-b)/mag,(z-c)/mag),curve,color))
        return rgb,active
    raise ValueError("Missing "+name+" in "+scene)


def compile_beam(files):
    """A tinted diffuse ray and two achromatic highlight rays per room."""
    result=[]
    for scene in SCENES:
        ambient,diffuse=lightmap(files,scene,"lm_01mo")
        black,shine=lightmap(files,scene,"lm_02mo")
        if (black!=(0,0,0) or len(diffuse)!=1 or len(shine)!=2 or
                [v[1] for v in diffuse+shine]!=[2,2,6] or
                any(len(set(c))!=1 for _,_,c in shine)):
            raise ValueError("Unsupported light response in "+scene)
        result.append((ambient,diffuse[0],shine[0],shine[1]))
    return result
