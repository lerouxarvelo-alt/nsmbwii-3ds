"""Generate a deterministic version 2 checkpoint for an isolated test profile."""
import struct
import zlib


def fixture(world, stage, picker=True, form=0, native=0):
    assert 1 <= world <= 9 and 1 <= stage < 48 and 0 <= form <= 3
    data = bytearray(5480)
    data[16:19] = bytes((world, stage, 1))
    data[20:452] = bytes([31]) * 432
    data[20 + 48*(world-1) + stage] = 3
    data[452:464] = bytes([4]) * 12
    data[464:468] = bytes((form, 0, 2 if form else native, 9))
    struct.pack_into("<IHB", data, 468, 11111, 12, 34)
    data[476+world] = stage

    def bank(seq):
        struct.pack_into("<4I", data, 0, 0x57425232, 2, seq, 0 if picker else 2)
        struct.pack_into("<I", data, 5476, zlib.crc32(data[:5476]))
        return bytes(data)

    return bank(90) + bank(91)
