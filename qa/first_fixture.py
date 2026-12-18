"""Reproduce the new-file test save. Writes only to a new output file."""
from pathlib import Path
from struct import pack,pack_into
import sys,zlib

def new_file():
    data = bytearray(524*3)
    data[:3]=bytes([1,1,1])
    data[451]=9
    data[461]=1
    pack_into("<IHB",data,452,0,5,0)
    def bank(sequence):
        raw=pack("<4I",0x57425232,1,sequence,3)+data
        return raw+pack("<I",zlib.crc32(raw))
    return bank(81)+bank(82)

if __name__=="__main__":
    with Path(sys.argv[1]).open("xb") as out:
        out.write(new_file())
