"""Adapt 1-5's upper cloud bank to 1-6's vine room.

Both rooms reference 5202. The later one disables camera-driven drift,
keeps the authored 6000-frame cloud motion, and requests 1:1 geometry.
Run after highsky.build() so all texture pages are shared in the build.
"""
from struct import pack_into, unpack_from

import backdrops as b
import highsky
from reef import meshes


def frame(data):
    old = b'dv_WAir\0'
    if data.count(old) != 1:
        raise ValueError('Expected the generated upper sky model')
    highsky.guard_alias(data,'WAir')
    data = bytearray(data.replace(old,b'dv_WSix\0'))
    highsky.guard_alias(data,'WSix')
    parts = list(meshes(data))
    if tuple((len(v),v.step,n) for v,_,_,n in parts)!=highsky.SORA_SHAPES:
        raise ValueError('Unexpected Sora mesh layout')
    tracks = highsky.tracks(True)
    # Native shapes 1 and 2 are attached to the same joint. Unlike WAir,
    # WSix uses a 1.0 motion coefficient on every axis, so translation
    # follows the camera exactly while the source textures still scroll.
    joints = (0,1,1,2,3,4,5,6)
    for joint,(positions,index,kind,n) in zip(joints,parts):
        if kind!=0x1401:
            raise ValueError('Unexpected Sora index format')
        far = joint in (1,4)
        scale = highsky.FAR if far else highsky.NEAR
        rate = tracks[joint]
        refs = set(data[index:index+n])
        if refs == {0}:
            continue
        for ref in refs:
            at = positions[ref]
            x,y = unpack_from('<2f',data,at)
            # Undo 1-5's interpolated zoom and lower-left camera anchor.
            # Only the near Y offset changes, from -350 to -340.
            x = 160+(x-160*rate)/scale
            y = 96+(y-96-40*(1-rate))/scale+(0 if far else 10)
            pack_into('<2f',data,at,x,y)
    return data


def build():
    source = b.OUTPUT/'dv_WAir.bcres'
    target = b.OUTPUT/'dv_WSix.bcres'
    if (b.ROMFS/'Model'/'Distant_View'/target.name).exists():
        raise ValueError('Refusing to shadow a Gold sky')
    data = frame(source.read_bytes())
    target.write_bytes(data)
    print(f'{target.name}  existing 5202 textures  {len(data)} bytes')
    return target


if __name__ == '__main__':
    build()
