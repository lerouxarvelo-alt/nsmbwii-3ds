"""Serialize UI framebuffers as PNG and synthesize the short HOME jingle."""
import math
from pathlib import Path
from struct import pack
import sys
import wave
import zlib


def png(name, width, height):
    def chunk(kind, data):
        return pack(">I", len(data)) + kind + data + pack(">I", zlib.crc32(kind+data))
    pixels = Path(name+".rgb").read_bytes()
    stride = width * 3
    if len(pixels) != stride * height:
        raise ValueError(name)
    rows = b"".join(b"\0"+pixels[i:i+stride] for i in range(0, len(pixels), stride))
    Path(name+".png").write_bytes(b"\x89PNG\r\n\x1a\n" +
        chunk(b"IHDR", pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
        chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def chime():
    rate = 32000
    def tone(f, t):
        if t <= 0:
            return 0
        phase = 2*math.pi*f*t
        return min(1, t*250)*math.exp(-8*t)*(math.sin(phase)+0.14*math.sin(2*phase))
    notes = [(587.33, 0.02), (880, 0.115), (1108.73, 0.19), (739.99, 0.19)]
    samples = bytearray()
    for i in range(rate):
        v = sum(tone(f, i/rate-delay) for f, delay in notes)
        samples += pack("<h", round(6800*v*min(1,(rate-i)/256)))
    with wave.open("chime.wav","wb") as out:
        out.setparams((1, 2, rate, 0, "NONE", ""))
        out.writeframes(samples)


if __name__=="__main__":
    png("icon",48,48)
    png("banner",256,128)
    chime()
    if "--preview" in sys.argv:
        png("top",400,240)
        for f in Path(".").glob("panel-*.rgb"):
            png(f.stem,320,240)
