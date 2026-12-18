"""Gold model resources for geometry positioned entirely by a course actor.

The level's own transform is the only transform. A second animation on the
root bone would change the collision radius, lift the grass off its contact
point and move the disk through the wall behind a sloped tile.
"""
from struct import unpack_from, pack_into
from zlib import crc32

if __package__:
    from .rider_assets import model_blob
else:
    from rider_assets import model_blob


def rigid_blob(vertices, triangles, texture, *, prelit=True):
    """Build a static CMDL with the supplied mesh, faces and texture.

    The cross references below refer to the USA Gold container version
    verified in model_blob. Keep offsets stable for the FCRAM validator.
    """
    standard, offset = model_blob(vertices, triangles, texture)
    data = bytearray(standard)
    if (unpack_from('<II',data,0x64) != (7,0x8c) or data[0xf4:0xf8]!=b'DICT'
            or data[0x184:0x188]!=b'CMDL' or data[0x3f8:0x3fc]!=b'MTOB'
            or data[0xc8c:0xc90]!=b'CANM' or data[0x4a9c:0x4aa9]!=b'I_fireflower\x00'):
        raise ValueError("Unsupported Gold geometry layout")
    # No actor can bind an idle, roulette or item emergence clip by name.
    # All three single-entry dictionaries keep the same key bit indices.
    data[0x64:0x6c] = bytes(8)
    data[0xf4:0x180] = bytes(0x180-0xf4)
    data[0xc8c:0x4a9c] = bytes(0x4a9c-0xc8c)
    data[0x4a9c:0x4aa9] = b'WiiLandscape\x00'
    data[0x4aa9:0x4aec] = bytes(0x4aec-0x4aa9)
    data[0x4aec:0x4afb] = b'mat_landscapes\x00'
    if prelit:
        # The Wii soil, turf and board samplers include their shading.
        # Select texture 0 directly for RGB on PICA combiner stage 5.
        # Keep alpha, test, stereo, sampler and depth commands intact.
        src, regs, operand, combine, constant, scale = unpack_from('<6I',data,0x834)
        if (src,regs,operand,combine,scale)!=(0x0e1f0fff,0x804f00f8,0,8,1):
            raise ValueError("Unexpected Gold texture combiner")
        pack_into('<I',data,0x834,(src & ~15) | 3)
        pack_into('<I',data,0x840,combine & ~0xffff)
        pack_into('<I',data,0x848,scale & ~0xffff)
        # Distinguish this combiner from lit materials in Gold's state cache.
        pack_into('<I',data,0x6bc,crc32(data[0x7a4:0x84c]))
    if len(data)!=unpack_from('<I',data,12)[0] or b'CANM' in data[:0x4b80]:
        raise ValueError('Static geometry contains a dangling animation')
    return bytes(data),offset
