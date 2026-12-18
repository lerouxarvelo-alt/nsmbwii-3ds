"""Resample the Wii smoke flipbook behind each heel strike on World 1 paths."""
from functools import lru_cache
from pathlib import Path
from struct import unpack_from
import os


@lru_cache(maxsize=1)
def puffs():
    # Host tools are on sys.path via scenery/maps.py. The optional source
    # sits next to Object. Missing effects do not disable the map avatar.
    from player.atlas import OBJECT
    folder=Path(os.getenv('NSMBW_EFFECT',OBJECT.parent/'Effect'))
    archive=folder/'effect_wnmario.breft'
    if not archive.is_file():
        return ()
    from wii_inputs import textures
    images=dict(textures(archive.read_bytes()))
    frames=[]
    for number in (1,2,3,5,6,8):
        data=images[f'wmy_anm_smoke{number:02d}']
        if unpack_from('>HHIB',data,4)!=(64,64,8192,3) or len(data)!=8256:
            raise ValueError('Expected Wii IA8 smoke texture')
        # Every 4x4 GX tile becomes one sample of a 16x16 thumbnail.
        pixels=[]
        for p in range(64,len(data),32):
            alpha=sum(data[p:p+32:2])
            light=sum(a*c for a,c in zip(data[p:p+32:2],data[p+1:p+32:2]))
            pixels.append((light//max(1,alpha),round(alpha*.85/16)))
        frames.append(pixels)
    return frames


def heel(rgba,pose,pivot):
    # Logical offsets mirror with the player. Bake only the side steps,
    # never a rest, jump, pipe or ladder, into existing 2x avatar cells.
    if not 36<=pose<48 or not puffs():
        return rgba
    phase=(pose-1)%6
    cx=48-(10,17,24,30,36,39)[phase]
    cy=2*pivot-3-phase
    output=bytearray(rgba)
    for i,(gray,alpha) in enumerate(puffs()[phase]):
        if alpha<8:continue
        offset=((cy-8+i//16)*96+cx-8+i%16)*4
        src=rgba[offset+3]
        behind=round((255-src)*alpha/255)
        if not behind:continue
        total=src+behind
        for c in range(3):
            output[offset+c]=round((src*rgba[offset+c]+behind*gray)/total)
        output[offset+3]=total
    return bytes(output)
