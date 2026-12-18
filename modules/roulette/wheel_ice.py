"""Make the private Ice preview match the pickup in IceBloom.hpp."""
from hashlib import sha256

GOLD = '34a46c34ca576326ba547e8171ca5fd82f49737f5c2fa00b15e266e85cf82074'


def make(source):
    if sha256(source).hexdigest() != GOLD:
        raise ValueError('Unexpected I_fireflower.bcres, use the original USA Gold resource.')
    data = bytearray(source)

    def channel(code, differential, half):
        if not differential:
            return (code >> (4-4*half) & 15) * 17
        base = (code >> 3) + half * ((code & 7) - 8 * bool(code & 4))
        return base << 3 | base >> 2

    def nibble(n):
        return min(15, max(0, (n+8)//17))

    # Update only the red and orange portion of the native flower material.
    # Preserve the ETC selectors, intensity tables, geometry and model name.
    for y in range(16):
        for x in range(8, 16):
            p = 0x6a00 + 8*((y//2*16+x//2)*4+(y % 2)*2+x % 2)
            diff = data[p+4] & 2
            r = g = b = 0
            for i in range(2):
                h, w, l = (channel(data[p+k], diff, i) for k in (7, 6, 5))
                r = r*16 + nibble(l+max(0, w-160)//3)
                g = g*16 + nibble(36+(9*w+h)//10)
                b = b*16 + nibble(h+24+w//8)
            data[p+4] &= ~2
            data[p+5:p+8] = bytes((b, g, r))
    return bytes(data)
